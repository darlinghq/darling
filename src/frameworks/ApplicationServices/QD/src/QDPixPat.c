/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Pixel patterns of QuickDraw (32-bit only, as on macOS): NewPixPat, CopyPixPat, DisposePixPat, MakeRGBPat, GetPixPat,
// PenPixPat, BackPixPat and the accessors of the pixel patterns of a port. A pixel pattern is a PixPat record (28
// bytes) whose handles hold a pixel map, its pixels and some private data. The drawing with them is in QDDrawing.c, which
// asks QDPixPatColor for the pattern's pixel at a position. Reference: Inside Macintosh: Imaging With QuickDraw
// ("Pixel Patterns") and the QuickDraw Reference (Carbon); the contents of the records the calls make were observed
// on Mac OS X 10.14.4 (i386, tier 2), see tests/src/qd_pixel_patterns.c and probes pp1.c to pp3.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/Resources.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { kPixPatBitmap = 0, kPixPatPixMap = 1, kPixPatRGB = 2 };

SInt32 GetCTSeed(void);

// The 'PAT ' resource of an ID: the 8 bytes of a pattern, a handle that stays in the resource map like the one of GetResource (the
// pattern is bytes, so it has no byte order). NULL when there is no such resource (ResError stays noErr, as with GetResource)
// or it is shorter than a pattern. Reference: Inside Macintosh: Imaging With QuickDraw (Patterns), GetPattern. Test: tests/src/qd_get_pattern.c
PatHandle GetPattern(short patternID)
{
	Handle res = GetResource('PAT ', patternID);
	if (!res || GetHandleSize(res) < 8)
		return NULL;
	return (PatHandle) res;
}

// One pattern of the 'PAT#' list resource, a count word and then that many patterns of 8 bytes. An index that is not from 1 to the
// count, a short list, a missing list or a NULL destination leave the destination alone (the book says nothing for them; ResError
// tells a missing list). Reference: Inside Macintosh: Imaging With QuickDraw (Patterns), GetIndPattern.
void GetIndPattern(Pattern *thePattern, short patternListID, short index)
{
	Handle res = GetResource('PAT#', patternListID);
	if (!res || !thePattern || GetHandleSize(res) < 2)
		return;
	const unsigned char *b = (const unsigned char *) *res;
	long count = (b[0] << 8) | b[1];
	if (index < 1 || index > count || GetHandleSize(res) < 2 + 8L * index)
		return;
	memcpy(thePattern, b + 2 + 8 * (index - 1), 8);
}

static CTabHandle make_ctab(int entries)
{
	CTabHandle t = (CTabHandle) _RecordNewMMHandle(offsetof(ColorTable, ctTable) + (size_t) entries * sizeof(ColorSpec));
	if (t) {
		(*t)->ctSeed = GetCTSeed();
		(*t)->ctSize = (short) (entries - 1);
		(*t)->ctTable[0].rgb = (RGBColor) {0xFFFF, 0xFFFF, 0xFFFF};
		(*t)->ctTable[1].value = 1;
	}
	return t;
}

// A pixel map record (50 bytes) for the pattern, with a color table of `entries` entries (the first two are white and
// black), which the caller fills in further.
static PixMapHandle make_map(short rowBytes, short width, short height, short depth, short cmpCount, short pixelType,
		OSType format, int entries)
{
	PixMapHandle pm = (PixMapHandle) _RecordNewMMHandle(sizeof(PixMap));
	CTabHandle t = make_ctab(entries);
	if (!pm || !t) {
		if (pm) DisposeHandle((Handle) pm);
		if (t) DisposeHandle((Handle) t);
		return NULL;
	}
	PixMap *m = *pm;
	m->rowBytes = rowBytes;
	SetRect(&m->bounds, 0, 0, width, height);
	m->hRes = m->vRes = 72 << 16;
	m->pixelType = pixelType;
	m->pixelSize = depth;
	m->cmpCount = cmpCount;
	m->cmpSize = depth / cmpCount;
	m->pixelFormat = format;
	m->pmTable = t;
	return pm;
}

