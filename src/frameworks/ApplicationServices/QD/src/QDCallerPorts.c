/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Ports in the program's own storage: OpenPort, InitPort, ClosePort (the GrafPort record of Inside Macintosh: Imaging With QuickDraw,
// chapter 2) and OpenCPort, InitCPort, CloseCPort (the CGrafPort record, chapter 4). The program allocates the 108 bytes of the record
// and QuickDraw makes the port in them. Here the port is one of this framework's own (a QDPort, made like an offscreen world that draws
// into the pixels of the main screen), and the program's record is the address that stands for it: SetPort, GetPort, the drawing calls
// and CopyBits take the record's address like that of any other port (QDPortResolve), and the fields the program is documented to read
// (portRect, portBits or portPixMap, the pen and text fields, ...) are kept in the record. Fields the program writes into the record
// are taken over by the port the next time a call names it.
// GUESS: the record is brought up to date with the port when a call that returns or changes the current port runs (SetPort, GetPort,
// GetGWorld, GetQDGlobalsThePort) and when another port is named, not after each drawing call, so a program that reads pnLoc straight
// from the record right after a drawing call sees the value of the last of those calls. portRect, the pixel map or BitMap and the
// region handles do not change by drawing.
// A pixel map of the program's own stored in the portPixMap field of a CGrafPort record is the port's pixels from then on, as SetPortPix would
// make them (the QUIRK at takeStoredPixMap below).
// Test: tests/ppc-appservices/qdcp.c
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <stdlib.h>
#include <string.h>

void _QDPortUsePixels(CGrafPtr port, PixMapHandle pm);

struct QDCallerPort {
	struct QDCallerPort *next;
	void *record;
	struct QDPort *port;
	Boolean color;
	Boolean external; // the record is kept by another layer (_QDPortSetProgramAddress): only the address is known here
	uint8_t baseline[QD_PORT_RECORD_SIZE]; // the record as QuickDraw last wrote or read it: a difference is the program's own write
	uint8_t shown[QD_PORT_RECORD_SIZE];    // the port as the record last showed it: a difference is a change a call made to the port
	PixMap pixBaseline;                    // the port's pixel map as QuickDraw last wrote it (a color port: the program edits it through its handle)
	CTabHandle bitsTable;                  // the table of the 1-bit pixel map that stands for a BitMap the program wrote into portBits (a GrafPort)
};

static struct QDCallerPort *gCallers;

// The fields of the record that a program writes to change a port: the offset and length of each (the layout is the one of the
// GrafPort and of the CGrafPort where both have the field; `color` fields are those of the CGrafPort only)
static const struct { uint8_t offset, length; Boolean color; } kProgramFields[] = {
	{ 12, 4, true },  // chExtra and pnLocHFrac
	{ 16, 8, false }, // portRect
	{ 36, 12, true }, // rgbFgColor and rgbBkColor
	{ 48, 4, false }, // pnLoc
	{ 52, 4, false }, // pnSize
	{ 56, 2, false }, // pnMode
	{ 66, 2, false }, // pnVis
	{ 68, 2, false }, // txFont
	{ 70, 1, false }, // txFace
	{ 72, 2, false }, // txMode
	{ 74, 2, false }, // txSize
	{ 76, 4, false }, // spExtra
	{ 104, 4, false } // grafProcs
};

static struct QDCallerPort *find(const void *address) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		if (c->record == address || c->port == address)
			return c;
	return NULL;
}

// What the port's state looks like as the record of the program's kind of port
static void image(const struct QDCallerPort *c, uint8_t *img) {
	const struct QDPort *p = c->port;

	memcpy(img, p, QD_PORT_RECORD_SIZE);
	if (c->color)
		return;
	// the GrafPort record has the BitMap of the port at offset 2 (baseAddr, rowBytes with its high bit clear, bounds), the patterns as
	// bit patterns in place of the pixel pattern handles and the colors, and no place for chExtra and the pen's fraction
	Ptr base = p->pixMap.baseAddr;
	short rowBytes = (short) (p->pixMap.rowBytes & 0x3FFF);
	memset(img + 2, 0, 14);
	memcpy(img + 2, &base, 4);
	memcpy(img + 6, &rowBytes, 2);
	memcpy(img + 8, &p->pixMap.bounds, 8);
	memcpy(img + 32, &p->bkPat, 8);
	memcpy(img + 40, &p->fillPat, 8);
	memcpy(img + 58, &p->penPat, 8);
}

