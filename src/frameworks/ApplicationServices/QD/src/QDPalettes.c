/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The Palette Manager (32-bit only, as on macOS): palettes of colors that a window asks of a screen that has a color
// table, and the animation of those colors. A palette is a handle to a Palette record whose entries say the color, how it
// is used and the tolerance of a match. ActivatePalette puts the colors of the window's palette that are animated, or
// tolerant and explicit at once, into the color table of the main screen at the position of their entry (the courteous,
// dithered and tolerant entries are matched to what the table has, and an entry that is only explicit names the color the
// table has at its index, so they are not installed). The first entry of a screen's table (white) and its last (black) are
// never changed, and an entry is not installed on a screen its usage inhibits; AnimateEntry and AnimatePalette change
// an animated entry of the palette of the window and of the screen at once. A screen that has no color table (the 16 and
// 32 bit ones) takes the palettes and shows no change. The windows are those of the Window Manager, which tells the
// framework when one goes away (_QDPaletteWindowDisposed), so a new window at the address of an old one starts with no
// palette. Reference: Inside Macintosh: Advanced Color Imaging, "Palette Manager" (the QuickDraw Reference of Carbon).
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct WindowPalette {
	WindowRef window;
	PaletteHandle palette;
	short updates;
	struct WindowPalette *next;
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct WindowPalette *gWindows;

static struct WindowPalette *entryOf(WindowRef window, Boolean make)
{
	for (struct WindowPalette *w = gWindows; w; w = w->next)
		if (w->window == window)
			return w;
	if (!make)
		return NULL;
	struct WindowPalette *w = calloc(1, sizeof(*w));
	if (w) {
		w->window = window;
		w->next = gWindows;
		gWindows = w;
	}
	return w;
}

PaletteHandle NewPalette(short entries, CTabHandle srcColors, short srcUsage, short srcTolerance)
{
	if (entries < 1)
		return NULL;
	long size = (long) offsetof(Palette, pmInfo) + (long) entries * (long) sizeof(ColorInfo);
	// a Memory Manager handle, made in the record heap of a program of a 24-bit address space (which cannot reach another one)
	PaletteHandle p = (PaletteHandle) _RecordNewMMHandle((size_t) size);
	if (!p)
		return NULL;
	(*p)->pmEntries = entries;
	(*p)->pmDataFields[0] = (short) pmNoUpdates; // the update attribute (SetPaletteUpdates)
	// every entry has the usage and tolerance given (Inside Macintosh: Advanced Color Imaging, "Palette Manager", NewPalette), with the colors of the
	// table, or black where there is none
	for (short i = 0; i < entries; i++) {
		(*p)->pmInfo[i].ciUsage = srcUsage;
		(*p)->pmInfo[i].ciTolerance = srcTolerance;
	}
	if (srcColors && *srcColors)
		CTab2Palette(srcColors, p, srcUsage, srcTolerance);
	return p;
}

// The 'pltt' resource is a Palette record: the entry count, the seven data words, then the ColorInfo of each entry (Inside Macintosh: Advanced
// Color Imaging, "Palette Manager", the 'pltt' resource). A missing or short resource gives NIL.
PaletteHandle GetNewPalette(short PaletteID)
{
	Handle res = GetResource('pltt', PaletteID);
	if (!res || !*res)
		return NULL;
	long size = GetHandleSize(res);
	long head = (long) offsetof(Palette, pmInfo);
	if (size < head)
		return NULL;
	const unsigned char *r = (const unsigned char *) *res;
	short entries = (short) (r[0] << 8 | r[1]);
	if (entries < 1 || size < head + (long) entries * (long) sizeof(ColorInfo))
		return NULL;
	PaletteHandle p = NewPalette(entries, NULL, 0, 0);
	if (!p)
		return NULL;
	const unsigned char *e = r + head;
	for (short i = 0; i < entries; i++, e += sizeof(ColorInfo)) {
		ColorInfo *ci = &(*p)->pmInfo[i];
		ci->ciRGB.red = (UInt16) (e[0] << 8 | e[1]);
		ci->ciRGB.green = (UInt16) (e[2] << 8 | e[3]);
		ci->ciRGB.blue = (UInt16) (e[4] << 8 | e[5]);
		ci->ciUsage = (short) (e[6] << 8 | e[7]);
		ci->ciTolerance = (short) (e[8] << 8 | e[9]);
	}
	return p;
}

// CopyPalette copies dstLength entries (color, usage and tolerance) from srcEntry of the source to dstEntry of the destination. The
// count is limited to the entries both palettes have; a NIL palette or a start outside a palette copies nothing (Inside Macintosh: Advanced
// Color Imaging, "Palette Manager").
void CopyPalette(PaletteHandle srcPalette, PaletteHandle dstPalette, short srcEntry, short dstEntry, short dstLength)
{
	if (!srcPalette || !*srcPalette || !dstPalette || !*dstPalette || srcEntry < 0 || dstEntry < 0 || dstLength <= 0)
		return;
	short srcLeft = (short) ((*srcPalette)->pmEntries - srcEntry), dstLeft = (short) ((*dstPalette)->pmEntries - dstEntry);
	if (srcLeft <= 0 || dstLeft <= 0)
		return;
	short count = dstLength < srcLeft ? dstLength : srcLeft;
	if (count > dstLeft)
		count = dstLeft;
	memmove(&(*dstPalette)->pmInfo[dstEntry], &(*srcPalette)->pmInfo[srcEntry], (size_t) count * sizeof(ColorInfo));
}

// New entries are black, courteous and of tolerance 0 (Inside Macintosh: Advanced Color Imaging, "Palette Manager", ResizePalette).
void ResizePalette(PaletteHandle p, short size)
{
	if (!p || !*p || size < 1)
		return;
	short old = (*p)->pmEntries;
	if (_RecordSetMMHandleSize((Handle) p, (size_t) (offsetof(Palette, pmInfo) + (size_t) size * sizeof(ColorInfo))) != 0)
		return;
	if (size > old)
		memset(&(*p)->pmInfo[old], 0, (size_t) (size - old) * sizeof(ColorInfo));
	(*p)->pmEntries = size;
}

// The Palette Manager that came with System 7 (version 2.2 of 32-bit QuickDraw).
short PMgrVersion(void)
{
	return 0x0202;
}

// The Palette Manager needs no setup: the call is part of the classic startup sequence.
void InitPalettes(void)
{
}

// The current colors of the port are saved in and restored from a ColorSpec. The value field is not used.
void SaveFore(ColorSpec *c)
{
	if (!c)
		return;
	c->value = 0;
	GetForeColor(&c->rgb);
}

void SaveBack(ColorSpec *c)
{
	if (!c)
		return;
	c->value = 0;
	GetBackColor(&c->rgb);
}

void RestoreFore(const ColorSpec *c)
{
	if (c)
		RGBForeColor(&c->rgb);
}

void RestoreBack(const ColorSpec *c)
{
	if (c)
		RGBBackColor(&c->rgb);
}

void DisposePalette(PaletteHandle srcPalette)
{
	if (!srcPalette)
		return;
	pthread_mutex_lock(&gLock);
	for (struct WindowPalette *w = gWindows; w; w = w->next)
		if (w->palette == srcPalette)
			w->palette = NULL;
	pthread_mutex_unlock(&gLock);
	_RecordDisposeMMHandle((Handle) srcPalette);
}

void SetEntryColor(PaletteHandle dstPalette, short dstEntry, const RGBColor *srcRGB)
{
	if (dstPalette && *dstPalette && srcRGB && dstEntry >= 0 && dstEntry < (*dstPalette)->pmEntries)
		(*dstPalette)->pmInfo[dstEntry].ciRGB = *srcRGB;
}

void GetEntryColor(PaletteHandle srcPalette, short srcEntry, RGBColor *dstRGB)
{
	if (srcPalette && *srcPalette && dstRGB && srcEntry >= 0 && srcEntry < (*srcPalette)->pmEntries)
		*dstRGB = (*srcPalette)->pmInfo[srcEntry].ciRGB;
}

void SetEntryUsage(PaletteHandle dstPalette, short dstEntry, short srcUsage, short srcTolerance)
{
	if (dstPalette && *dstPalette && dstEntry >= 0 && dstEntry < (*dstPalette)->pmEntries) {
		(*dstPalette)->pmInfo[dstEntry].ciUsage = srcUsage;
		(*dstPalette)->pmInfo[dstEntry].ciTolerance = srcTolerance;
	}
}

void GetEntryUsage(PaletteHandle srcPalette, short srcEntry, short *dstUsage, short *dstTolerance)
{
	if (srcPalette && *srcPalette && srcEntry >= 0 && srcEntry < (*srcPalette)->pmEntries) {
		if (dstUsage)
			*dstUsage = (*srcPalette)->pmInfo[srcEntry].ciUsage;
		if (dstTolerance)
			*dstTolerance = (*srcPalette)->pmInfo[srcEntry].ciTolerance;
	}
}

// The colors of the table become the palette's, with the usage and tolerance given; a palette of another size than the table is resized to
// the table's number of entries first (Inside Macintosh: Advanced Color Imaging Reference, "Palette Manager", CTab2Palette).
void CTab2Palette(CTabHandle srcCTab, PaletteHandle dstPalette, short srcUsage, short srcTolerance)
{
	if (!srcCTab || !*srcCTab || !dstPalette || !*dstPalette)
		return;
	short entries = (short) ((*srcCTab)->ctSize + 1);
	if (entries >= 1 && entries != (*dstPalette)->pmEntries)
		ResizePalette(dstPalette, entries);
	for (short i = 0; i < (*dstPalette)->pmEntries && i <= (*srcCTab)->ctSize; i++) {
		(*dstPalette)->pmInfo[i].ciRGB = (*srcCTab)->ctTable[i].rgb;
		(*dstPalette)->pmInfo[i].ciUsage = srcUsage;
		(*dstPalette)->pmInfo[i].ciTolerance = srcTolerance;
	}
}

// The colors of the palette go into the table, entry i at value i; a table of another size than the palette is resized to the palette's
// number of entries first (Advanced Color Imaging Reference, Palette2CTab), so a program can hand it a handle of any size and get
// the whole palette. The handle is resized through the Memory Manager, which also knows the handles of a classic
// program's heap.
void Palette2CTab(PaletteHandle srcPalette, CTabHandle dstCTab)
{
	if (!srcPalette || !*srcPalette || !dstCTab || !*dstCTab)
		return;
	short entries = (*srcPalette)->pmEntries;
	long wanted = (long) offsetof(ColorTable, ctTable) + (long) entries * (long) sizeof(ColorSpec);
	if (GetHandleSize((Handle) dstCTab) != wanted || (*dstCTab)->ctSize + 1 != entries) {
		SetHandleSize((Handle) dstCTab, wanted);
		if (MemError() != noErr || !*dstCTab)
			return;
		(*dstCTab)->ctSize = (short) (entries - 1);
	}
	for (short i = 0; i < entries; i++) {
		(*dstCTab)->ctTable[i].value = i;
		(*dstCTab)->ctTable[i].rgb = (*srcPalette)->pmInfo[i].ciRGB;
	}
	CTabChanged(dstCTab);
}

void SetPalette(WindowRef dstWindow, PaletteHandle srcPalette, Boolean cUpdates)
{
	NSetPalette(dstWindow, srcPalette, (short) (cUpdates ? pmAllUpdates : pmNoUpdates));
}

void NSetPalette(WindowRef dstWindow, PaletteHandle srcPalette, short nCUpdates)
{
	if (!dstWindow)
		return;
	pthread_mutex_lock(&gLock);
	struct WindowPalette *w = entryOf(dstWindow, srcPalette != NULL);
	if (w) {
		w->palette = srcPalette;
		w->updates = nCUpdates;
	}
	pthread_mutex_unlock(&gLock);
	SetPaletteUpdates(srcPalette, nCUpdates);
}

// The update attribute is kept in the private data of the palette record.
void SetPaletteUpdates(PaletteHandle p, short updates)
{
	if (p && *p)
		(*p)->pmDataFields[0] = updates;
}

short GetPaletteUpdates(PaletteHandle p)
{
	return p && *p ? (*p)->pmDataFields[0] : (short) pmNoUpdates;
}

PaletteHandle GetPalette(WindowRef srcWindow)
{
	pthread_mutex_lock(&gLock);
	struct WindowPalette *w = entryOf(srcWindow, false);
	PaletteHandle p = w ? w->palette : NULL;
	pthread_mutex_unlock(&gLock);
	return p;
}

// The application's default palette: the one set with SetPalette((WindowPtr) -1, ...), else the 'pltt' resource with ID 0 of
// the application's own resource file, read when first needed. NULL with neither.
static PaletteHandle defaultPalette(void)
{
	static Boolean looked;
	PaletteHandle p = GetPalette((WindowRef) -1);
	if (p || looked)
		return p;
	looked = true;
	short current = CurResFile();
	UseResFile(LMGetCurApRefNum());
	if (ResError() == noErr && Get1Resource('pltt', 0))
		p = GetNewPalette(0);
	UseResFile(current);
	if (p)
		NSetPalette((WindowRef) -1, p, (short) pmNoUpdates);
	return p;
}

// The palette whose colors a window asks of the screen: its own, else the application's default one (Advanced Color Imaging,
// "Palette Manager", "Designating a Default Palette for Your Application"). NULL with neither.
static PaletteHandle shownPalette(WindowRef window)
{
	PaletteHandle p = GetPalette(window);
	return p ? p : defaultPalette();
}

// The color table of the main screen when it is indexed, NULL otherwise.
static CTabHandle screenTable(GDHandle *device)
{
	GDHandle gd = GetMainDevice();
	if (device)
		*device = gd;
	if (!gd || !*gd || !(*gd)->gdPMap || !*(*gd)->gdPMap)
		return NULL;
	const PixMap *pm = *(*gd)->gdPMap;
	return (pm->pixelSize == 8 || pm->pixelSize == 4 || pm->pixelSize == 2) && pm->pmTable && *pm->pmTable ? pm->pmTable : NULL;
}

// Whether an entry of the usage goes into the table of the device: an animated one, or one that is tolerant and explicit at once
// (Advanced Color Imaging, "Combining Color Usage for an Entry"), unless its usage inhibits it on a device of that depth and kind (the
// pmInhibit flags: 2, 4 and 8 bits, grayscale or color).
static Boolean installed(short usage, GDHandle gd)
{
	short depth = (*(*gd)->gdPMap)->pixelSize;
	Boolean color = ((*gd)->gdFlags & 1) != 0; // gdDevType
	short inhibit = depth == 2 ? (color ? pmInhibitC2 : pmInhibitG2) : depth == 4 ? (color ? pmInhibitC4 : pmInhibitG4)
		: depth == 8 ? (color ? pmInhibitC8 : pmInhibitG8) : 0;
	if (usage & inhibit)
		return false;
	return (usage & pmAnimated) != 0 || (usage & (pmTolerant | pmExplicit)) == (pmTolerant | pmExplicit);
}

// Color QuickDraw keeps white first and black last in a device's table, and the Palette Manager never changes them (Advanced Color
// Imaging, "Palette Manager").
static Boolean reservedEntry(CTabHandle table, short i)
{
	return i == 0 || i == (*table)->ctSize;
}

// A change of the screen's color table by ActivatePalette gives update events to the windows whose palettes ask for them
// (NSetPalette: pmFgUpdates while the window is the frontmost one, pmBkUpdates while it is not). The windows are the Window
// Manager's, which is above QuickDraw, so it registers what does that.
static void (*gUpdateProc)(void);

void _QDSetPaletteUpdateProc(void (*proc)(void))
{
	gUpdateProc = proc;
}

Boolean _QDPaletteWantsUpdate(WindowRef window, Boolean frontmost)
{
	pthread_mutex_lock(&gLock);
	struct WindowPalette *w = entryOf(window, false);
	Boolean own = w && w->palette;
	short updates = own ? w->updates : 0;
	pthread_mutex_unlock(&gLock);
	if (!own) {
		PaletteHandle p = defaultPalette();
		updates = GetPaletteUpdates(p);
	}
	// pmNoUpdates is the bit the three other values share with it
	return (updates & ((frontmost ? pmFgUpdates : pmBkUpdates) & ~pmNoUpdates)) != 0;
}

void ActivatePalette(WindowRef srcWindow)
{
	PaletteHandle p = shownPalette(srcWindow);
	GDHandle gd;
	CTabHandle table = screenTable(&gd);
	if (!p || !*p || !table)
		return;
	// a table that already has the colors is left alone: the screen's users are not told of a change
	Boolean changed = false;
	// The entries of animated colors are the palette's alone: other drawing does not get them as its nearest color (Advanced
	// Color Imaging, "Palette Manager", animated colors). Those of the palette that was active before are given back.
	Boolean held = false;
	for (short i = 0; i <= (*table)->ctSize; i++) {
		Boolean hold = i < (*p)->pmEntries && !reservedEntry(table, i) && installed((*p)->pmInfo[i].ciUsage, gd)
				&& ((*p)->pmInfo[i].ciUsage & pmAnimated) && !_QDDeviceEntryMarked(gd, i, kQDEntryProtected);
		if (_QDDeviceHoldAnimatedEntry(gd, i, hold))
			held = true;
	}
	for (short i = 0; i < (*p)->pmEntries && i <= (*table)->ctSize; i++)
		if (!reservedEntry(table, i) && installed((*p)->pmInfo[i].ciUsage, gd) && !_QDDeviceEntryMarked(gd, i, kQDEntryProtected)
				&& memcmp(&(*table)->ctTable[i].rgb, &(*p)->pmInfo[i].ciRGB, sizeof(RGBColor)) != 0) {
			(*table)->ctTable[i].rgb = (*p)->pmInfo[i].ciRGB;
			changed = true;
		}
	if (changed || held) {
		CTabChanged(table);
		QDDeviceTableChanged(gd);
	}
	if (changed && gUpdateProc)
		gUpdateProc();
}

static void releaseAnimatedEntries(GDHandle gd)
{
	for (short i = 0; i < 256; i++)
		_QDDeviceHoldAnimatedEntry(gd, i, false);
}

// Changes the color of an animated entry of the window's palette, and that of the screen's color table, without telling the
// screen's users: true when the screen's table changed (and *device is its device).
static Boolean animateEntryQuietly(WindowRef dstWindow, short dstEntry, const RGBColor *srcRGB, GDHandle *device)
{
	PaletteHandle p = shownPalette(dstWindow);
	if (!p || !*p || !srcRGB || dstEntry < 0 || dstEntry >= (*p)->pmEntries || !((*p)->pmInfo[dstEntry].ciUsage & pmAnimated))
		return false;
	(*p)->pmInfo[dstEntry].ciRGB = *srcRGB;
	CTabHandle table = screenTable(device);
	if (table && dstEntry <= (*table)->ctSize && !reservedEntry(table, dstEntry) && !_QDDeviceEntryMarked(*device, dstEntry, kQDEntryProtected)) {
		(*table)->ctTable[dstEntry].rgb = *srcRGB;
		return true;
	}
	return false;
}

// Changes the color of an animated entry of the window's palette, and that of the screen.
void AnimateEntry(WindowRef dstWindow, short dstEntry, const RGBColor *srcRGB)
{
	GDHandle gd;
	if (animateEntryQuietly(dstWindow, dstEntry, srcRGB, &gd))
		QDDeviceTableChanged(gd);
}

// The colors srcIndex ... of the table go to the animated entries dstEntry ... (dstLength of them: Apple's PaletteAnimation
// sample shifts a table of 256 colors down by one with source index 2, destination 1 and length 256 - 2). The screen is told once
// for all of them: what it does about a change of its table (the framebuffer's palette, every window shown again) is the same
// work however many entries changed, and a program that fades the whole palette calls this many times a second.
void AnimatePalette(WindowRef dstWindow, CTabHandle srcCTab, short srcIndex, short dstEntry, short dstLength)
{
	if (!srcCTab || !*srcCTab || dstLength <= 0 || srcIndex < 0 || srcIndex + dstLength > (*srcCTab)->ctSize + 1)
		return;
	GDHandle gd = NULL;
	Boolean changed = false;
	for (short i = 0; i < dstLength; i++)
		if (animateEntryQuietly(dstWindow, (short) (dstEntry + i), &(*srcCTab)->ctTable[srcIndex + i].rgb, &gd))
			changed = true;
	if (changed)
		QDDeviceTableChanged(gd);
}

// The color table of the screen is put back to the standard one of its depth.
void RestoreDeviceClut(GDHandle gd)
{
	if (!gd)
		gd = GetMainDevice();
	CTabHandle table = screenTable(NULL);
	if (!table || !gd || gd != GetMainDevice())
		return;
	CTabHandle standard = QDStandardColorTable((*(*gd)->gdPMap)->pixelSize); // the system's, not a 'clut' of the program
	if (!standard)
		return;
	memcpy(*table, *standard, (size_t) GetHandleSize((Handle) standard));
	DisposeCTable(standard);
	releaseAnimatedEntries(gd);
	CTabChanged(table);
	QDDeviceTableChanged(gd);
}

// The foreground and background colors of the current port become the color of the entry of the table of the main screen
// (the entry of a palette is that color once the window's palette is active).
static Boolean entryColor(short entry, RGBColor *color)
{
	CTabHandle table = screenTable(NULL);
	if (!table || entry < 0 || entry > (*table)->ctSize)
		return false;
	*color = (*table)->ctTable[entry].rgb;
	return true;
}

// The index of the current device's color table that the entry of the current port's palette is drawn with: an explicit entry
// is its own number (within the size of the table), any other is the match of its color (Inside Macintosh: Imaging With
// QuickDraw, "Palette Manager", Entry2Index).
// A port without a palette of its own has the entries of the application's default one (defaultPalette).
// GUESS: a port without any palette, and an entry that the palette does not have, give 0.
long Entry2Index(short entry)
{
	GrafPtr port = NULL;
	GetPort(&port);
	PaletteHandle palette = port ? shownPalette((WindowRef) port) : NULL;
	if (!palette || !*palette || entry < 0 || entry >= (*palette)->pmEntries)
		return 0;
	if ((*palette)->pmInfo[entry].ciUsage & pmExplicit) {
		GDHandle gd = GetGDevice();
		if (!gd || !*gd || !(*gd)->gdPMap || !*(*gd)->gdPMap)
			return 0;
		short depth = (*(*gd)->gdPMap)->pixelSize;
		return depth >= 1 && depth <= 8 ? entry & ((1 << depth) - 1) : entry;
	}
	RGBColor c = (*palette)->pmInfo[entry].ciRGB;
	return Color2Index(&c);
}

// The color and, where the entry has an index of the device to itself (the explicit and the animated ones), that index for a
// palette entry of the current port: an explicit entry is whatever the device holds at its number, any other has the color of
// the palette, whether or not the palette is active (Advanced Color Imaging, "Palette Manager", PmForeColor).
static Boolean portColor(short entry, RGBColor *color, Boolean *ownIndex)
{
	GrafPtr port = NULL;
	GetPort(&port);
	PaletteHandle palette = port ? shownPalette((WindowRef) port) : NULL;
	*ownIndex = false;
	if (!palette || !*palette || entry < 0 || entry >= (*palette)->pmEntries)
		return entryColor(entry, color);
	short usage = (*palette)->pmInfo[entry].ciUsage;
	*ownIndex = (usage & (pmExplicit | pmAnimated)) != 0;
	if (usage & pmExplicit)
		return entryColor(entry, color);
	*color = (*palette)->pmInfo[entry].ciRGB;
	return true;
}

Boolean QDPortHasPalette(GrafPtr port)
{
	return port && shownPalette((WindowRef) port);
}

// What a pixel of a map whose color table names palette entries becomes in a port with a palette (copy_pixels, QDDrawing.c, and the
// pixel patterns, QDPixPat.c). True when the port has a palette, its own or the application's default one: with the entry's color, and
// black for an entry that the palette does not have. *index is the pixel value of the main screen's table that belongs to the entry
// (an animated or an explicit one), or -1 when the color is matched as any other.
Boolean QDPaletteLinkedEntry(GrafPtr port, unsigned entry, RGBColor *color, short *index)
{
	PaletteHandle palette = port ? shownPalette((WindowRef) port) : NULL;
	GDHandle gd;
	*index = -1;
	if (!palette || !*palette)
		return false;
	// QUIRK: an entry that the palette does not have is black, not the color that the table itself has. Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2), with CopyBits, FillCRect and PaintRect.
	// Test: test_quirk_pixpat_entry_beyond_palette_is_black in tests/src/qd_pixpat_palette_entries.c
	if (entry >= (unsigned) (*palette)->pmEntries) {
		*color = (RGBColor) {0, 0, 0};
		return true;
	}
	short usage = (*palette)->pmInfo[entry].ciUsage;
	*color = (*palette)->pmInfo[entry].ciRGB;
	CTabHandle table = screenTable(&gd);
	if (!table || entry > (unsigned) (*table)->ctSize)
		return true;
	if ((usage & pmAnimated) && installed(usage, gd) && !reservedEntry(table, (short) entry) && !_QDDeviceEntryMarked(gd, (short) entry, kQDEntryProtected))
		*index = (short) entry;
	else if ((usage & pmExplicit) && !(usage & pmAnimated)) {
		*index = (short) entry;
		*color = (*table)->ctTable[entry].rgb;
	}
	return true;
}

void PmForeColor(short dstEntry)
{
	RGBColor c;
	Boolean ownIndex;
	if (!portColor(dstEntry, &c, &ownIndex))
		return;
	RGBForeColor(&c);
	if (ownIndex)
		QDPortUsePaletteIndex(true, dstEntry);
}

void PmBackColor(short dstEntry)
{
	RGBColor c;
	Boolean ownIndex;
	if (!portColor(dstEntry, &c, &ownIndex))
		return;
	RGBBackColor(&c);
	if (ownIndex)
		QDPortUsePaletteIndex(false, dstEntry);
}

// Not Apple API, and exported on purpose: the Window Manager (HIToolbox) says that a window is gone.
void _QDPaletteWindowDisposed(WindowRef window)
{
	pthread_mutex_lock(&gLock);
	for (struct WindowPalette **w = &gWindows; *w; w = &(*w)->next)
		if ((*w)->window == window) {
			struct WindowPalette *gone = *w;
			*w = gone->next;
			// its animated colors are free again, until another window's palette is activated
			releaseAnimatedEntries(GetMainDevice());
			free(gone);
			break;
		}
	pthread_mutex_unlock(&gLock);
}

void MacAnimatePalette(WindowRef dstWindow, CTabHandle srcCTab, short srcIndex, short dstEntry, short dstLength)
{
	AnimatePalette(dstWindow, srcCTab, srcIndex, dstEntry, dstLength);
}

void MacResizePalette(PaletteHandle p, short size)
{
	ResizePalette(p, size);
}

#endif /* !__LP64__ */