static void free_parts(QDPixPatHandle pp)
{
	QDPixPatRec *r = *pp;
	if (r->patMap) {
		PixMapHandle pm = (PixMapHandle) r->patMap;
		if (*pm && (*pm)->pmTable)
			DisposeHandle((Handle) (*pm)->pmTable);
		DisposeHandle((Handle) pm);
	}
	if (r->patData) DisposeHandle(r->patData);
	if (r->patXData) DisposeHandle(r->patXData);
	if (r->patXMap) DisposeHandle(r->patXMap);
	r->patMap = NULL;
	r->patData = r->patXData = r->patXMap = NULL;
}

static Boolean fill_private(QDPixPatHandle pp)
{
	QDPixPatRec *r = *pp;
	r->patXData = _RecordNewMMHandle(0);
	r->patXMap = _RecordNewMMHandle(36);
	r->patXValid = -1;
	return r->patXData && r->patXMap;
}

QDPixPatHandle QDPixPatNew(void)
{
	// the pattern and its parts are handles the program reads (a PixPat record, Imaging With QuickDraw), made where it can reach
	// them: the record heap (MacRecordHeap.h)
	QDPixPatHandle pp = (QDPixPatHandle) _RecordNewMMHandle(sizeof(QDPixPatRec));
	if (!pp)
		return NULL;
	QDPixPatRec *r = *pp;
	r->patType = kPixPatPixMap;
	r->patData = _RecordNewMMHandle(8);
	r->patMap = make_map((short) (0x8000 | 32), 4, 4, 32, 4, 16, 0x20, 2);
	// the pattern the call makes is 50% gray in its bit pattern
	static const uint8_t gray[8] = {0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA};
	memcpy(r->pat1Data.pat, gray, 8);
	if (!r->patData || !r->patMap || !fill_private(pp)) {
		free_parts(pp);
		DisposeHandle((Handle) pp);
		return NULL;
	}
	(*(PixMapHandle) r->patMap)->baseAddr = *r->patData;
	return pp;
}

void QDPixPatDispose(QDPixPatHandle pp)
{
	if (!pp)
		return;
	if (*pp)
		free_parts(pp);
	DisposeHandle((Handle) pp);
}

QDPixPatHandle NewPixPat(void)
{
	QDPixPatHandle pp = QDPixPatNew();
	if (!pp)
		gQDError = cNoMemErr;
	return pp;
}

void DisposePixPat(QDPixPatHandle pp)
{
	QDPixPatDispose(pp);
}

static Handle dup_handle(Handle h)
{
	long n = GetHandleSize(h);
	Handle c = _RecordNewMMHandle(n > 0 ? (size_t) n : 0);
	if (c && n > 0)
		memcpy(*c, *h, (size_t) n);
	return c;
}

static PixMapHandle dup_map(PixMapHandle pm)
{
	PixMapHandle c = (PixMapHandle) dup_handle((Handle) pm);
	if (!c)
		return NULL;
	if ((*pm)->pmTable) {
		(*c)->pmTable = (CTabHandle) dup_handle((Handle) (*pm)->pmTable);
		if (!(*c)->pmTable) {
			DisposeHandle((Handle) c);
			return NULL;
		}
	}
	return c;
}

// Replaces what dstPP holds by a copy of what srcPP holds; the expanded data is private and starts empty.
void CopyPixPat(QDPixPatHandle srcPP, QDPixPatHandle dstPP)
{
	if (!srcPP || !*srcPP || !dstPP || !*dstPP || srcPP == dstPP)
		return;
	QDPixPatRec s = **srcPP;
	PixMapHandle map = s.patMap ? dup_map((PixMapHandle) s.patMap) : NULL;
	Handle data = s.patData ? dup_handle(s.patData) : NULL;
	if ((s.patMap && !map) || (s.patData && !data)) {
		if (map) DisposeHandle((Handle) map);
		if (data) DisposeHandle(data);
		gQDError = cNoMemErr;
		return;
	}
	free_parts(dstPP);
	QDPixPatRec *d = *dstPP;
	d->patType = s.patType;
	d->patMap = map;
	d->patData = data;
	d->pat1Data = s.pat1Data;
	if (map && data)
		(*map)->baseAddr = *data;
	fill_private(dstPP);
}