// A GrafPort's portBits is the BitMap the port draws into (Imaging With QuickDraw, "The GrafPort Record" and "SetPortBits"): a program that
// writes the base address, row size and bounds into the record's BitMap makes the port draw into those bits, and a mask or a source named
// by that BitMap in CopyBits, CopyMask or CopyDeepMask is the program's bits. The BitMap of one bit a pixel is the pixel map of the port
// from the next call that names the record (GUESS QD2: when the program's write is looked at); the BitMap that the record showed (the
// main screen's) gives the port the screen's pixels again. A BitMap that does not hold its rows (a row size that is not positive or too
// short for the bounds, a handle in place of the base address) is not taken.
// Test: tests/ppc-appservices/qdcp.c (bits_mask)
static void adoptBitMap(struct QDCallerPort *c) {
	const uint8_t *bits = (const uint8_t *) c->record + 2;
	Ptr base;
	short rowBytes;
	Rect bounds;

	memcpy(&base, bits, sizeof base);
	memcpy(&rowBytes, bits + 4, sizeof rowBytes);
	memcpy(&bounds, bits + 6, sizeof bounds);
	if (base == NULL || rowBytes <= 0 || (rowBytes & 0xC000) != 0 || bounds.right <= bounds.left || bounds.bottom <= bounds.top ||
		(bounds.right - bounds.left + 7) / 8 > rowBytes)
		return;
	GDHandle main = GetMainDevice();
	if (main != NULL && *main != NULL && (*main)->gdPMap != NULL && *(*main)->gdPMap != NULL && (*(*main)->gdPMap)->baseAddr == base) {
		_QDPortUsePixels((CGrafPtr) c->port, (*main)->gdPMap);
		return;
	}
	if (c->bitsTable == NULL)
		c->bitsTable = GetCTable(1);
	PixMap map;
	PixMap *mapPtr = &map;
	memset(&map, 0, sizeof map);
	map.baseAddr = base;
	map.rowBytes = (short) (0x8000 | rowBytes);
	map.bounds = bounds;
	map.hRes = map.vRes = 0x00480000;
	map.pixelSize = 1;
	map.cmpCount = 1;
	map.cmpSize = 1;
	map.pixelFormat = 1;
	map.pmTable = c->bitsTable;
	_QDPortUsePixels((CGrafPtr) c->port, &mapPtr);
}

static void takeOver(struct QDCallerPort *c) {
	if (c->external)
		return;
	uint8_t *record = c->record, *state = (uint8_t *) c->port;

	for (unsigned i = 0; i < sizeof kProgramFields / sizeof kProgramFields[0]; i++) {
		unsigned off = kProgramFields[i].offset, len = kProgramFields[i].length;
		if (kProgramFields[i].color && !c->color)
			continue;
		if (memcmp(record + off, c->baseline + off, len) != 0) {
			memcpy(state + off, record + off, len);
			memcpy(c->baseline + off, record + off, len);
		}
	}
	// the BitMap of a GrafPort record
	if (!c->color && memcmp(record + 2, c->baseline + 2, 14) != 0) {
		memcpy(c->baseline + 2, record + 2, 14); // first: taking the BitMap over names the record again
		adoptBitMap(c);
	}
	// The pixels of a color port are the pixel map behind its portPixMap handle, which the program may change in two ways: it stores a pixel map
	// of its own in the record's portPixMap field, or it edits the fields of the port's pixel map in place (base address, row size, bounds,
	// depth) through GetPortPixMap or the field. Either way the port draws into the map from the next call that names it, as SetPortPix would
	// make it, and takes the map's fields as they are then, since the program may fill them in after it has stored the handle.
	if (c->color) {
		PixMapHandle pm;
		memcpy(&pm, record + 2, sizeof pm);
		struct QDPort *p = c->port;
		if (pm != NULL && *pm != NULL && (*pm)->baseAddr != NULL && (pm != p->portPixMap || memcmp(*pm, &c->pixBaseline, sizeof(PixMap)) != 0)) {
			_QDPortAdoptPixMap(p, pm);
			c->pixBaseline = p->pixMap;
			memcpy(c->baseline + 2, &pm, sizeof pm);
		}
	}
}

