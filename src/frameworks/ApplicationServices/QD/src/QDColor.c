/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Color tables and pixel maps that are not those of a port (32-bit only, as on macOS): GetCTable and the standard
// tables it knows, tables from 'clut' resources, the seed that tells a changed table from an unchanged one, NewPixMap
// and DisposePixMap, and the lock state of pixels. The handles are those of the Memory Manager, so that DisposeHandle
// and GetHandleSize work on them as on macOS. Reference: Inside Macintosh: Imaging With QuickDraw, "Color Tables" and
// the QuickDraw Reference (Carbon); the contents of the standard tables were checked black-box on Mac OS X 10.14.4
// (tier 2), see tests/src/qd_color_tables.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <stddef.h>
#include <string.h>

enum { kQDColorTableDevice = 0x8000 };  // ctFlags: a device table, in which the position is the pixel value

static int gSeed = 1;

SInt32 GetCTSeed(void)
{
	return __atomic_fetch_add(&gSeed, 1, __ATOMIC_SEQ_CST);
}

// The seed of a table says whether the table is the one that a cache was made for: a changed table gets a new one.
void CTabChanged(CTabHandle ctab)
{
	if (ctab && *ctab)
		(*ctab)->ctSeed = GetCTSeed();
}

static CTabHandle newTable(short entries)
{
	CTabHandle t = (CTabHandle) NewHandleClear((long) (offsetof(ColorTable, ctTable) + (size_t) entries * sizeof(ColorSpec)));
	if (t) {
		(*t)->ctFlags = (short) kQDColorTableDevice;
		(*t)->ctSize = (short) (entries - 1);
	}
	return t;
}

void DisposeCTable(CTabHandle cTable)
{
	if (cTable)
		DisposeHandle((Handle) cTable);
}

static void setEntry(CTabHandle t, int index, unsigned r, unsigned g, unsigned b)
{
	(*t)->ctTable[index].value = (short) index;
	(*t)->ctTable[index].rgb = (RGBColor) {(UInt16) r, (UInt16) g, (UInt16) b};
}

// The 16 colors of the standard 4-bit table (Inside Macintosh: Imaging With QuickDraw, "Standard Color Tables").
static const unsigned short kColors16[16][3] = {
	{0xFFFF, 0xFFFF, 0xFFFF}, {0xFC00, 0xF37D, 0x052F}, {0xFFFF, 0x648A, 0x028C}, {0xDD6B, 0x08C2, 0x06A2},
	{0xF2D7, 0x0856, 0x84EC}, {0x46E3, 0x0000, 0xA53E}, {0x0000, 0x0000, 0xD400}, {0x0241, 0xAB54, 0xEAFF},
	{0x1F21, 0xB793, 0x1431}, {0x0000, 0x64AF, 0x11B0}, {0x5600, 0x2C9D, 0x0524}, {0x90D7, 0x7160, 0x3A34},
	{0xC000, 0xC000, 0xC000}, {0x8000, 0x8000, 0x8000}, {0x4000, 0x4000, 0x4000}, {0x0000, 0x0000, 0x0000}
};

// The standard 8-bit table: the 215 colors of the six-level color cube from white down (all-black left out), ramps of
// ten levels of red, green, blue and gray, and black.
static void fill256(CTabHandle t)
{
	static const unsigned short level[6] = {0xFFFF, 0xCCCC, 0x9999, 0x6666, 0x3333, 0x0000};
	static const unsigned short ramp[10] = {0xEEEE, 0xDDDD, 0xBBBB, 0xAAAA, 0x8888, 0x7777, 0x5555, 0x4444, 0x2222, 0x1111};
	int n = 0;
	for (int r = 0; r < 6; r++)
		for (int g = 0; g < 6; g++)
			for (int b = 0; b < 6 && n < 215; b++)
				setEntry(t, n++, level[r], level[g], level[b]);
	for (int i = 0; i < 10; i++) setEntry(t, 215 + i, ramp[i], 0, 0);
	for (int i = 0; i < 10; i++) setEntry(t, 225 + i, 0, ramp[i], 0);
	for (int i = 0; i < 10; i++) setEntry(t, 235 + i, 0, 0, ramp[i]);
	for (int i = 0; i < 10; i++) setEntry(t, 245 + i, ramp[i], ramp[i], ramp[i]);
	setEntry(t, 255, 0, 0, 0);
	for (int i = 0; i < 256; i++) (*t)->ctTable[i].value = 0; // as the standard table has it
}

// A ramp of grays from white (the first entry) to black, with the pixel value as the entry's value.
static void fillGray(CTabHandle t, int entries)
{
	for (int i = 0; i < entries; i++) {
		unsigned v = (unsigned) ((entries - 1 - i) * 0xFFFF / (entries - 1));
		setEntry(t, i, v, v, v);
	}
}