void QDPixPatRelease(QDPixPatHandle *slot, Boolean *owned)
{
	if (*slot && (!owned || *owned))
		QDPixPatDispose(*slot);
	*slot = NULL;
	if (owned)
		*owned = false;
}

QDPixPatHandle QDPixPatClone(QDPixPatHandle pp)
{
	QDPixPatHandle c = QDPixPatNew();
	if (c && pp && *pp)
		CopyPixPat(pp, c);
	return c;
}

// A pattern that is a bit pattern (patType 0): an 8 by 8 one-bit map.
static QDPixPatHandle from_pattern(const QDPattern *pat)
{
	QDPixPatHandle pp = QDPixPatNew();
	if (!pp)
		return NULL;
	QDPixPatRec *r = *pp;
	PixMapHandle pm = make_map(1, 8, 8, 1, 1, 0, 0, 2);
	if (!pm) {
		QDPixPatDispose(pp);
		return NULL;
	}
	PixMapHandle old = (PixMapHandle) r->patMap;
	DisposeHandle((Handle) (*old)->pmTable);
	DisposeHandle((Handle) old);
	r->patMap = pm;
	r->patType = kPixPatBitmap;
	memcpy(*r->patData, pat->pat, 8);
	r->pat1Data = *pat;
	(*pm)->baseAddr = *r->patData;
	return pp;
}

// An RGB pattern: an 8 by 8 pattern of two bits with a table of five entries, the last of which is the color. The
// pixels (indexes 2 and 3 alternating with 0 and 1) are what the call makes; drawing at 16 and 32 bits uses the exact color.
void MakeRGBPat(QDPixPatHandle pp, const RGBColor *color)
{
	if (!pp || !*pp || !color)
		return;
	PixMapHandle pm = make_map(2, 8, 8, 2, 1, 0, 0, 5);
	Handle data = _RecordNewMMHandle(16);
	if (!pm || !data) {
		if (pm) { DisposeHandle((Handle) (*pm)->pmTable); DisposeHandle((Handle) pm); }
		if (data) DisposeHandle(data);
		gQDError = cNoMemErr;
		return;
	}
	for (int i = 0; i < 16; i += 4) {
		(*data)[i] = (*data)[i + 1] = (char) 0xBB;
		(*data)[i + 2] = (*data)[i + 3] = 0x11;
	}
	CTabHandle t = (*pm)->pmTable;
	(*t)->ctTable[4].value = 4;
	(*t)->ctTable[4].rgb = *color;
	free_parts(pp);
	QDPixPatRec *r = *pp;
	r->patType = kPixPatRGB;
	r->patMap = pm;
	r->patData = data;
	static const uint8_t pat[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};
	memcpy(r->pat1Data.pat, pat, 8);
	(*pm)->baseAddr = NULL;
	fill_private(pp);
}

// ---------------------------------------------------------------- reading a pattern

static uint16_t widen(unsigned v, int bits) { return (uint16_t) (v * 0xFFFFu / ((1u << bits) - 1)); }

static RGBColor ctab_lookup(CTabHandle t, unsigned index, unsigned depth)
{
	if (t && *t) {
		int n = (*t)->ctSize + 1;
		if ((*t)->ctFlags & 0x8000) {
			if ((int) index < n) return (*t)->ctTable[index].rgb;
		} else {
			for (int i = 0; i < n; i++)
				if ((unsigned) (*t)->ctTable[i].value == index) return (*t)->ctTable[i].rgb;
		}
	}
	unsigned mask = depth >= 8 ? 255 : (1u << depth) - 1;
	uint16_t g = (uint16_t) (0xFFFF - index * 0xFFFF / mask);
	return (RGBColor) {g, g, g};
}