// The record shows the port as it is now (what the program wrote into it is not looked at)
static void show(struct QDCallerPort *c) {
	uint8_t img[QD_PORT_RECORD_SIZE];

	image(c, img);
	memcpy(c->record, img, sizeof img);
	memcpy(c->baseline, img, sizeof img);
	memcpy(c->shown, img, sizeof img);
	c->pixBaseline = c->port->pixMap;
}

// What the program wrote into the record goes to the port first, then the record shows the port. Only the bytes of fields that the
// port changed since the record last showed it are written: QuickDraw writes a field of the record when a call changes it, and
// otherwise leaves the record's memory alone. A record the program no longer keeps (one in a stack frame that has returned, which
// the program never closed) can be memory the program uses for something else by now, and is not written where nothing changed.
// That includes bytes the program wrote that the port did not take, such as a BitMap that does not hold its rows: the port is
// compared with what the record showed, not with what the program left there.
static void publish(struct QDCallerPort *c) {
	uint8_t img[QD_PORT_RECORD_SIZE];

	if (c->external)
		return;
	takeOver(c);
	image(c, img);
	uint8_t *record = c->record;
	for (unsigned i = 0; i < sizeof img; i++)
		if (img[i] != c->shown[i])
			record[i] = c->baseline[i] = img[i];
	memcpy(c->shown, img, sizeof img);
	c->pixBaseline = c->port->pixMap;
}

// SetPortBits: the BitMap of the current port, when that is a GrafPort the program opened, is replaced as if the program had written the
// record's portBits itself (Imaging With QuickDraw, "SetPortBits")
Boolean QDCallerPortSetBits(const BitMap *bm) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next) {
		if ((GrafPtr) c->port != gCurrentPort || c->color || c->external)
			continue;
		publish(c); // what the program wrote before this call goes first
		memcpy(c->record + 2, bm, 14);
		takeOver(c);
		publish(c);
		return true;
	}
	return false;
}

// QUIRK: a pixel map stored in the portPixMap field of a color port's record (one the program got from QuickDraw or the
// Window Manager, too) is what the port draws into from the next call that names it, and the port's own pixels once its own
// handle is back in the field. Evidence: inference from Inside Macintosh: Imaging With QuickDraw (the record layout: a
// port draws into the map its portPixMap leads to; the book names SetPortPix for changing it), not observed on a Mac,
// approved by the maintainer. Tests: tests/src/qd_port_pixmap_field.c, tests/m68k-classic/portmap1.
// The field can name anything, such as a handle the program has disposed of: a map is taken only when it and the two ends
// of its pixels can be read and its rows fit, else the port stays as it was.
// A handle that was not taken stays in the field, so that every call that names the port sees it again: it is not tested
// again (which takes system calls) while it, its master pointer and the map are what they were.
static Boolean refusedBefore(const struct QDPort *p, PixMapHandle stored) {
	if (stored != p->refusedHandle)
		return false;
	if (p->refusedMaster == NULL)
		return true;
	return *stored == p->refusedMaster && (!p->refusedReadable || memcmp(*stored, &p->refusedMap, sizeof(PixMap)) == 0);
}

