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
#include <CarbonCore/MacRecordHeap.h>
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
// The generation counts the changes of any color table that QuickDraw is told of (CTabChanged, a change of the colors of a
// device, DisposeCTable); the memo of matched colors (QDDrawing.c) is valid for one generation. A program that changes the
// entries of a table itself has to say so with CTabChanged, as it has had to for QuickDraw'"'"'s own inverse tables.
static unsigned gTablesGeneration = 1;

void QDColorTablesChanged(void)
{
	__atomic_fetch_add(&gTablesGeneration, 1, __ATOMIC_SEQ_CST);
}

unsigned QDColorTablesGeneration(void)
{
	return __atomic_load_n(&gTablesGeneration, __ATOMIC_SEQ_CST);
}

void CTabChanged(CTabHandle ctab)
{
	if (ctab && *ctab)
		(*ctab)->ctSeed = GetCTSeed();
	QDColorTablesChanged();
}

static CTabHandle newTable(short entries)
{
	// a Memory Manager handle that a program of a 24-bit address space can reach: in the record heap when one is installed (the classic
	// launcher's, in the program's zone), else NewHandleClear
	CTabHandle t = (CTabHandle) _RecordNewMMHandle(offsetof(ColorTable, ctTable) + (size_t) entries * sizeof(ColorSpec));
	if (t) {
		(*t)->ctFlags = (short) kQDColorTableDevice;
		(*t)->ctSize = (short) (entries - 1);
	}
	return t;
}