// The color of a pixel value of a pattern whose color table names palette entries (bit 14 of ctFlags): the position in the table is
// the pixel value, as in a pixel map that CopyBits copies (palette_link, QDDrawing.c), and the value field names the entry of the palette
// of the port that is drawn into. A port without any palette takes the table's own color.
static RGBColor palette_ctab_lookup(CTabHandle t, unsigned position, unsigned depth, GrafPtr port, short *index)
{
	if (position > (unsigned) (*t)->ctSize)
		return ctab_lookup(NULL, position, depth);
	RGBColor color;
	if (QDPaletteLinkedEntry(port, (unsigned) (uint16_t) (*t)->ctTable[position].value, &color, index))
		return color;
	return (*t)->ctTable[position].rgb;
}

// What the pattern puts at the pixel x, y of the port: 0 nothing (an unusable pattern), 1 a bit of the bit pattern
// (patType 0, in *bit: drawn in the foreground or background color), 2 a color in *color, with in *index the pixel value of the
// screen that belongs to it (a palette entry that has one) or -1.
int QDPixPatColor(QDPixPatHandle pp, GrafPtr port, int x, int y, RGBColor *color, short *index, Boolean *bit)
{
	*index = -1;
	if (!pp || !*pp)
		return 0;
	QDPixPatRec *r = *pp;
	if (!r->patMap || !*r->patMap || !r->patData || !*r->patData)
		return 0;
	PixMap *m = *(PixMapHandle) r->patMap;
	long size = GetHandleSize(r->patData);
	const uint8_t *d = (const uint8_t *) *r->patData;
	if (r->patType == kPixPatRGB) {
		CTabHandle t = m->pmTable;
		if (!t || !*t || (*t)->ctSize < 4)
			return 0;
		*color = (*t)->ctTable[4].rgb;
		return 2;
	}
	if (r->patType == kPixPatBitmap) {
		if (size < 8)
			return 0;
		*bit = (d[y & 7] >> (7 - (x & 7))) & 1;
		return 1;
	}
	if (r->patType != kPixPatPixMap)
		return 0;
	int w = m->bounds.right - m->bounds.left, h = m->bounds.bottom - m->bounds.top;
	int depth = m->pixelSize, rowBytes = m->rowBytes & 0x3FFF;
	if (w <= 0 || h <= 0 || rowBytes <= 0)
		return 0;
	int tx = x % w, ty = y % h;
	if (tx < 0) tx += w;
	if (ty < 0) ty += h;
	long bitOffset = (long) tx * depth, off = (long) ty * rowBytes + (bitOffset >> 3);
	if (off + (depth >= 8 ? depth / 8 : 1) > size)
		return 0;
	if (depth <= 8) {
		unsigned mask = (1u << depth) - 1, value = (d[off] >> (8 - depth - (bitOffset & 7))) & mask;
		CTabHandle t = m->pmTable;
		*color = t && *t && ((*t)->ctFlags & kQDColorTablePalette) ? palette_ctab_lookup(t, value, (unsigned) depth, port, index)
			: ctab_lookup(t, value, (unsigned) depth);
		return 2;
	}
	if (depth == 16) {
		unsigned v = (unsigned) d[off] << 8 | d[off + 1];
		*color = (RGBColor) {widen((v >> 10) & 31, 5), widen((v >> 5) & 31, 5), widen(v & 31, 5)};
		return 2;
	}
	if (depth == 32) {
		*color = (RGBColor) {(uint16_t) (d[off + 1] * 0x101), (uint16_t) (d[off + 2] * 0x101), (uint16_t) (d[off + 3] * 0x101)};
		return 2;
	}
	return 0;
}

// ---------------------------------------------------------------- the patterns of a port

static void copy_out(QDPixPatHandle src, QDPixPatHandle dst)
{
	CopyPixPat(src, dst);
}