static void takeStoredPixMap(struct QDPort *p) {
	if (p == NULL || !QDPortIsLive(p) || p->grafPortLayout)
		return;
	PixMapHandle stored = p->portPixMap;
	if (stored == NULL || stored == (p->pixMapOverride ? p->pixMapOverride : &p->pixMapPtr)) {
		p->refusedHandle = NULL;
		return;
	}
	if (refusedBefore(p, stored))
		return;
	p->refusedHandle = stored;
	p->refusedMaster = NULL;
	p->refusedReadable = false;
	if (!_QDReadable(stored, sizeof *stored))
		return;
	p->refusedMaster = *stored;
	if (!_QDReadable(*stored, sizeof(PixMap)))
		return;
	const PixMap *map = *stored;
	p->refusedMap = *map;
	p->refusedReadable = true;
	long width = map->bounds.right - map->bounds.left, height = map->bounds.bottom - map->bounds.top;
	long rowBytes = map->rowBytes & 0x3FFF;
	short depth = map->pixelSize;
	if (!(depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 || depth == 32) || width <= 0 || height <= 0
			|| width * depth > rowBytes * 8 || !_QDReadable(_QDStripBaseAddress(map->baseAddr), (size_t) (rowBytes * height)))
		return;
	p->refusedHandle = NULL;
	_QDPortAdoptPixMap(p, stored);
}

struct QDPort *QDPortResolve(const void *address) {
	if (address == NULL)
		return NULL;
	struct QDCallerPort *c = gCallers != NULL ? find(address) : NULL;
	if (c == NULL) {
		takeStoredPixMap((struct QDPort *) address);
		QDPortTakeRowBytes((struct QDPort *) address);
		return (struct QDPort *) address;
	}
	takeOver(c);
	return c->port;
}

void QDCallerPortsPublish(void) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		publish(c);
}

GrafPtr QDPortAddress(struct QDPort *port) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		if (c->port == port)
			return (GrafPtr) c->record;
	return (GrafPtr) port;
}

struct QDPort *QDPortFromBitsInRecord(const void *bits) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		if (!c->external && !c->color && (const char *) c->record + 2 == (const char *) bits) {
			takeOver(c);
			return c->port;
		}
	return NULL;
}

Boolean QDPortIsColor(const struct QDPort *port) {
	if (port->grafPortLayout)
		return false;
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		if (!c->external && c->port == port)
			return c->color;
	return true;
}

static void forget(struct QDCallerPort *c) {
	for (struct QDCallerPort **link = &gCallers; *link; link = &(*link)->next)
		if (*link == c) {
			*link = c->next;
			break;
		}
	c->port->callerRecord = NULL;
	if (c->bitsTable != NULL)
		DisposeCTable(c->bitsTable);
	free(c);
}

void QDCallerPortsForgetPort(struct QDPort *port) {
	for (struct QDCallerPort *c = gCallers; c; c = c->next)
		if (c->external && c->port == port) {
			forget(c);
			return;
		}
}

// For a layer that keeps its own port records in the program's memory (the 68k Toolbox of CFM programs): the program knows the port by the
// address of its record, which GetPort and GetQDGlobalsThePort then answer and every call that takes a port accepts, so that the port a
// Toolbox record holds (a TextEdit record's inPort) is the one the program knows. NULL removes the address.
// Test: tests/m68k-classic/portprocs1; tests/m68k-classic/check_grafport.c
void _QDPortSetProgramAddress(CGrafPtr port, void *address) {
	struct QDPort *p = (struct QDPort *) port;

	if (p == NULL)
		return;
	QDCallerPortsForgetPort(p);
	if (address == NULL || address == (void *) p)
		return;
	struct QDCallerPort *old = find(address);
	if (old != NULL) {
		if (!old->external)
			return;
		forget(old);
	}
	struct QDCallerPort *c = calloc(1, sizeof *c);
	if (c == NULL)
		return;
	c->record = address;
	c->port = p;
	c->external = true;
	p->callerRecord = address;
	c->next = gCallers;
	gCallers = c;
}

// The port behind an address a program may know it by
CGrafPtr _QDPortAtAddress(const void *address) {
	return (CGrafPtr) QDPortResolve(address);
}

static void closeRecord(void *record, Boolean color) {
	struct QDCallerPort *c = record ? find(record) : NULL;

	if (c == NULL || c->external || c->record != record || c->color != color)
		return;
	struct QDPort *port = c->port;
	forget(c);
	DisposeGWorld((GWorldPtr) port);
}