static CTabHandle standardTable(short ctID)
{
	CTabHandle t = NULL;
	switch (ctID) {
		case 1: // 1-bit: white and black
			if ((t = newTable(2))) { setEntry(t, 0, 0xFFFF, 0xFFFF, 0xFFFF); setEntry(t, 1, 0, 0, 0); }
			break;
		case 4:
			if ((t = newTable(16)))
				for (int i = 0; i < 16; i++) { setEntry(t, i, kColors16[i][0], kColors16[i][1], kColors16[i][2]); (*t)->ctTable[i].value = 0; }
			break;
		case 8:
			if ((t = newTable(256))) fill256(t);
			break;
		case 33: if ((t = newTable(2))) fillGray(t, 2); break;
		case 34: if ((t = newTable(4))) fillGray(t, 4); break;
		case 36: if ((t = newTable(16))) fillGray(t, 16); break;
		case 40: if ((t = newTable(256))) fillGray(t, 256); break;
		default: return NULL;
	}
	if (t)
		(*t)->ctSeed = ctID;
	return t;
}

// A 'clut' resource is the table as it is in memory, in big-endian form.
static CTabHandle tableFromResource(short ctID)
{
	Handle res = GetResource('clut', ctID);
	if (!res)
		return NULL;
	long size = GetHandleSize(res);
	const unsigned char *data = (const unsigned char *) *res;
	if (size < 8)
		return NULL;
	int entries = ((data[6] << 8) | data[7]) + 1;
	if (entries < 1 || size < 8 + (long) entries * 8)
		return NULL;
	CTabHandle t = newTable((short) entries);
	if (!t)
		return NULL;
	(*t)->ctSeed = (SInt32) (((unsigned) data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3]);
	(*t)->ctFlags = (short) ((data[4] << 8) | data[5]);
	for (int i = 0; i < entries; i++) {
		const unsigned char *e = data + 8 + i * 8;
		(*t)->ctTable[i].value = (short) ((e[0] << 8) | e[1]);
		(*t)->ctTable[i].rgb = (RGBColor) {(UInt16) ((e[2] << 8) | e[3]), (UInt16) ((e[4] << 8) | e[5]), (UInt16) ((e[6] << 8) | e[7])};
	}
	return t;
}

// The table of a resource ID: those of the resources the application and the system have, and the standard ones for the
// IDs that are the pixel depth (1, 4, 8) or 32 plus it (the grays, 33, 34, 36, 40). Each call gives a new handle; the
// caller disposes of it with DisposeCTable.
CTabHandle GetCTable(short ctID)
{
	CTabHandle t = tableFromResource(ctID);
	return t ? t : standardTable(ctID);
}

// ---------------------------------------------------------------- pixel maps

// A pixel map made by NewPixMap: a PixMap that is zero, with a resolution of 72 dpi, and one byte after it that
// keeps the state of its pixels (GetPixelsState), then an (empty) color table.
PixMapHandle NewPixMap(void)
{
	PixMapHandle pm = (PixMapHandle) NewHandleClear((long) sizeof(PixMap) + 1);
	if (!pm)
		return NULL;
	(*pm)->hRes = (*pm)->vRes = 72 << 16;
	(*pm)->pixelSize = 1;
	(*pm)->cmpCount = 1;
	(*pm)->cmpSize = 1;
	(*pm)->rowBytes = (short) 0x8000;
	CTabHandle t = newTable(2);
	if (!t) {
		DisposeHandle((Handle) pm);
		return NULL;
	}
	setEntry(t, 0, 0xFFFF, 0xFFFF, 0xFFFF);
	setEntry(t, 1, 0, 0, 0);
	(*t)->ctSeed = GetCTSeed();
	(*pm)->pmTable = t;
	return pm;
}

// Disposes of a pixel map and its color table. The pixels are not the map's: they are the caller's.
void DisposePixMap(PixMapHandle pm)
{
	if (!pm)
		return;
	if (*pm && (*pm)->pmTable)
		DisposeCTable((*pm)->pmTable);
	DisposeHandle((Handle) pm);
}

static SInt8 *stateOf(PixMapHandle pm)
{
	struct QDPort *port = QDPortFromPixMapHandle(pm);
	if (port)
		return &port->pixelsState;
	if (GetHandleSize((Handle) pm) == (long) sizeof(PixMap) + 1)
		return (SInt8 *) ((char *) *pm + sizeof(PixMap));
	return NULL;
}

// The state of the memory of a pixel map's pixels: the lock (0x80) and the purge (0x40) flags.
SInt8 GetPixelsState(PixMapHandle pm)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	return s ? *s : 0;
}

void SetPixelsState(PixMapHandle pm, SInt8 state)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	if (s)
		*s = state;
}

#endif /* !__LP64__ */