// Gives dst (a pattern the caller made) what the port uses: the pixel pattern that was set or, when there is none,
// the bit pattern as a pattern of type 0. Without a destination there is nothing to return.
static QDPixPatHandle get_port(CGrafPtr port, QDPixPatHandle set, const QDPattern *bits, QDPixPatHandle dst)
{
	struct QDPort *p = PORT_FROM(port);
	if (!dst || !*dst || !p || !QDPortIsLive(p))
		return NULL;
	if (set) {
		copy_out(set, dst);
	} else {
		QDPixPatHandle t = from_pattern(bits);
		if (t) { copy_out(t, dst); QDPixPatDispose(t); }
	}
	return dst;
}

QDPixPatHandle GetPortPenPixPat(CGrafPtr port, QDPixPatHandle penPattern)
{
	struct QDPort *p = PORT_FROM(port);
	return get_port(port, p ? p->penPix : NULL, p ? &p->penPat : NULL, penPattern);
}

QDPixPatHandle GetPortBackPixPat(CGrafPtr port, QDPixPatHandle backPattern)
{
	struct QDPort *p = PORT_FROM(port);
	return get_port(port, p ? p->bkPix : NULL, p ? &p->bkPat : NULL, backPattern);
}

QDPixPatHandle GetPortFillPixPat(CGrafPtr port, QDPixPatHandle fillPattern)
{
	struct QDPort *p = PORT_FROM(port);
	return get_port(port, p ? p->fillPix : NULL, p ? &p->fillPat : NULL, fillPattern);
}

static void set_port(CGrafPtr port, QDPixPatHandle *slot, Boolean *owned, QDPixPatHandle pp)
{
	if (!pp || !*pp)
		return;
	QDPixPatHandle c = QDPixPatClone(pp);
	if (!c) {
		gQDError = cNoMemErr;
		return;
	}
	QDPixPatRelease(slot, owned);
	*slot = c;
	if (owned)
		*owned = true;
}

// The calls copy the pattern: later changes to the handle the caller passed do not affect the port.
void SetPortPenPixPat(CGrafPtr port, QDPixPatHandle penPattern)
{
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p)) set_port(port, &p->penPix, &p->penPixOwned, penPattern);
}

void SetPortBackPixPat(CGrafPtr port, QDPixPatHandle backPattern)
{
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p)) set_port(port, &p->bkPix, &p->bkPixOwned, backPattern);
}

void SetPortFillPixPat(CGrafPtr port, QDPixPatHandle fillPattern)
{
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p)) set_port(port, &p->fillPix, NULL, fillPattern);
}

// QUIRK: PenPixPat and BackPixPat keep the handle they are given, they do not copy it (a change of the pattern shows in
// the next drawing, and the caller keeps the pattern valid), while SetPortPenPixPat and SetPortBackPixPat copy.
// Observed on Mac OS X 10.14.4 (tier 2), probe pp1.c; test qd_pixel_patterns (test_rgb_pen_modes).
void PenPixPat(QDPixPatHandle pp)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !pp || !*pp) return;
	QDPixPatRelease(&p->penPix, &p->penPixOwned);
	p->penPix = pp;
}

void BackPixPat(QDPixPatHandle pp)
{
	struct QDPort *p = QDPortCurrent();
	if (!p || !pp || !*pp) return;
	QDPixPatRelease(&p->bkPix, &p->bkPixOwned);
	p->bkPix = pp;
}

// ---------------------------------------------------------------- GetPixPat

static uint32_t be32(const uint8_t *p) { return (uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t) (p[0] << 8 | p[1]); }