void DisposeCTable(CTabHandle cTable)
{
	QDColorTablesChanged();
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
		case 2: // 2-bit: white, two grays and black (the grays as the 4-color table of Mac OS X 10.14.4 has them)
			if ((t = newTable(4))) {
				setEntry(t, 0, 0xFFFF, 0xFFFF, 0xFFFF); setEntry(t, 1, 0xACAC, 0xACAC, 0xACAC);
				setEntry(t, 2, 0x5555, 0x5555, 0x5555); setEntry(t, 3, 0, 0, 0);
				for (int i = 0; i < 4; i++) (*t)->ctTable[i].value = 0;
			}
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
	int entries = (short) ((data[6] << 8) | data[7]) + 1; // 0 for a table with no entries, ctSize -1
	if (entries < 0 || size < 8 + (long) entries * 8)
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
// IDs that are the pixel depth (1, 2, 4, 8) or 32 plus it (the grays, 33, 34, 36, 40). Each call gives a new handle; the
// caller disposes of it with DisposeCTable.
CTabHandle GetCTable(short ctID)
{
	SInt16 resError = LMGetResErr();
	CTabHandle t = tableFromResource(ctID);
	if (t)
		return t;
	t = standardTable(ctID);
	// QUIRK: a standard table leaves ResError as it was, although no 'clut' resource of the ID was found. Not documented.
	// Evidence: black-box observation on Mac OS X 10.14.4 (tier 2). Test: tests/src/qd_color_tables.c.
	if (t)
		LMSetResErr(resError);
	return t;
}

// The standard table of a depth (1, 2, 4, 8) or of the grays (33, 34, 36, 40) as the system has it, whatever 'clut' resources the
// application's own files hold: the table a screen device takes for its depth is the system's (a program's 'clut' 8, which GetCTable
// finds first, is that program's table, not the screen's). A new handle, NULL for another ID; the caller disposes of it with
// DisposeCTable.
CTabHandle QDStandardColorTable(short ctID)
{
	return standardTable(ctID);
}

// ---------------------------------------------------------------- color and index on the current device
//
// Color2Index, Index2Color, SetEntries and SaveEntries work on the current graphics device (GetGDevice). The pixel value
// of a direct device is its "index": 8 bits of each component for a device of 32 bits (the top 8 bits are not used), 5 bits
// for one of 16 bits (the top bit is not used). A device with a color table is indexed: the index is the position in the
// table. The screens here are direct, and so are the devices of offscreen worlds; the tables are for a device that an
// application makes itself. Reference: the QuickDraw Reference (Carbon, deprecated functions Color2Index, Index2Color,
// SetEntries and SaveEntries) and black-box observation on Mac OS X 10.14.4 (i386, tier 2), see tests/src/qd_device_colors.c.

enum { kQDRGBDirectType = 16 };

// The color table of the device when the device is indexed (has a table and is not direct), NULL otherwise.
static CTabHandle indexedTable(GDHandle gd, PixMapPtr *pixMapOut)
{
	if (!gd || !*gd || !(*gd)->gdPMap || !*(*gd)->gdPMap)
		return NULL;
	PixMapPtr pm = *(*gd)->gdPMap;
	if (pixMapOut)
		*pixMapOut = pm;
	if (pm->pixelType == kQDRGBDirectType || !pm->pmTable || !*pm->pmTable)
		return NULL;
	return pm->pmTable;
}

static UInt16 widen8(unsigned v) { return (UInt16) (v << 8 | v); }
static UInt16 widen5(unsigned v) { v &= 31; return (UInt16) ((v << 11) | (v << 6) | (v << 1) | (v >> 4)); }

// QUIRK: entries that are equally near a color are a tie that the first of them wins, except for black: when the nearest entry
// is black and the last entry of the table is black too, the answer is the last entry, the place that Color QuickDraw keeps
// for black. A program that fades its palette to black (SetEntries on all entries but the first and the last) and draws in
// black would otherwise store the index of the first faded entry and see that entry's color after the fade. Not documented.
// Observed black-box on Mac OS X 10.14.4 (i386, tier 2) for Color2Index and drawing on the device of an 8 bit offscreen
// world. (There a long run of white entries after entry 0 gave white the last of the run; a few gave 0. That is not followed.)
// Test: tests/src/qd_device_colors.c (quirk_black_is_the_last_entry)
long QDPreferLastBlack(CTabHandle table, long position)
{
	long last = (*table)->ctSize;
	if (position < 0 || position >= last)
		return position;
	const RGBColor *found = &(*table)->ctTable[position].rgb, *end = &(*table)->ctTable[last].rgb;
	if (found->red || found->green || found->blue || end->red || end->green || end->blue)
		return position;
	return last;
}

// The entry of the table that is nearest to the color. The distance is the sum of the squares of the differences, the
// green one weighing most. The documentation says "the best approximation" without a measure, so which of two entries is
// nearer to a color that is not in the table is not pinned; an entry that is in the table is always found.
static long nearestEntry(CTabHandle table, const RGBColor *c, GDHandle skipReservedOf)
{
	long best = 0;
	long long bestDistance = -1;
	for (long i = 0; i <= (*table)->ctSize; i++) {
		if (skipReservedOf && _QDDeviceEntryMarked(skipReservedOf, i, kQDEntryReserved | kQDEntryAnimated))
			continue;
		RGBColor e = (*table)->ctTable[i].rgb;
		long long dr = (long long) e.red - c->red, dg = (long long) e.green - c->green, db = (long long) e.blue - c->blue;
		long long d = 4 * dr * dr + 7 * dg * dg + 2 * db * db;
		if (bestDistance < 0 || d < bestDistance) {
			bestDistance = d;
			best = i;
		}
	}
	if (skipReservedOf && _QDDeviceEntryMarked(skipReservedOf, (*table)->ctSize, kQDEntryReserved | kQDEntryAnimated))
		return best;
	return QDPreferLastBlack(table, best);
}

// Fills the inverse table iTabH for the color table cTabH with iTabRes bits per component: 3 to 5, and 4, the default, for
// any other value. NULL for either handle stands for the current device's (its color table, gdITable), and a resolution of
// 0 for the current device's gdResPref (QuickDraw Reference, MakeITable). The handle is made the size of the table and its seed
// is that of the color table. The color of a cell is its component values widened to 16 bits, and the entry is the one that
// Color2Index would give for it. A color of the table that is the only one in its cell is found by its own cell, but a
// cell that holds two colors gives one of them: an inverse table is an approximation, and QuickDraw'"'"'s own Color2Index does not
// use it, so that a color that is in the table is always found.
// GUESS: the iTabRes range 3 to 5 and the default of 4 are the book'"'"'s; the nearness measure is that of Color2Index.
void MakeITable(CTabHandle cTabH, ITabHandle iTabH, short res)
{
	GDHandle device = GetGDevice();

	if (!iTabH && device && *device)
		iTabH = (ITabHandle) (*device)->gdITable;
	if (res == 0 && device && *device)
		res = (*device)->gdResPref;
	if (!iTabH) {
		gQDError = paramErr;
		return;
	}
	CTabHandle table = cTabH ? cTabH : indexedTable(device, NULL);
	if (!table || !*table) {
		gQDError = cDevErr;
		return;
	}
	if (res < 3 || res > 5)
		res = 4;
	size_t cells = (size_t) 1 << (3 * res);
	// the handle may be one of the record heap (that of a device, gdITable) or the program's own
	if (_RecordSetMMHandleSize((Handle) iTabH, offsetof(struct ITab, iTTable) + cells) != 0 || !*iTabH) {
		gQDError = cNoMemErr;
		return;
	}
	ITab *it = *iTabH;
	it->iTabSeed = (*table)->ctSeed;
	it->iTabRes = res;
	unsigned mask = (1u << res) - 1;
	for (size_t i = 0; i < cells; i++) {
		RGBColor c;
		unsigned r = (unsigned) (i >> (2 * res)) & mask, g = (unsigned) (i >> res) & mask, b = (unsigned) i & mask;
		c.red = (UInt16) (r * 65535u / mask);
		c.green = (UInt16) (g * 65535u / mask);
		c.blue = (UInt16) (b * 65535u / mask);
		long n = nearestEntry(table, &c, NULL);
		it->iTTable[i] = (UInt8) ((((*table)->ctFlags & 0x8000) ? n : (*table)->ctTable[n].value) & 0xFF);
	}
	gQDError = noErr;
}

long Color2Index(const RGBColor *myColor)
{
	GDHandle gd = GetGDevice();
	PixMapPtr pm = NULL;
	CTabHandle table = indexedTable(gd, &pm);
	if (!myColor || !pm)
		return 0;
	// The custom search functions of the device come first, in the order of the list, until one gives the position. A function
	// that gives FALSE may have changed the color, which the next one and then the default search get.
	RGBColor searched = *myColor;
	for (Handle h = (*gd)->gdSearchProc; h && *h; h = ((SProcPtr) *h)->nxtSrch) {
		ColorSearchUPP proc = ((SProcPtr) *h)->srchProc;
		long position = 0;
		if (proc && InvokeColorSearchUPP(&searched, &position, proc))
			return position;
	}
	myColor = &searched;
	if (table)
		return nearestEntry(table, myColor, gd);
	if (pm->pixelSize == 16)
		return (long) (((myColor->red >> 11) << 10) | ((myColor->green >> 11) << 5) | (myColor->blue >> 11));
	return (long) (((unsigned long) (myColor->red >> 8) << 16) | ((unsigned long) (myColor->green >> 8) << 8) | (myColor->blue >> 8));
}

// QUIRK: an index that the device has no entry for (more than the table holds, or negative) gives black, not an error.
// Not documented. Observed black-box on Mac OS X 10.14.4 (i386, tier 2) on the devices of 1, 2, 4 and 8 bit offscreen
// worlds. Test: tests/src/qd_device_colors.c (quirk_index_beyond_the_table_is_black)
void Index2Color(long index, RGBColor *aColor)
{
	if (!aColor)
		return;
	*aColor = (RGBColor) {0, 0, 0};
	GDHandle gd = GetGDevice();
	PixMapPtr pm = NULL;
	CTabHandle table = indexedTable(gd, &pm);
	if (!pm)
		return;
	if (table) {
		if (index >= 0 && index <= (*table)->ctSize)
			*aColor = (*table)->ctTable[index].rgb;
	} else if (pm->pixelSize == 16) {
		*aColor = (RGBColor) {widen5((unsigned) index >> 10), widen5((unsigned) index >> 5), widen5((unsigned) index)};
	} else {
		*aColor = (RGBColor) {widen8((unsigned) (index >> 16) & 0xFF), widen8((unsigned) (index >> 8) & 0xFF), widen8((unsigned) index & 0xFF)};
	}
}

// The color that the device shows for a color: the nearest entry of an indexed device, or the color cut to the bits that a direct
// device keeps of each component. NULL device or one with no pixel map gives false.
static bool colorOnDevice(GDHandle gd, const RGBColor *c, RGBColor *shown)
{
	PixMapPtr pm = NULL;
	CTabHandle table = indexedTable(gd, &pm);

	if (!pm)
		return false;
	if (table)
		*shown = (*table)->ctTable[nearestEntry(table, c, gd)].rgb;
	else if (pm->pixelSize == 16)
		*shown = (RGBColor) {widen5(c->red >> 11), widen5(c->green >> 11), widen5(c->blue >> 11)};
	else
		*shown = (RGBColor) {widen8(c->red >> 8), widen8(c->green >> 8), widen8(c->blue >> 8)};
	return true;
}

static bool sameColor(const RGBColor *a, const RGBColor *b)
{
	return a->red == b->red && a->green == b->green && a->blue == b->blue;
}

// Imaging With QuickDraw, "GetGray": the best color on the device between two colors, which is the midpoint of each component
// as the device can show it (the nearest entry of a table, the components cut to the bits of a direct device). When the device
// has no color that differs from both of the two (as black and white on a 1-bit device) the function gives FALSE and leaves
// foreGround alone; otherwise it puts the color in foreGround and gives TRUE. The midpoint is rounded down.
// GUESS: the distinguishability test compares the midpoint as shown with the two colors as shown; the book does not say how
// much a color must differ.
Boolean GetGray(GDHandle device, const RGBColor *backGround, RGBColor *foreGround)
{
	RGBColor middle, shown, endA, endB;

	if (!backGround || !foreGround)
		return false;
	middle.red = (UInt16) (((unsigned) backGround->red + foreGround->red) / 2);
	middle.green = (UInt16) (((unsigned) backGround->green + foreGround->green) / 2);
	middle.blue = (UInt16) (((unsigned) backGround->blue + foreGround->blue) / 2);
	if (!colorOnDevice(device, &middle, &shown) || !colorOnDevice(device, backGround, &endA) || !colorOnDevice(device, foreGround, &endB))
		return false;
	if (sameColor(&shown, &endA) || sameColor(&shown, &endB))
		return false;
	*foreGround = shown;
	return true;
}

// Sets count + 1 entries (count is one less than their number) of the color table of the current device. With start
// -1 the value field of each given entry says which entry of the table it is for, and entries whose value is not in the
// table are left out; otherwise the entries go to the positions start, start + 1 ... and the value fields are not used.
// A range that goes past the end of the table or starts below it sets nothing and gives cRangeErr, a device that is
// not indexed gives cDevErr. The seed of the table is not changed (observed, tier 2): QuickDraw does not recompute its
// inverse table for the new colors either, so Color2Index here looks at the new entries at once, where Mac OS X 10.14.4 did not.
void SetEntries(short start, short count, ColorSpec *aTable)
{
	GDHandle device = GetGDevice();
	CTabHandle table = indexedTable(device, NULL);
	if (!table) {
		gQDError = cDevErr;
		return;
	}
	gQDError = noErr;
	if (count < 0 || !aTable)
		return;
	if (start == -1) {
		for (int i = 0; i <= count; i++) {
			short index = aTable[i].value;
			if (index >= 0 && index <= (*table)->ctSize && !_QDDeviceEntryMarked(device, index, kQDEntryProtected))
				(*table)->ctTable[index].rgb = aTable[i].rgb;
		}
		QDDeviceTableChanged(device);
		return;
	}
	// QUIRK: a start below -1 sets nothing and reports no error. Observed black-box on Mac OS X 10.14.4 (i386, tier 2).
	// Test: tests/src/qd_device_colors.c (quirk_set_entries_below_minus_one_does_nothing)
	if (start < -1)
		return;
	if (start + count > (*table)->ctSize) {
		gQDError = cRangeErr;
		return;
	}
	for (int i = 0; i <= count; i++)
		if (!_QDDeviceEntryMarked(device, start + i, kQDEntryProtected))
			(*table)->ctTable[start + i].rgb = aTable[i].rgb;
	QDDeviceTableChanged(device);
}

// How many entries a table that SaveEntries and RestoreEntries work on has room for. Its ctSize does not say: a program
// allocates the block for the entries of its request list, which alone says which entries there are, and need not set it.
static long heldEntries(CTabHandle t)
{
	return (GetHandleSize((Handle) t) - (long) offsetof(ColorTable, ctTable)) / (long) sizeof(ColorSpec);
}

// Saves the entries that the request list names (positions in the table; reqLSize is one less than their number) from
// srcTable, or from the table of the current device when that is NULL, into resultTable, in the order of the list. The
// request that names an entry that the table does not have is set to colReqErr, and QDError says colReqErr when any is.
// A device that is not indexed gives cDevErr (observed, tier 2: also when a table is given). A result table that is smaller than the
// request needs (a handle that NewHandle(0) made, which programs hand to SaveEntries to receive the entries) is made large enough,
// with the size and the entries of the request; a table that already holds them is not resized. Growing is the conservative reading
// of a documentation that does not say what a short table does: the alternative writes past the block.
void SaveEntries(CTabHandle srcTable, CTabHandle resultTable, ReqListRec *selection)
{
	CTabHandle deviceTable = indexedTable(GetGDevice(), NULL);
	if (!deviceTable) {
		gQDError = cDevErr;
		return;
	}
	CTabHandle src = srcTable ? srcTable : deviceTable;
	if (!resultTable || !selection || !src || !*src) {
		gQDError = paramErr;
		return;
	}
	if (selection->reqLSize >= 0) {
		const long wanted = (long) offsetof(ColorTable, ctTable) + (long) sizeof(ColorSpec) * ((long) selection->reqLSize + 1);
		if (GetHandleSize((Handle) resultTable) < wanted) {
			SetHandleSize((Handle) resultTable, wanted);
			if (MemError() != noErr) {
				gQDError = MemError();
				return;
			}
			(*resultTable)->ctSeed = 0;
			(*resultTable)->ctFlags = 0;
			(*resultTable)->ctSize = selection->reqLSize;
		}
	}
	if (!*resultTable) {
		gQDError = paramErr;
		return;
	}
	// The entries the result holds: those its block has room for (see heldEntries)
	const long held = heldEntries(resultTable);
	gQDError = noErr;
	for (int k = 0; k <= selection->reqLSize; k++) {
		short index = selection->reqLData[k];
		if (index < 0 || index > (*src)->ctSize || k >= held) {
			selection->reqLData[k] = colReqErr;
			gQDError = colReqErr;
			continue;
		}
		(*resultTable)->ctTable[k] = (*src)->ctTable[index];
	}
}

// Restores the entries of srcTable, in its order, to the positions that the request list names in dstTable, or in the table of
// the current device when that is NULL (the counterpart of SaveEntries). Protected and reserved entries are restored too, and
// neither the seed of the table nor an inverse table is changed (Inside Macintosh: Advanced Color Imaging, "Color Manager"). A
// request for a position that the destination does not have, or for more entries than the source holds, is set to colReqErr.
void RestoreEntries(CTabHandle srcTable, CTabHandle dstTable, ReqListRec *selection)
{
	GDHandle device = GetGDevice();
	CTabHandle deviceTable = indexedTable(device, NULL);
	CTabHandle dst = dstTable ? dstTable : deviceTable;
	if (!dstTable && !deviceTable) {
		gQDError = cDevErr;
		return;
	}
	if (!srcTable || !*srcTable || !selection || !dst || !*dst) {
		gQDError = paramErr;
		return;
	}
	const long held = heldEntries(srcTable);
	gQDError = noErr;
	for (int k = 0; k <= selection->reqLSize; k++) {
		short index = selection->reqLData[k];
		if (index < 0 || index > (*dst)->ctSize || k >= held) {
			selection->reqLData[k] = colReqErr;
			gQDError = colReqErr;
			continue;
		}
		(*dst)->ctTable[index] = (*srcTable)->ctTable[k];
	}
	if (dst == deviceTable)
		QDDeviceTableChanged(device);
	else
		QDColorTablesChanged();
}

// ---------------------------------------------------------------- complements, matches and the custom functions

ColorComplementUPP NewColorComplementUPP(ColorComplementProcPtr userRoutine) { return userRoutine; }
void DisposeColorComplementUPP(ColorComplementUPP userUPP) { (void) userUPP; }
void InvokeColorComplementUPP(RGBColor *rgb, ColorComplementUPP userUPP) { userUPP(rgb); }

// The complement of the color: that of the first complement function of the current device's list, or, with none, the one's
// complement of each component (Inside Macintosh: Advanced Color Imaging, "Color Manager", InvertColor).
// GUESS: only the function at the head of the list is called. A function has no result that would say whether to go on.
void InvertColor(RGBColor *myColor)
{
	if (!myColor)
		return;
	GDHandle gd = GetGDevice();
	Handle h = gd && *gd ? (*gd)->gdCompProc : NULL;
	if (h && *h && ((CProcPtr) *h)->compProc) {
		InvokeColorComplementUPP(myColor, ((CProcPtr) *h)->compProc);
		return;
	}
	myColor->red = (UInt16) ~myColor->red;
	myColor->green = (UInt16) ~myColor->green;
	myColor->blue = (UInt16) ~myColor->blue;
}

// Whether the color table of the current device has the color, as far as the resolution of the inverse table tells: the entry
// that Color2Index finds agrees with the color in the top bits of each component, as many as the inverse table (or gdResPref)
// has. Reference: Inside Macintosh: Advanced Color Imaging, "Color Manager", RealColor.
Boolean RealColor(const RGBColor *color)
{
	GDHandle gd = GetGDevice();
	if (!color || !gd || !*gd)
		return false;
	short res = 0;
	ITabHandle itab = (ITabHandle) (*gd)->gdITable;
	if (itab && *itab && GetHandleSize((Handle) itab) >= (long) offsetof(struct ITab, iTTable))
		res = (*itab)->iTabRes;
	if (res < 3 || res > 5)
		res = (*gd)->gdResPref;
	if (res < 3 || res > 5)
		res = 4;
	RGBColor found;
	Index2Color(Color2Index(color), &found);
	int shift = 16 - res;
	return found.red >> shift == color->red >> shift && found.green >> shift == color->green >> shift
		&& found.blue >> shift == color->blue >> shift;
}

// Puts into the value field of each entry of myColors the index of the best match for its color: with no target table the one
// that Color2Index gives on the current device (custom search functions included), else the position of the nearest entry of
// targetTbl. Reference: Inside Macintosh: Advanced Color Imaging, "Color Manager", GetSubTable. iTabRes is the resolution of
// the temporary inverse table that the Mac builds for targetTbl; the table is searched directly here.
void GetSubTable(CTabHandle myColors, short iTabRes, CTabHandle targetTbl)
{
	(void) iTabRes;
	if (!myColors || !*myColors || (targetTbl && !*targetTbl)) {
		gQDError = paramErr;
		return;
	}
	if (!targetTbl && !indexedTable(GetGDevice(), NULL)) {
		gQDError = cDevErr;
		return;
	}
	gQDError = noErr;
	for (long i = 0; i <= (*myColors)->ctSize; i++) {
		RGBColor c = (*myColors)->ctTable[i].rgb;
		long index = targetTbl ? nearestEntry(targetTbl, &c, NULL) : Color2Index(&c);
		(*myColors)->ctTable[i].value = (short) index;
	}
}

// Adds the function at the head of the current device's list, so that the latest one is called first.
void AddSearch(ColorSearchUPP searchProc)
{
	GDHandle gd = GetGDevice();
	if (!searchProc || !gd || !*gd)
		return;
	Handle h = _RecordNewMMHandle(sizeof(SProcRec));
	if (!h) {
		gQDError = cNoMemErr;
		return;
	}
	((SProcPtr) *h)->nxtSrch = (*gd)->gdSearchProc;
	((SProcPtr) *h)->srchProc = searchProc;
	(*gd)->gdSearchProc = h;
	QDColorTablesChanged();
}

void AddComp(ColorComplementUPP compProc)
{
	GDHandle gd = GetGDevice();
	if (!compProc || !gd || !*gd)
		return;
	Handle h = _RecordNewMMHandle(sizeof(CProcRec));
	if (!h) {
		gQDError = cNoMemErr;
		return;
	}
	((CProcPtr) *h)->nxtComp = (*gd)->gdCompProc;
	((CProcPtr) *h)->compProc = compProc;
	(*gd)->gdCompProc = h;
}

// Takes the first element with the function out of the current device's list and disposes of the element.
void DelSearch(ColorSearchUPP searchProc)
{
	GDHandle gd = GetGDevice();
	if (!gd || !*gd)
		return;
	for (Handle *link = &(*gd)->gdSearchProc; *link && **link; link = &((SProcPtr) **link)->nxtSrch)
		if (((SProcPtr) **link)->srchProc == searchProc) {
			Handle gone = *link;
			*link = ((SProcPtr) *gone)->nxtSrch;
			_RecordDisposeMMHandle(gone);
			QDColorTablesChanged();
			return;
		}
}

void DelComp(ColorComplementUPP compProc)
{
	GDHandle gd = GetGDevice();
	if (!gd || !*gd)
		return;
	for (Handle *link = &(*gd)->gdCompProc; *link && **link; link = &((CProcPtr) **link)->nxtComp)
		if (((CProcPtr) **link)->compProc == compProc) {
			Handle gone = *link;
			*link = ((CProcPtr) *gone)->nxtComp;
			_RecordDisposeMMHandle(gone);
			return;
		}
}

// The ID that the program's search and complement functions can know their client by.
void SetClientID(short id)
{
	GDHandle gd = GetGDevice();
	if (gd && *gd)
		(*gd)->gdID = id;
}

// ---------------------------------------------------------------- pixel maps

// A pixel map made by NewPixMap: a PixMap that is zero, with a resolution of 72 dpi, and one byte after it that
// keeps the state of its pixels (GetPixelsState), then an (empty) color table. The program dereferences the handle, so it is made
// where the program can reach it (the record heap, MacRecordHeap.h), like the color table.
PixMapHandle NewPixMap(void)
{
	PixMapHandle pm = (PixMapHandle) _RecordNewMMHandle(sizeof(PixMap) + 1);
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
// The result and the argument are GWorldFlags (Imaging With QuickDraw, "Offscreen Graphics Worlds"): the state is its pixelsLocked (1 << 7)
// and pixelsPurgeable (1 << 6) bits, which a byte keeps unsigned, so that the lock bit is not sign-extended into the flags above it.
GWorldFlags GetPixelsState(PixMapHandle pm)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	return s ? (GWorldFlags) (UInt8) *s : 0;
}

void SetPixelsState(PixMapHandle pm, GWorldFlags state)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	if (s)
		*s = (SInt8) (state & 0xC0);
}

// AllowPurgePixels and NoPurgePixels set and clear the purge flag of the pixels (Imaging With QuickDraw, "Offscreen Graphics Worlds"); the pixels
// are never purged here, so the flag only takes part in GetPixelsState
void AllowPurgePixels(PixMapHandle pm)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	if (s)
		*s = (SInt8) (*s | 0x40);
}

void NoPurgePixels(PixMapHandle pm)
{
	SInt8 *s = pm && *pm ? stateOf(pm) : NULL;
	if (s)
		*s = (SInt8) (*s & ~0x40);
}

#endif /* !__LP64__ */