static void openRecord(void *record, Boolean color) {
	if (record == NULL)
		return;
	if (find(record) != NULL)
		closeRecord(record, find(record)->color);
	Rect bounds = { 0, 0, 480, 640 };
	GDHandle main = GetMainDevice();
	if (main != NULL && *main != NULL && !EmptyRect(&(*main)->gdRect))
		bounds = (*main)->gdRect;
	GWorldPtr world = NULL;
	// a GrafPort is a 1-bit port (the BitMap of the screen is what it points at), a CGrafPort has the depth of the screen
	if (_QDNewSystemGWorld(&world, color ? 0 : 1, &bounds) != noErr)
		return;
	struct QDCallerPort *c = calloc(1, sizeof *c);
	if (c == NULL) {
		DisposeGWorld(world);
		return;
	}
	// the pixels of a new port are those of the screen (Imaging With QuickDraw, "OpenPort" and "OpenCPort"); a color port's pixel map is a
	// copy of the current device's, its color table included ("InitCPort"), which is the screen's unless the program made a device of its own
	// and set it before it opened the port
	GDHandle device = color ? GetGDevice() : main;
	if (device == NULL || *device == NULL || (*device)->gdPMap == NULL || *(*device)->gdPMap == NULL || (*(*device)->gdPMap)->baseAddr == NULL)
		device = main;
	if (device != NULL && *device != NULL && (*device)->gdPMap != NULL && *(*device)->gdPMap != NULL && (*(*device)->gdPMap)->baseAddr != NULL)
		_QDPortUsePixels((CGrafPtr) world, (*device)->gdPMap);
	c->record = record;
	c->port = (struct QDPort *) world;
	c->color = color;
	c->port->callerRecord = record;
	c->port->exposed = true; // the program reads where the pixels are from its record
	c->port->openedPort = true;
	c->next = gCallers;
	gCallers = c;
	QDPortUpdateColorIndex(c->port, true); // a GrafPort holds color numbers, not pixel values
	QDPortUpdateColorIndex(c->port, false);
	show(c);
	gCurrentPort = (GrafPtr) c->port;
}

static void initRecord(void *record, Boolean color) {
	struct QDCallerPort *c = record ? find(record) : NULL;

	if (c == NULL || c->external || c->record != record || c->color != color)
		return;
	struct QDPort *p = c->port;
	// the defaults of a new port (Imaging With QuickDraw, "InitPort"): the port rectangle of the pixels, a visible region of all of
	// it, wide open clipping, the black pen of size 1 by 1 and the system font in the plain face
	p->portRect = p->pixMap.bounds;
	if (p->visRgn)
		RectRgn(p->visRgn, &p->portRect);
	if (p->clipRgn)
		DisposeRgn(p->clipRgn);
	p->clipRgn = NULL;
	p->penLoc.h = p->penLoc.v = 0;
	p->penSize.h = p->penSize.v = 1;
	p->penMode = 8; // patCopy
	p->penVis = 0;
	p->txFont = 0;
	p->txFace = 0;
	p->txMode = 1; // srcOr
	p->txSize = 0;
	p->spExtra = 0;
	p->chExtra = 0;
	p->fracHPen = (short) 0x8000;
	p->fgColor = (RGBColor) { 0, 0, 0 };
	p->bkColor = (RGBColor) { 0xFFFF, 0xFFFF, 0xFFFF };
	QDPortUpdateColorIndex(p, true);
	QDPortUpdateColorIndex(p, false);
	p->grafProcs = NULL;
	show(c);
	gCurrentPort = (GrafPtr) p;
}

void OpenPort(GrafPtr port) { openRecord(port, false); }
void OpenCPort(CGrafPtr port) { openRecord(port, true); }
void InitPort(GrafPtr port) { initRecord(port, false); }
void InitCPort(CGrafPtr port) { initRecord(port, true); }
void ClosePort(GrafPtr port) { closeRecord(port, false); }
void CloseCPort(CGrafPtr port) { closeRecord(port, true); }

#endif