// Reads the 'ppat' resource: the 28 bytes of the PixPat record with offsets from the start of the resource in place of
// the handles, the pixel map record (50 bytes) at patMap whose pmTable is also an offset (0: none), and the pixel data at
// patData. All values are big endian. The layout follows the documentation of the resource; hand-made resources could not
// be read back by the system's own GetPixPat when probed on 10.14.4, so this form is not verified against it.
QDPixPatHandle GetPixPat(short patID)
{
	Handle res = GetResource('ppat', patID);
	if (!res)
	{
		// QUIRK: a pixel pattern that is not there gives NULL and leaves ResError at noErr, not resNotFound. Not documented. Evidence:
		// black-box observation on macOS 10.14.4 (i386) and 26.7.3 (tier 2): after a call that left ResError at resNotFound, GetPixPat of an
		// ID that no open resource file has gives NULL and ResError returns noErr. A program that checks ResError after every pattern
		// it loads, as the classic programs that look for an optional pattern do, takes the error for a failure.
		// Test: test_quirk_get_pix_pat_missing_leaves_no_error in tests/src/qd_pixel_patterns.c
		LMSetResErr(noErr);
		return NULL;
	}
	long size = GetHandleSize(res);
	const uint8_t *b = (const uint8_t *) *res;
	if (size < 28)
		return NULL;
	uint16_t type = be16(b);
	uint32_t mapOff = be32(b + 2), dataOff = be32(b + 6);
	if (type > kPixPatRGB || mapOff > (uint32_t) size - 50 || mapOff < 28 || dataOff > (uint32_t) size)
		return NULL;
	QDPixPatHandle pp = QDPixPatNew();
	if (!pp)
		return NULL;
	const uint8_t *mp = b + mapOff;
	PixMapHandle pm = make_map(0, 1, 1, 1, 1, 0, 0, 2);
	Handle data = _RecordNewMMHandle((size_t) (size - (long) dataOff));
	if (!pm || !data) {
		if (pm) { DisposeHandle((Handle) (*pm)->pmTable); DisposeHandle((Handle) pm); }
		if (data) DisposeHandle(data);
		QDPixPatDispose(pp);
		return NULL;
	}
	memcpy(*data, b + dataOff, (size_t) (size - (long) dataOff));
	PixMap *m = *pm;
	m->rowBytes = (short) be16(mp + 4);
	SetRect(&m->bounds, (short) be16(mp + 8), (short) be16(mp + 6), (short) be16(mp + 12), (short) be16(mp + 10));
	m->pmVersion = (short) be16(mp + 14);
	m->packType = (short) be16(mp + 16);
	m->hRes = (Fixed) be32(mp + 22);
	m->vRes = (Fixed) be32(mp + 26);
	m->pixelType = (short) be16(mp + 30);
	m->pixelSize = (short) be16(mp + 32);
	m->cmpCount = (short) be16(mp + 34);
	m->cmpSize = (short) be16(mp + 36);
	uint32_t ctOff = be32(mp + 42);
	if (ctOff && ctOff + 8 <= (uint32_t) size) {
		int n = (int) be16(b + ctOff + 6) + 1;
		if (n > 0 && n <= 256 && ctOff + 8 + (uint32_t) n * 8 <= (uint32_t) size) {
			CTabHandle t = make_ctab(n < 2 ? 2 : n);
			if (t) {
				DisposeHandle((Handle) m->pmTable);
				m->pmTable = t;
				(*t)->ctFlags = (short) be16(b + ctOff + 4);
				for (int i = 0; i < n; i++) {
					const uint8_t *e = b + ctOff + 8 + (size_t) i * 8;
					(*t)->ctTable[i].value = (short) be16(e);
					(*t)->ctTable[i].rgb = (RGBColor) {be16(e + 2), be16(e + 4), be16(e + 6)};
				}
			}
		}
	}
	free_parts(pp);
	QDPixPatRec *r = *pp;
	r->patType = (short) type;
	r->patMap = pm;
	r->patData = data;
	memcpy(r->pat1Data.pat, b + 20, 8);
	m->baseAddr = *data;
	fill_private(pp);
	return pp;
}

// The program changed the pattern's data: the expanded data that QuickDraw keeps for it is no longer valid (Inside Macintosh:
// Imaging With QuickDraw, "Color QuickDraw", PixPatChanged). The drawing here reads the pattern itself each time.
void PixPatChanged(QDPixPatHandle ppat)
{
	if (ppat && *ppat)
		(*ppat)->patXValid = -1;
}

#endif
