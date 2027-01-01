/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The Icon Utilities (32-bit only, as on macOS): color icons, black-and-white icons, icon suites and their caches,
// plotted into the current QuickDraw port.
//
// An icon is rendered into a 32-bit offscreen world of the size of the destination rectangle (scaling by nearest
// neighbour, like CopyBits) and copied into the port through the region of the icon's mask, so the port's clip and
// pixel format are QuickDraw's business.
#ifndef __LP64__

#include <HIServices/Icons.h>
#include <CoreServices/CoreServices.h>
#include <CarbonCore/Endian.h>
#include <CarbonCore/MacRecordHeap.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { kHIResourceManagerDomain = 'rsrc' };
enum { kMaskedFlag = 1 };

// ----------------------------------------------------------------------------------------------- the UPPs

IconActionUPP NewIconActionUPP(IconActionProcPtr userRoutine) { return userRoutine; }
IconGetterUPP NewIconGetterUPP(IconGetterProcPtr userRoutine) { return userRoutine; }
void DisposeIconActionUPP(IconActionUPP userUPP) { (void) userUPP; }
void DisposeIconGetterUPP(IconGetterUPP userUPP) { (void) userUPP; }
OSErr InvokeIconActionUPP(ResType theType, Handle *theIcon, void *yourDataPtr, IconActionUPP userUPP)
{
	return userUPP(theType, theIcon, yourDataPtr);
}
Handle InvokeIconGetterUPP(ResType theType, void *yourDataPtr, IconGetterUPP userUPP)
{
	return userUPP(theType, yourDataPtr);
}

// ----------------------------------------------------------------------------------------------- 'cicn' data

// Reads a 16 or 32 bit number of resource data that is in the byte order of this machine (native) or big endian
static int hostIsBigEndian(void)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	return 1;
#else
	return 0;
#endif
}
static uint16_t rd16(const uint8_t *p, int native)
{
	return native && !hostIsBigEndian() ? (uint16_t) (p[0] | (p[1] << 8)) : (uint16_t) ((p[0] << 8) | p[1]);
}
static uint32_t rd32(const uint8_t *p, int native)
{
	return native && !hostIsBigEndian()
		? (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24)
		: ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}
static void swap16(uint8_t *p) { uint8_t t = p[0]; p[0] = p[1]; p[1] = t; }

// The size of the pieces of a 'cicn' resource: the pixel map, the two bitmaps and the data handle (82 bytes), the data
// of the mask and of the bitmap, the color table and the pixels.
struct CIconLayout { long header, maskBytes, bwBytes, ctabBytes, pixelBytes; int depth; long ctEntries; };

static int cicnLayout(const uint8_t *d, unsigned long length, int native, struct CIconLayout *out)
{
	if (length < 82)
		return 0;
	unsigned rowBytes = rd16(d + 4, native) & 0x3FFF;
	int height = (int16_t) rd16(d + 10, native) - (int16_t) rd16(d + 6, native);
	int depth = (int16_t) rd16(d + 32, native);
	unsigned maskRow = rd16(d + 50 + 4, native) & 0x3FFF, bwRow = rd16(d + 64 + 4, native) & 0x3FFF;
	int maskH = (int16_t) rd16(d + 50 + 10, native) - (int16_t) rd16(d + 50 + 6, native);
	int bwH = (int16_t) rd16(d + 64 + 10, native) - (int16_t) rd16(d + 64 + 6, native);
	if (height < 0 || maskH < 0 || bwH < 0 || depth < 0)
		return 0;
	out->header = 82;
	out->maskBytes = (long) maskRow * maskH;
	out->bwBytes = (long) bwRow * bwH;
	out->pixelBytes = (long) rowBytes * height;
	out->depth = depth;
	out->ctabBytes = 0;
	out->ctEntries = 0;
	long at = out->header + out->maskBytes + out->bwBytes;
	if (depth <= 8) {
		if ((unsigned long) at + 8 > length)
			return 0;
		out->ctEntries = (int16_t) rd16(d + at + 6, native) + 1;
		if (out->ctEntries < 0)
			return 0;
		out->ctabBytes = 8 + 8 * out->ctEntries;
	}
	return (unsigned long) (at + out->ctabBytes + out->pixelBytes) <= length;
}

// The flipper of the 'cicn' resource, which the Resource Manager runs on the data it reads from a file (big endian) and
// writes to one: the numbers of the pixel map, the bitmaps, the color table and 16-bit pixels change their byte order,
// the data of the bitmaps and 8-bit pixels do not.
static OSStatus cicnFlipper(uint32_t dataDomain, uint32_t dataType, int16_t id, void *data, unsigned long length, Boolean isNative, void *opaque)
{
	(void) dataDomain; (void) dataType; (void) id; (void) opaque;
	uint8_t *d = data;
	struct CIconLayout l;
	if (!cicnLayout(d, length, isNative ? 1 : 0, &l))
		return paramErr;
	static const struct { int offset; int size; } fields[] = {
		{ 4, 2 }, { 6, 2 }, { 8, 2 }, { 10, 2 }, { 12, 2 }, { 14, 2 }, { 16, 2 }, { 18, 4 }, { 22, 4 }, { 26, 4 }, { 30, 2 },
		{ 32, 2 }, { 34, 2 }, { 36, 2 }, { 38, 4 }, { 54, 2 }, { 56, 2 }, { 58, 2 }, { 60, 2 }, { 62, 2 }, { 68, 2 },
		{ 70, 2 }, { 72, 2 }, { 74, 2 }, { 76, 2 },
	};
	// the sizes of the pieces were read in the byte order the data has now; the pieces change after that
	long at = l.header + l.maskBytes + l.bwBytes;
	for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
		if (fields[i].size == 2)
			swap16(d + fields[i].offset);
		else {
			uint8_t *p = d + fields[i].offset;
			uint8_t t = p[0]; p[0] = p[3]; p[3] = t;
			t = p[1]; p[1] = p[2]; p[2] = t;
		}
	}
	if (l.depth <= 8) {
		uint8_t *ct = d + at;
		uint8_t t = ct[0]; ct[0] = ct[3]; ct[3] = t;
		t = ct[1]; ct[1] = ct[2]; ct[2] = t;
		swap16(ct + 4);
		swap16(ct + 6);
		for (long i = 0; i < l.ctEntries; i++)
			for (int k = 0; k < 4; k++)
				swap16(ct + 8 + 8 * i + 2 * k);
	} else if (l.depth == 16) {
		uint8_t *px = d + at + l.ctabBytes;
		for (long i = 0; i + 1 < l.pixelBytes; i += 2)
			swap16(px + i);
	}
	return noErr;
}

__attribute__((constructor)) static void registerCIconFlipper(void)
{
	CoreEndianInstallFlipper(kHIResourceManagerDomain, 'cicn', cicnFlipper, NULL);
}

// ----------------------------------------------------------------------------------------------- an icon to draw

// What of an icon is plotted: the colors of each pixel (before the transform) and the mask, at the size of the source
struct IconSource {
	int width, height;
	const uint8_t *mask;      // one bit per pixel, rows of maskRow bytes; NULL: all pixels are opaque
	int maskRow;
	const uint8_t *bits;      // the black-and-white image, when there is no color
	int bitsRow;
	const uint8_t *pixels;    // the color pixels
	int pixelRow, depth;
	CTabHandle table;
	Boolean oneBit;           // the colors are black and white (the bits)
	uint8_t *ownedMask;       // mask made by the plotting code (to free), mask points into it
	const uint8_t *argb32;    // 32-bit color pixels (4 bytes each, the first is not used), width * height * 4 bytes
	const uint8_t *alpha8;    // 8-bit mask (one byte per pixel) of the 32-bit pixels, or NULL
};

static int maskAt(const struct IconSource *s, int x, int y)
{
	if (s->alpha8)
		return s->alpha8[y * s->width + x] != 0;
	if (!s->mask)
		return 1;
	return (s->mask[y * s->maskRow + (x >> 3)] >> (7 - (x & 7))) & 1;
}

static RGBColor colorAt(const struct IconSource *s, int x, int y)
{
	RGBColor c = { 0, 0, 0 };
	if (s->argb32) {
		const uint8_t *p = s->argb32 + ((size_t) y * s->width + x) * 4;
		c.red = (UInt16) (p[1] * 0x101);
		c.green = (UInt16) (p[2] * 0x101);
		c.blue = (UInt16) (p[3] * 0x101);
		return c;
	}
	if (s->oneBit) {
		int bit = (s->bits[y * s->bitsRow + (x >> 3)] >> (7 - (x & 7))) & 1;
		c.red = c.green = c.blue = bit ? 0 : 0xFFFF;
		return c;
	}
	const uint8_t *row = s->pixels + (long) y * s->pixelRow;
	long index = 0;
	switch (s->depth) {
		case 1: index = (row[x >> 3] >> (7 - (x & 7))) & 1; break;
		case 2: index = (row[x >> 2] >> (6 - 2 * (x & 3))) & 3; break;
		case 4: index = (row[x >> 1] >> (4 - 4 * (x & 1))) & 15; break;
		case 8: index = row[x]; break;
		case 16: {
			unsigned v = (row[2 * x] << 8) | row[2 * x + 1];
			c.red = (UInt16) (((v >> 10) & 31) * 0xFFFF / 31);
			c.green = (UInt16) (((v >> 5) & 31) * 0xFFFF / 31);
			c.blue = (UInt16) ((v & 31) * 0xFFFF / 31);
			return c;
		}
		default:
			c.red = (UInt16) (row[4 * x + 1] * 0x101);
			c.green = (UInt16) (row[4 * x + 2] * 0x101);
			c.blue = (UInt16) (row[4 * x + 3] * 0x101);
			return c;
	}
	if (s->table && *s->table && index <= (*s->table)->ctSize)
		return (*s->table)->ctTable[index].rgb;
	return c;
}

static const struct { UInt16 red, green, blue; const char *name; } kLabels[8] = {
	{ 0x0000, 0x0000, 0x0000, "None" }, { 0xA800, 0xA800, 0xA800, "Gray" }, { 0xB300, 0xD600, 0x4400, "Green" },
	{ 0xBF00, 0x8C00, 0xD800, "Purple" }, { 0x5700, 0xA100, 0xFF00, "Blue" }, { 0xEF00, 0xDA00, 0x4400, "Yellow" },
	{ 0xFB00, 0x6200, 0x5900, "Red" }, { 0xF600, 0xA900, 0x4100, "Orange" },
};

// How the labels tint the colors of a color icon: a factor per channel in 1/4096 (label 0 and 1 leave the colors alone).
// QUIRK: a label does not replace the colors of a color icon; it multiplies each channel by a factor of the label (rounding
// down), and a pure white pixel gets only half of the tint (the average of the tinted color and white, rounded up). Not
// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): all 256 colors of the standard 8-bit palette
// plotted in an icl8 icon with each label transform (mac-probes/rl1207-host6/ic27.c); the factors are the ones that
// reproduce every observed pixel. Test: icon_utilities (test_transform_colors).
static const uint16_t kLabelTint[8][3] = {
	{ 4096, 4096, 4096 }, { 4096, 4096, 4096 }, { 3556, 4096, 1795 }, { 3738, 2986, 4096 },
	{ 2106, 2990, 4096 }, { 4096, 3797, 1529 }, { 4096, 2285, 2176 }, { 4096, 3065, 1648 },
};

// QUIRK: selected keeps the brightest channel(s) of a pixel at half and brings every other channel to a quarter. Not
// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): all 256 colors of the standard palette of
// an icl8 icon plotted with ttSelected (mac-probes/rl1207-host6/ic24.c); the same rule gives the observed gray of white
// pixels of black-and-white icons and of the open transform's fill. Test: icon_utilities (test_transform_colors).
static void selectColor(uint8_t c[3])
{
	uint8_t m = c[0] > c[1] ? c[0] : c[1];
	if (c[2] > m)
		m = c[2];
	for (int i = 0; i < 3; i++)
		c[i] = c[i] == m ? (uint8_t) (c[i] >> 1) : (uint8_t) (c[i] >> 2);
}

// The dots of the open and offline transforms: one pixel in four, shifted by two pixels on every other row, counted from
// the origin of the port (the stipple stays where it is when the rectangle moves; observed on rectangles larger than the
// icon, macOS moves it with the rectangle at the icon's own size).
static int stippleDot(int dx, int dy)
{
	return ((dx + 2 * (dy & 1)) & 3) == 0;
}

// The colors of the pixel after the transform (and the label of its suite) was applied. (dx, dy) is the position in the
// port, frame says that the pixel is on the edge of the mask's shape.
//
// QUIRK: the transforms act on the pixels of the mask's shape like this. Disabled turns the black of a black-and-white
// icon into 50% gray and blends the colors of a color icon half way to white (computed on 16-bit values). The labels (a
// transform or the suite's label) turn the black of a black-and-white icon into the label's color and tint a color icon
// (see kLabelTint). Selected: see selectColor; on color icons it acts before disabled, on black-and-white icons after.
// Offline keeps the image and puts black dots (see stippleDot) over it. Open ignores the image: the pixels on the edge of
// the shape (those with a neighbour above, below, left or right outside it) and the dots are black (the label's color
// with a label), the others light blue ccccff. (Mojave does not draw the left and right edge on rectangles of 32 pixels and
// smaller whose sides lie on byte boundaries and adds extra black columns there and when it shrinks; this is not
// reproduced.) Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), pixel dumps of icons with
// full, partial and irregular masks plotted at 32 to 100 pixels (mac-probes/rl1207-host6/ic20.c to ic24.c).
// Test: icon_utilities (test_black_and_white, test_transform_colors, test_open_offline).
static void transformed(const struct IconSource *s, int x, int y, int dx, int dy, int frame, IconTransformType transform, int suiteLabel, uint8_t out[3])
{
	RGBColor c = colorAt(s, x, y);
	int base = transform & 3, label = (transform >> 8) & 7, selected = (transform & kTransformSelected) != 0;
	if (!label && base == 0)
		label = suiteLabel;
	int bw = s->oneBit;
	uint8_t v[3] = { (uint8_t) (c.red >> 8), (uint8_t) (c.green >> 8), (uint8_t) (c.blue >> 8) };
	if (base == kTransformOpen) {
		if (frame || stippleDot(dx, dy)) {
			v[0] = v[1] = v[2] = 0;
			if (label) {
				v[0] = kLabels[label].red >> 8; v[1] = kLabels[label].green >> 8; v[2] = kLabels[label].blue >> 8;
			}
		} else {
			v[0] = 0xCC; v[1] = 0xCC; v[2] = 0xFF;
		}
		if (selected)
			selectColor(v);
	} else if (bw) {
		int black = (v[0] == 0);
		if (base == kTransformDisabled && black) {
			v[0] = v[1] = v[2] = 0x80;
		} else if (label && black && base == 0) {
			v[0] = kLabels[label].red >> 8; v[1] = kLabels[label].green >> 8; v[2] = kLabels[label].blue >> 8;
		}
		if (selected)
			selectColor(v);
		if (base == kTransformOffline && stippleDot(dx, dy))
			v[0] = v[1] = v[2] = 0;
	} else if (s->argb32) {
		// QUIRK: on 32-bit icons the colors are not tinted like those of palette icons but scaled with the label's factor
		// (label 1 included) and 255/256, selected halves every channel, and disabled blends with white on 8-bit values.
		// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), il32 data plotted with labels 1
		// and 2, selected and disabled (mac-probes/rl1207-host6/ic33.c). Test: icon_utilities (test_32_bit_icons).
		if (label > 0)
			for (int i = 0; i < 3; i++)
				v[i] = (uint8_t) (((unsigned) v[i] * kLabelTint[label][i] * 255u) >> 20);
		if (selected)
			for (int i = 0; i < 3; i++)
				v[i] >>= 1;
		if (base == kTransformDisabled)
			for (int i = 0; i < 3; i++)
				v[i] = (uint8_t) ((v[i] + 255) >> 1);
		// the dots are limited to the shape of the 1-bit mask, not to the 8-bit one (observed, see above)
		if (base == kTransformOffline && stippleDot(dx, dy) && (!s->mask || ((s->mask[y * s->maskRow + (x >> 3)] >> (7 - (x & 7))) & 1)))
			v[0] = v[1] = v[2] = 0;
	} else {
		if (label > 1) {
			int white = v[0] == 255 && v[1] == 255 && v[2] == 255;
			for (int i = 0; i < 3; i++) {
				unsigned t = (unsigned) v[i] * kLabelTint[label][i] / 4096;
				if (t > 255) t = 255;
				v[i] = (uint8_t) (white ? (t + 255 + 1) / 2 : t);
			}
		}
		if (selected)
			selectColor(v);
		if (base == kTransformDisabled)
			for (int i = 0; i < 3; i++)
				v[i] = (uint8_t) ((((unsigned) v[i] * 257 + 65535) >> 1) >> 8);
		if (base == kTransformOffline && stippleDot(dx, dy))
			v[0] = v[1] = v[2] = 0;
	}
	out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
}

struct Rendering {
	int width, height;
	uint8_t *argb;     // width * height * 4, bytes alpha, red, green, blue
	uint8_t *maskBits; // one bit per pixel, rows of maskRow bytes
	int maskRow;
	uint8_t *alpha;    // width * height, the 8-bit mask of the pixels (NULL: opaque)
};

static void freeRendering(struct Rendering *r)
{
	free(r->argb);
	free(r->maskBits);
	free(r->alpha);
	r->argb = r->maskBits = r->alpha = NULL;
}

static int render(const struct IconSource *source, const Rect *dest, IconTransformType transform, int suiteLabel, int withPixels, struct Rendering *out)
{
	// QUIRK: the open transform takes the shape from the 1-bit mask even when the icon has an 8-bit one. Not documented.
	// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): an il32 icon with a full l8mk and a partial ICN# mask
	// plotted with ttOpen (mac-probes/rl1207-host6/ic33.c). Test: icon_utilities (test_32_bit_icons).
	struct IconSource openShape = *source;
	if ((transform & 3) == kTransformOpen && source->mask)
		openShape.alpha8 = NULL;
	const struct IconSource *s = (transform & 3) == kTransformOpen ? &openShape : source;
	int w = dest->right - dest->left, h = dest->bottom - dest->top;
	memset(out, 0, sizeof(*out));
	if (w <= 0 || h <= 0 || s->width <= 0 || s->height <= 0)
		return 0;
	out->width = w;
	out->height = h;
	out->maskRow = ((w + 15) / 16) * 2;
	out->maskBits = calloc((size_t) h, (size_t) out->maskRow);
	if (withPixels)
		out->argb = calloc((size_t) h * w, 4);
	if (withPixels && s->alpha8)
		out->alpha = calloc((size_t) h, (size_t) w);
	if (!out->maskBits || (withPixels && !out->argb) || (withPixels && s->alpha8 && !out->alpha)) {
		freeRendering(out);
		return -1;
	}
	for (int y = 0; y < h; y++) {
		int sy = (int) ((long long) y * s->height / h);
		for (int x = 0; x < w; x++) {
			int sx = (int) ((long long) x * s->width / w);
			if (maskAt(s, sx, sy))
				out->maskBits[y * out->maskRow + (x >> 3)] |= (uint8_t) (0x80 >> (x & 7));
		}
	}
	if (!withPixels)
		return 1;
	for (int y = 0; y < h; y++) {
		int sy = (int) ((long long) y * s->height / h);
		for (int x = 0; x < w; x++) {
			if (!(out->maskBits[y * out->maskRow + (x >> 3)] & (0x80 >> (x & 7))))
				continue;
			int sx = (int) ((long long) x * s->width / w);
			int frame = 0;
			static const int nb[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
			for (int k = 0; k < 4; k++) {
				int nx = x + nb[k][0], ny = y + nb[k][1];
				if (nx < 0 || ny < 0 || nx >= w || ny >= h || !(out->maskBits[ny * out->maskRow + (nx >> 3)] & (0x80 >> (nx & 7))))
					frame = 1;
			}
			uint8_t *p = out->argb + ((size_t) y * w + x) * 4;
			p[0] = 0xFF;
			transformed(s, sx, sy, dest->left + x, dest->top + y, frame, transform, suiteLabel, p + 1);
			if (out->alpha)
				out->alpha[(size_t) y * w + x] = s->alpha8[sy * s->width + sx];
		}
	}
	return 1;
}

// The region of the mask of a rendering, at the destination
static RgnHandle maskRegion(const struct Rendering *r, const Rect *dest)
{
	RgnHandle rgn = NewRgn();
	if (!rgn)
		return NULL;
	BitMap bm;
	bm.baseAddr = (Ptr) r->maskBits;
	bm.rowBytes = (short) r->maskRow;
	SetRect(&bm.bounds, 0, 0, r->width, r->height);
	if (BitMapToRegion(rgn, &bm) != noErr) {
		DisposeRgn(rgn);
		return NULL;
	}
	OffsetRgn(rgn, dest->left, dest->top);
	return rgn;
}

static OSErr plotRendering(struct Rendering *r, const Rect *dest)
{
	RgnHandle mask = maskRegion(r, dest);
	if (!mask)
		return memFullErr;
	GWorldPtr world = NULL;
	Rect bounds;
	SetRect(&bounds, 0, 0, r->width, r->height);
	if (NewGWorldFromPtr(&world, k32ARGBPixelFormat, &bounds, NULL, NULL, 0, (Ptr) r->argb, r->width * 4) != noErr || !world) {
		DisposeRgn(mask);
		return memFullErr;
	}
	GrafPtr port;
	GetPort(&port);
	if (r->alpha) {
		// QUIRK: the 8-bit mask blends the icon with what is in the port: (icon * alpha + port * (256 - alpha)) >> 8 per channel,
		// and an alpha of 255 replaces the port. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): uniform il32
		// pixels with alpha 1, 64, 128, 200, 254 and 255 over a colored world (mac-probes/rl1207-host6/ic30.c, ic33.c).
		// Test: icon_utilities (test_32_bit_icons).
		uint8_t *under = calloc((size_t) r->width * r->height, 4);
		GWorldPtr underWorld = NULL;
		if (under && NewGWorldFromPtr(&underWorld, k32ARGBPixelFormat, &bounds, NULL, NULL, 0, (Ptr) under, r->width * 4) == noErr && underWorld) {
			CopyBits(GetPortBitMapForCopyBits((CGrafPtr) port), GetPortBitMapForCopyBits(underWorld), dest, &bounds, srcCopy, NULL);
			for (size_t i = 0; i < (size_t) r->width * r->height; i++) {
				unsigned a = r->alpha[i];
				if (a != 255)
					for (int k = 1; k < 4; k++)
						r->argb[4 * i + k] = (uint8_t) ((r->argb[4 * i + k] * a + under[4 * i + k] * (256 - a)) >> 8);
			}
			DisposeGWorld(underWorld);
		}
		free(under);
	}
	CopyBits(GetPortBitMapForCopyBits(world), GetPortBitMapForCopyBits((CGrafPtr) port), &bounds, dest, srcCopy, mask);
	DisposeGWorld(world);
	DisposeRgn(mask);
	return noErr;
}

static OSErr plotSource(const struct IconSource *s, const Rect *dest, IconTransformType transform, int suiteLabel)
{
	struct Rendering r;
	int rc = render(s, dest, transform, suiteLabel, 1, &r);
	if (rc < 0)
		return memFullErr;
	if (rc == 0)
		return noErr;
	OSErr err = plotRendering(&r, dest);
	freeRendering(&r);
	return err;
}

// ----------------------------------------------------------------------------------------------- color icons

// The color icon is one block: the pixel map, the mask bitmap, the bitmap and the handle of the pixel data (82 bytes), then
// the mask data and the bitmap data. The color table of the pixel map and the pixels have handles of their own, and the
// pixel map, mask and bitmap have no base address until the icon is plotted. The table gets a new seed from the system.
// Observed on macOS 10.14.4 i386 (a color icon resource read with GetCIcon: the size of the block, the zero addresses,
// the two handles; tier 2). Test: icon_utilities (test_color_icon).
CIconHandle GetCIcon(SInt16 iconID)
{
	Handle res = GetResource('cicn', iconID);
	if (!res || GetHandleSize(res) < 82)
		return NULL;
	const uint8_t *d = (const uint8_t *) *res;
	unsigned long length = (unsigned long) GetHandleSize(res);
	struct CIconLayout l;
	// The Resource Manager hands the data out in the byte order of this machine (see the flipper above)
	if (!cicnLayout(d, length, 1, &l))
		return NULL;
	// a handle the program holds and passes back is made in the heap of the records (MacRecordHeap.h)
	Handle icon = _RecordNewMMHandle(l.header + l.maskBytes + l.bwBytes);
	if (!icon)
		return NULL;
	Handle pixels = NewHandle(l.pixelBytes);
	CTabHandle table = NULL;
	if (l.depth <= 8)
		table = (CTabHandle) NewHandle(l.ctabBytes);
	if (!pixels || (l.depth <= 8 && !table)) {
		if (pixels) DisposeHandle(pixels);
		if (table) DisposeHandle((Handle) table);
		_RecordDisposeMMHandle(icon);
		return NULL;
	}
	CIconPtr ci = *(CIconHandle) icon;
	memcpy(ci, d, 82);
	long at = l.header + l.maskBytes + l.bwBytes;
	memcpy((uint8_t *) ci + 82, d + 82, l.maskBytes + l.bwBytes);
	if (table) {
		memcpy(*table, d + at, l.ctabBytes);
		(*table)->ctSeed = GetCTSeed();
	}
	memcpy(*pixels, d + at + l.ctabBytes, l.pixelBytes);
	ci->iconPMap.baseAddr = NULL;
	ci->iconPMap.pmTable = table;
	ci->iconMask.baseAddr = NULL;
	ci->iconBMap.baseAddr = NULL;
	ci->iconData = pixels;
	return (CIconHandle) icon;
}

static void sourceOfCIcon(CIconPtr ci, struct IconSource *s)
{
	memset(s, 0, sizeof(*s));
	s->width = ci->iconPMap.bounds.right - ci->iconPMap.bounds.left;
	s->height = ci->iconPMap.bounds.bottom - ci->iconPMap.bounds.top;
	s->depth = ci->iconPMap.pixelSize;
	s->pixelRow = ci->iconPMap.rowBytes & 0x3FFF;
	s->pixels = ci->iconData && *ci->iconData ? (const uint8_t *) *ci->iconData : NULL;
	s->table = ci->iconPMap.pmTable;
	int maskRow = ci->iconMask.rowBytes & 0x3FFF;
	// the mask is used when it covers the image
	if (maskRow * 8 >= s->width && (ci->iconMask.bounds.right - ci->iconMask.bounds.left) >= s->width
		&& (ci->iconMask.bounds.bottom - ci->iconMask.bounds.top) >= s->height) {
		s->mask = (const uint8_t *) ci->iconMaskData;
		s->maskRow = maskRow;
	}
}

static OSErr plotCIcon(const Rect *rect, CIconHandle icon, IconTransformType transform)
{
	// QUIRK: a NULL icon handle is no error and draws nothing. Not documented. Evidence: black-box observation on macOS
	// 10.14.4 i386 (tier 2). Test: icon_utilities (test_color_icon).
	if (!icon)
		return noErr;
	if (!rect || !*icon)
		return paramErr;
	CIconPtr ci = *icon;
	struct IconSource s;
	sourceOfCIcon(ci, &s);
	if (!s.pixels || s.width <= 0 || s.height <= 0)
		return noErr;
	// QUIRK: plotting a color icon leaves the addresses of its pixel map, mask and bitmap set in the record: the pixel map at the
	// pixel data, the mask and the bitmap at the mask data (the three are zero after GetCIcon). A program may use the mask or the
	// bitmap of the icon afterwards (BitMapToRegion on iconMask, CopyBits from it), relying on that. Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/g8/cicn-plot.py (result in cicn-plot.148.txt): after
	// PlotCIcon of a 32-bit icon the three addresses are non-zero, the mask's at the mask data.
	// Test: tests/src/icon_cicn_plot_baseaddr.c
	ci->iconPMap.baseAddr = (Ptr) s.pixels;
	ci->iconMask.baseAddr = (Ptr) ci->iconMaskData;
	ci->iconBMap.baseAddr = (Ptr) ci->iconMaskData;
	return plotSource(&s, rect, transform, 0);
}

void PlotCIcon(const Rect *theRect, CIconHandle theIcon)
{
	plotCIcon(theRect, theIcon, kTransformNone);
}

OSErr PlotCIconHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, CIconHandle theCIcon)
{
	(void) align; // the icon fills the rectangle whatever the alignment (QUIRK of PlotIconSuite)
	return plotCIcon(theRect, theCIcon, transform);
}

void DisposeCIcon(CIconHandle theIcon)
{
	if (!theIcon || !*theIcon)
		return;
	CIconPtr ci = *theIcon;
	if (ci->iconData)
		DisposeHandle(ci->iconData);
	if (ci->iconPMap.pmTable)
		DisposeHandle((Handle) ci->iconPMap.pmTable);
	_RecordDisposeMMHandle((Handle) theIcon);
}

// ----------------------------------------------------------------------------------------------- black-and-white icons

Handle GetIcon(SInt16 iconID)
{
	return GetResource('ICON', iconID);
}

// An icon of 'ICON' (one image of 32 by 32 bits), 'ICN#' (an image and its mask) or 'ics#' data
// QUIRK: an ICON resource (32 by 32 bits, no mask) is plotted with a mask made from its bits: the black pixels and the
// white pixels that cannot be reached from outside the image through white pixels (4-connected) are drawn; the white of
// the outside stays transparent. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): a solid
// black square on white and a striped image plotted over a colored world with PlotIconHandle
// (mac-probes/rl1207-host6/ic28.c; 180 enclosed white pixels for the stripes). Test: icon_utilities (test_icon_resource).
static uint8_t *iconBitsMask(const uint8_t *bits)
{
	uint8_t *mask = calloc(32, 4);
	uint8_t outside[32][32];
	int stack[32 * 32 + 8], top = 0;
	if (!mask)
		return NULL;
	memset(outside, 0, sizeof(outside));
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++) {
			int edge = x == 0 || y == 0 || x == 31 || y == 31;
			if (edge && !((bits[y * 4 + (x >> 3)] >> (7 - (x & 7))) & 1) && !outside[y][x]) {
				outside[y][x] = 1;
				stack[top++] = y * 32 + x;
			}
		}
	while (top > 0) {
		int p = stack[--top], px = p % 32, py = p / 32;
		static const int nb[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
		for (int k = 0; k < 4; k++) {
			int nx = px + nb[k][0], ny = py + nb[k][1];
			if (nx < 0 || ny < 0 || nx > 31 || ny > 31 || outside[ny][nx] || ((bits[ny * 4 + (nx >> 3)] >> (7 - (nx & 7))) & 1))
				continue;
			outside[ny][nx] = 1;
			stack[top++] = ny * 32 + nx;
		}
	}
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++)
			if (!outside[y][x])
				mask[y * 4 + (x >> 3)] |= (uint8_t) (0x80 >> (x & 7));
	return mask;
}

static int sourceOfBits(Handle h, struct IconSource *s)
{
	memset(s, 0, sizeof(*s));
	if (!h || !*h)
		return 0;
	long size = GetHandleSize(h);
	const uint8_t *d = (const uint8_t *) *h;
	s->oneBit = 1;
	s->bits = d;
	if (size == 128) {
		s->width = s->height = 32;
		s->bitsRow = 4;
		s->ownedMask = iconBitsMask(d);
		if (!s->ownedMask)
			return 0;
		s->mask = s->ownedMask;
		s->maskRow = 4;
	} else if (size == 256) {
		s->width = s->height = 32;
		s->bitsRow = s->maskRow = 4;
		s->mask = d + 128;
	} else if (size == 64) {
		s->width = s->height = 16;
		s->bitsRow = s->maskRow = 2;
		s->mask = d + 32;
	} else
		return 0;
	return 1;
}

OSErr PlotIconHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, Handle theIcon)
{
	(void) align;
	struct IconSource s;
	if (!theRect || !sourceOfBits(theIcon, &s))
		return paramErr;
	OSErr err = plotSource(&s, theRect, transform, 0);
	free(s.ownedMask);
	return err;
}

// QUIRK: PlotIcon first paints the whole rectangle (the white of the bits is drawn, not transparent) and then plots the
// bits into the rectangle widened by one pixel to the right and to the bottom, so the black of the image is one pixel
// wider and taller than with PlotIconHandle. Not documented. Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2): a 16 by 16 pixel black square in an ICON plotted into rectangles of 8 to 64 pixels
// (mac-probes/rl1207-host6/ic28.c: the black covers one more row and column than with PlotIconHandle). Test:
// icon_utilities (test_icon_resource).
void PlotIcon(const Rect *theRect, Handle theIcon)
{
	if (!theRect)
		return;
	EraseRect(theRect);
	Rect wide = *theRect;
	wide.right++;
	wide.bottom++;
	PlotIconHandle(&wide, kAlignNone, kTransformNone, theIcon);
}

// QUIRK: the call returns no error and draws nothing, whatever the data and the rectangle (16 by 16 pixels, or 32 by 32
// stretched) and with or without a transform. Not documented. Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2), a SICN handle of 32 bytes set to all ones plotted into a white 32-bit world. Test: icon_utilities (test_black_and_white).
OSErr PlotSICNHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, Handle theSICN)
{
	(void) theRect; (void) align; (void) transform; (void) theSICN;
	return noErr;
}

// ----------------------------------------------------------------------------------------------- suites

struct SuiteItem { ResType type; Handle data; };
struct Suite {
	IconGetterUPP getter;
	void *getterData;
	SInt16 label;
	SInt16 count;
	struct SuiteItem items[1];
};

#define SUITE_HEADER ((long) offsetof(struct Suite, items))

static struct Suite *suiteOf(IconSuiteRef ref)
{
	return ref ? (struct Suite *) *ref : NULL;
}

OSErr NewIconSuite(IconSuiteRef *theIconSuite)
{
	if (!theIconSuite)
		return paramErr;
	// a handle the program holds and passes back is made in the heap of the records (MacRecordHeap.h)
	Handle h = _RecordNewMMHandle(SUITE_HEADER);
	*theIconSuite = h;
	return h ? noErr : memFullErr;
}

OSErr AddIconToSuite(Handle theIconData, IconSuiteRef theSuite, ResType theType)
{
	struct Suite *s = suiteOf(theSuite);
	if (!s)
		return paramErr;
	for (int i = 0; i < s->count; i++)
		if (s->items[i].type == theType) {
			s->items[i].data = theIconData;
			return noErr;
		}
	if (_RecordSetMMHandleSize(theSuite, SUITE_HEADER + (size_t) (s->count + 1) * sizeof(struct SuiteItem)) != 0)
		return memFullErr;
	s = suiteOf(theSuite);
	s->items[s->count].type = theType;
	s->items[s->count].data = theIconData;
	s->count++;
	return noErr;
}

// An icon of the suite; one the suite lacks comes from the suite's getter (an icon cache), and stays in the suite
static Handle suiteIcon(IconSuiteRef ref, ResType type)
{
	struct Suite *s = suiteOf(ref);
	if (!s)
		return NULL;
	for (int i = 0; i < s->count; i++)
		if (s->items[i].type == type)
			return s->items[i].data;
	if (s->getter) {
		IconGetterUPP getter = s->getter;
		void *data = s->getterData;
		Handle h = getter(type, data);
		if (h)
			AddIconToSuite(h, ref, type);
		return h;
	}
	return NULL;
}

OSErr GetIconFromSuite(Handle *theIconData, IconSuiteRef theSuite, ResType theType)
{
	struct Suite *s = suiteOf(theSuite);
	if (!theIconData || !s)
		return paramErr;
	*theIconData = NULL;
	for (int i = 0; i < s->count; i++)
		if (s->items[i].type == theType) {
			*theIconData = s->items[i].data;
			break;
		}
	return noErr;
}

// The icon data types in the order that ForEachIconDo visits them, with their selector bits
static const struct { ResType type; IconSelectorValue selector; } kSelectorTypes[] = {
	{ 'ICN#', kSelectorLarge1Bit }, { 'icl4', kSelectorLarge4Bit }, { 'icl8', kSelectorLarge8Bit },
	{ 'ics#', kSelectorSmall1Bit }, { 'ics4', kSelectorSmall4Bit }, { 'ics8', kSelectorSmall8Bit },
	{ 'icm#', kSelectorMini1Bit }, { 'icm4', kSelectorMini4Bit }, { 'icm8', kSelectorMini8Bit },
	{ 'il32', kSelectorLarge32Bit }, { 'l8mk', kSelectorLarge8BitMask },
	{ 'is32', kSelectorSmall32Bit }, { 's8mk', kSelectorSmall8BitMask },
	{ 'ich#', kSelectorHuge1Bit }, { 'ich4', kSelectorHuge4Bit }, { 'ich8', kSelectorHuge8Bit },
	{ 'ih32', kSelectorHuge32Bit }, { 'h8mk', kSelectorHuge8BitMask },
};

static IconSelectorValue selectorOfType(ResType type)
{
	for (size_t i = 0; i < sizeof(kSelectorTypes) / sizeof(kSelectorTypes[0]); i++)
		if (kSelectorTypes[i].type == type)
			return kSelectorTypes[i].selector;
	return 0;
}

// QUIRK: the action is called for every icon data type that the selector names, in the order of kSelectorTypes, also
// for those that the suite lacks (with a NULL handle); a handle that the action sets goes into the suite. Not
// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2): a suite of two icons visited with all
// available data was handed 18 types, two of them with handles. Test: icon_utilities (test_suites_and_caches).
OSErr ForEachIconDo(IconSuiteRef theSuite, IconSelectorValue selector, IconActionUPP action, void *yourDataPtr)
{
	if (!suiteOf(theSuite) || !action)
		return paramErr;
	for (size_t i = 0; i < sizeof(kSelectorTypes) / sizeof(kSelectorTypes[0]); i++) {
		if (!(kSelectorTypes[i].selector & selector))
			continue;
		Handle h = NULL, before;
		GetIconFromSuite(&h, theSuite, kSelectorTypes[i].type);
		before = h;
		OSErr err = action(kSelectorTypes[i].type, &h, yourDataPtr);
		if (h && h != before)
			AddIconToSuite(h, theSuite, kSelectorTypes[i].type);
		if (err != noErr)
			return err;
	}
	return noErr;
}

OSErr GetIconSuite(IconSuiteRef *theIconSuite, SInt16 theResID, IconSelectorValue selector)
{
	OSErr err = NewIconSuite(theIconSuite);
	if (err != noErr)
		return err;
	for (size_t i = 0; i < sizeof(kSelectorTypes) / sizeof(kSelectorTypes[0]); i++) {
		if (!(kSelectorTypes[i].selector & selector))
			continue;
		Handle res = GetResource(kSelectorTypes[i].type, theResID);
		if (!res)
			continue;
		// the suite owns its data: a copy, so that the resource stays valid for the resource file
		Handle copy = NewHandle(GetHandleSize(res));
		if (!copy)
			continue;
		memcpy(*copy, *res, (size_t) GetHandleSize(res));
		AddIconToSuite(copy, *theIconSuite, kSelectorTypes[i].type);
	}
	return noErr;
}

OSErr DisposeIconSuite(IconSuiteRef theIconSuite, Boolean disposeData)
{
	struct Suite *s = suiteOf(theIconSuite);
	if (!s)
		return paramErr;
	if (disposeData)
		for (int i = 0; i < s->count; i++)
			if (s->items[i].data)
				DisposeHandle(s->items[i].data);
	_RecordDisposeMMHandle(theIconSuite);
	return noErr;
}

OSErr SetSuiteLabel(IconSuiteRef theSuite, SInt16 theLabel)
{
	struct Suite *s = suiteOf(theSuite);
	if (!s || theLabel < 0 || theLabel > 7)
		return paramErr;
	s->label = theLabel;
	return noErr;
}

SInt16 GetSuiteLabel(IconSuiteRef theSuite)
{
	struct Suite *s = suiteOf(theSuite);
	return s ? s->label : 0;
}

OSErr GetLabel(SInt16 labelNumber, RGBColor *labelColor, Str255 labelString)
{
	if (labelNumber < 0 || labelNumber > 7)
		return paramErr;
	if (labelColor) {
		labelColor->red = kLabels[labelNumber].red;
		labelColor->green = kLabels[labelNumber].green;
		labelColor->blue = kLabels[labelNumber].blue;
	}
	if (labelString) {
		size_t n = strlen(kLabels[labelNumber].name);
		labelString[0] = (unsigned char) n;
		memcpy(labelString + 1, kLabels[labelNumber].name, n);
	}
	return noErr;
}

// The sizes of the icons of a suite: the edge of the image, the bytes per row of the bitmaps, the types of the data (the
// order is that in which a suite's getter is asked for the masks when the rectangle is 32 pixels wide, observed on macOS)
static const struct SizeClass { int edge, row; ResType mask, color4, color8, color32, alpha8; } kClasses[4] = {
	{ 32, 4, 'ICN#', 'icl4', 'icl8', 'il32', 'l8mk' }, { 48, 6, 'ich#', 'ich4', 'ich8', 'ih32', 'h8mk' }, { 16, 2, 'ics#', 'ics4', 'ics8', 'is32', 's8mk' }, { 12, 2, 'icm#', 'icm4', 'icm8', 0, 0 },
};

// What the icons of a suite give for a rectangle: the data of the size nearest to the rectangle (the larger one on a tie)
// that has a mask. Within a size the deepest color data is used, the bitmap when there is none.
static int sourceOfSuite(IconSuiteRef suite, const Rect *rect, struct IconSource *s)
{
	int want = rect ? ((rect->right - rect->left) < (rect->bottom - rect->top) ? rect->right - rect->left : rect->bottom - rect->top) : 32;
	int order[4] = { 0, 1, 2, 3 };
	for (int i = 0; i < 4; i++)
		for (int j = i + 1; j < 4; j++) {
			int di = abs(kClasses[order[i]].edge - want), dj = abs(kClasses[order[j]].edge - want);
			if (dj < di || (dj == di && kClasses[order[j]].edge > kClasses[order[i]].edge)) {
				int t = order[i]; order[i] = order[j]; order[j] = t;
			}
		}
	for (int i = 0; i < 4; i++) {
		const struct SizeClass *c = &kClasses[order[i]];
		long plane = (long) c->row * c->edge;
		Handle bits = suiteIcon(suite, c->mask);
		if (!bits || !*bits || GetHandleSize(bits) < 2 * plane)
			continue;
		memset(s, 0, sizeof(*s));
		s->width = s->height = c->edge;
		s->mask = (const uint8_t *) *bits + plane;
		s->maskRow = c->row;
		s->bits = (const uint8_t *) *bits;
		s->bitsRow = c->row;
		s->oneBit = 1;
		Handle c8 = suiteIcon(suite, c->color8), c4 = suiteIcon(suite, c->color4);
		// QUIRK: 32-bit data of a suite (il32, is32, ih32) is plain ARGB, four bytes per pixel with the first one unused (not
		// run-length packed); an 8-bit mask (l8mk, s8mk, h8mk) replaces the 1-bit mask of the shape, but the 1-bit data must
		// be in the suite (noMaskFoundErr without it). Not documented. Evidence: black-box observation on macOS 10.14.4 i386
		// (tier 2): byte ramps as il32 data and with and without l8mk (mac-probes/rl1207-host6/ic29.c to ic33.c). Test:
		// icon_utilities (test_32_bit_icons).
		Handle c32 = c->color32 ? suiteIcon(suite, c->color32) : NULL, a8 = c->alpha8 ? suiteIcon(suite, c->alpha8) : NULL;
		if (c32 && *c32 && GetHandleSize(c32) >= (long) c->edge * c->edge * 4) {
			s->oneBit = 0;
			s->argb32 = (const uint8_t *) *c32;
			if (a8 && *a8 && GetHandleSize(a8) >= (long) c->edge * c->edge)
				s->alpha8 = (const uint8_t *) *a8;
		} else if (c8 && *c8 && GetHandleSize(c8) >= (long) c->edge * c->edge) {
			s->oneBit = 0;
			s->depth = 8;
			s->pixelRow = c->edge;
			s->pixels = (const uint8_t *) *c8;
			s->table = GetCTable(8);
		} else if (c4 && *c4 && GetHandleSize(c4) >= (long) c->edge * c->edge / 2) {
			s->oneBit = 0;
			s->depth = 4;
			s->pixelRow = c->edge / 2;
			s->pixels = (const uint8_t *) *c4;
			s->table = GetCTable(4);
		}
		return 1;
	}
	return 0;
}

static void releaseSource(struct IconSource *s)
{
	if (s->table)
		DisposeCTable(s->table);
	s->table = NULL;
}

static int floorDiv(int a, int b)
{
	int q = a / b;
	return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}

// QUIRK: only the vertical bits of the alignment (none, center, top, bottom) have an effect, and the icon is not stretched
// to them but moved up or down: top puts the first row of the mask's shape at the top of the rectangle, bottom puts its
// last row at the bottom, center in between. The margins of the mask in the stretched icon are rounded half up for the
// top and half down for the bottom, and center moves by the rounded-down mean of both moves. Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2): masks of 1 to 30 rows plotted into rectangles of 8 to 96 pixels
// with the four vertical alignments (mac-probes/rl1207-host6/ic25.c and ic26.c; the rule fits the cases where the stretch
// itself matches, which is the whole data for rectangles of 16, 32 and 40 pixels). Test: icon_utilities
// (test_black_and_white).
static void alignedRect(const struct IconSource *s, const Rect *rect, IconAlignmentType align, Rect *out)
{
	*out = *rect;
	int vertical = align & 3, height = rect->bottom - rect->top;
	if (!vertical || !s->mask || height <= 0)
		return;
	int first = -1, last = -1;
	for (int y = 0; y < s->height; y++)
		for (int x = 0; x < s->width; x++)
			if ((s->mask[y * s->maskRow + (x >> 3)] >> (7 - (x & 7))) & 1) {
				if (first < 0) first = y;
				last = y;
				break;
			}
	if (first < 0)
		return;
	int sh = s->height;
	int top = -floorDiv(2 * first * height + sh, 2 * sh);
	int n = 2 * (sh - 1 - last) * height - sh;
	int bottom = n <= 0 ? 0 : (n + 2 * sh - 1) / (2 * sh);
	int dy = vertical == 1 ? floorDiv(top + bottom, 2) : vertical == 2 ? top : bottom;
	out->top += dy;
	out->bottom += dy;
}

OSErr PlotIconSuite(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconSuiteRef theIconSuite)
{
	struct Suite *su = suiteOf(theIconSuite);
	if (!theRect || !su)
		return paramErr;
	struct IconSource s;
	if (!sourceOfSuite(theIconSuite, theRect, &s))
		return noMaskFoundErr;
	su = suiteOf(theIconSuite);
	Rect where;
	alignedRect(&s, theRect, align, &where);
	OSErr err = plotSource(&s, &where, transform, su->label);
	releaseSource(&s);
	return err;
}

OSErr PlotIconID(const Rect *theRect, IconAlignmentType align, IconTransformType transform, SInt16 theResID)
{
	IconSuiteRef suite;
	OSErr err = GetIconSuite(&suite, theResID, kSelectorAllAvailableData);
	if (err != noErr)
		return err;
	err = PlotIconSuite(theRect, align, transform, suite);
	DisposeIconSuite(suite, true);
	return err;
}

// ----------------------------------------------------------------------------------------------- caches and methods

OSErr MakeIconCache(IconCacheRef *theHandle, IconGetterUPP makeIcon, void *yourDataPtr)
{
	OSErr err = NewIconSuite(theHandle);
	if (err != noErr)
		return err;
	struct Suite *s = suiteOf(*theHandle);
	s->getter = makeIcon;
	s->getterData = yourDataPtr;
	return noErr;
}

OSErr LoadIconCache(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconCacheRef theIconCache)
{
	(void) align; (void) transform;
	if (!suiteOf(theIconCache) || !theRect)
		return paramErr;
	struct IconSource s;
	if (!sourceOfSuite(theIconCache, theRect, &s))
		return noMaskFoundErr;
	releaseSource(&s);
	return noErr;
}

OSErr GetIconCacheData(IconCacheRef theIconCache, void **theData)
{
	struct Suite *s = suiteOf(theIconCache);
	if (!s || !theData)
		return paramErr;
	*theData = s->getterData;
	return noErr;
}

OSErr SetIconCacheData(IconCacheRef theIconCache, void *theData)
{
	struct Suite *s = suiteOf(theIconCache);
	if (!s)
		return paramErr;
	s->getterData = theData;
	return noErr;
}

OSErr GetIconCacheProc(IconCacheRef theIconCache, IconGetterUPP *theProc)
{
	struct Suite *s = suiteOf(theIconCache);
	if (!s || !theProc)
		return paramErr;
	*theProc = s->getter;
	return noErr;
}

OSErr SetIconCacheProc(IconCacheRef theIconCache, IconGetterUPP theProc)
{
	struct Suite *s = suiteOf(theIconCache);
	if (!s)
		return paramErr;
	s->getter = theProc;
	return noErr;
}

// The icons a method gives are used once: the suite that holds them is thrown away afterwards, without its data
static OSErr withMethodSuite(IconGetterUPP method, void *data, OSErr (*body)(IconSuiteRef, void *), void *context)
{
	IconSuiteRef suite;
	OSErr err = MakeIconCache(&suite, method, data);
	if (err != noErr)
		return err;
	err = body(suite, context);
	DisposeIconSuite(suite, false);
	return err;
}

struct PlotContext { const Rect *rect; IconAlignmentType align; IconTransformType transform; };
static OSErr plotBody(IconSuiteRef suite, void *context)
{
	struct PlotContext *c = context;
	return PlotIconSuite(c->rect, c->align, c->transform, suite);
}

OSErr PlotIconMethod(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconGetterUPP theMethod, void *yourDataPtr)
{
	struct PlotContext c = { theRect, align, transform };
	return withMethodSuite(theMethod, yourDataPtr, plotBody, &c);
}

// ----------------------------------------------------------------------------------------------- regions and hit tests

static OSErr suiteMask(IconSuiteRef suite, const Rect *iconRect, RgnHandle *out)
{
	struct IconSource s;
	if (!iconRect || !suiteOf(suite))
		return paramErr;
	if (!sourceOfSuite(suite, iconRect, &s))
		return noMaskFoundErr;
	releaseSource(&s);
	struct Rendering r;
	int rc = render(&s, iconRect, kTransformNone, 0, 0, &r);
	if (rc < 0)
		return memFullErr;
	RgnHandle rgn = NULL;
	if (rc > 0) {
		rgn = maskRegion(&r, iconRect);
		freeRendering(&r);
		if (!rgn)
			return memFullErr;
	} else {
		rgn = NewRgn();
		if (!rgn)
			return memFullErr;
	}
	*out = rgn;
	return noErr;
}

OSErr IconSuiteToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite)
{
	(void) align;
	RgnHandle mask = NULL;
	if (!theRgn)
		return paramErr;
	OSErr err = suiteMask(theIconSuite, iconRect, &mask);
	if (err != noErr)
		return err;
	CopyRgn(mask, theRgn);
	DisposeRgn(mask);
	return noErr;
}

Boolean PtInIconSuite(Point testPt, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite)
{
	(void) align;
	RgnHandle mask = NULL;
	if (suiteMask(theIconSuite, iconRect, &mask) != noErr)
		return false;
	Boolean in = PtInRgn(testPt, mask);
	DisposeRgn(mask);
	return in;
}

Boolean RectInIconSuite(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite)
{
	(void) align;
	RgnHandle mask = NULL;
	if (!testRect || suiteMask(theIconSuite, iconRect, &mask) != noErr)
		return false;
	Boolean in = RectInRgn(testRect, mask);
	DisposeRgn(mask);
	return in;
}

OSErr IconIDToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, SInt16 iconID)
{
	IconSuiteRef suite;
	OSErr err = GetIconSuite(&suite, iconID, kSelectorAllAvailableData);
	if (err != noErr)
		return err;
	err = IconSuiteToRgn(theRgn, iconRect, align, suite);
	DisposeIconSuite(suite, true);
	return err;
}

Boolean PtInIconID(Point testPt, const Rect *iconRect, IconAlignmentType align, SInt16 iconID)
{
	IconSuiteRef suite;
	if (GetIconSuite(&suite, iconID, kSelectorAllAvailableData) != noErr)
		return false;
	Boolean in = PtInIconSuite(testPt, iconRect, align, suite);
	DisposeIconSuite(suite, true);
	return in;
}

Boolean RectInIconID(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, SInt16 iconID)
{
	IconSuiteRef suite;
	if (GetIconSuite(&suite, iconID, kSelectorAllAvailableData) != noErr)
		return false;
	Boolean in = RectInIconSuite(testRect, iconRect, align, suite);
	DisposeIconSuite(suite, true);
	return in;
}

struct MethodContext { RgnHandle rgn; Point pt; const Rect *test; const Rect *iconRect; IconAlignmentType align; int kind; Boolean result; };
static OSErr methodBody(IconSuiteRef suite, void *context)
{
	struct MethodContext *c = context;
	switch (c->kind) {
		case 0: return IconSuiteToRgn(c->rgn, c->iconRect, c->align, suite);
		case 1: c->result = PtInIconSuite(c->pt, c->iconRect, c->align, suite); return noErr;
		default: c->result = RectInIconSuite(c->test, c->iconRect, c->align, suite); return noErr;
	}
}

OSErr IconMethodToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr)
{
	struct MethodContext c = { .rgn = theRgn, .iconRect = iconRect, .align = align, .kind = 0 };
	return withMethodSuite(theMethod, yourDataPtr, methodBody, &c);
}

Boolean PtInIconMethod(Point testPt, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr)
{
	struct MethodContext c = { .pt = testPt, .iconRect = iconRect, .align = align, .kind = 1 };
	return withMethodSuite(theMethod, yourDataPtr, methodBody, &c) == noErr && c.result;
}

Boolean RectInIconMethod(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr)
{
	struct MethodContext c = { .test = testRect, .iconRect = iconRect, .align = align, .kind = 2 };
	return withMethodSuite(theMethod, yourDataPtr, methodBody, &c) == noErr && c.result;
}

// ----------------------------------------------------------------------------------------------- icon families

// An icon family is a sequence of elements, each of a type, the size of the element (with these eight bytes) and the data,
// in big endian order, after a header of the type 'icns' and the size of the family.
static uint32_t be32(const uint8_t *p) { return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3]; }
static void putbe32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

OSErr IconFamilyToIconSuite(IconFamilyHandle iconFamily, IconSelectorValue whichIcons, IconSuiteRef *iconSuite)
{
	if (!iconFamily || !*iconFamily || !iconSuite)
		return paramErr;
	const uint8_t *d = (const uint8_t *) *iconFamily;
	long size = GetHandleSize((Handle) iconFamily);
	if (size < 8)
		return paramErr;
	long total = (long) be32(d + 4);
	if (total > size)
		total = size;
	OSErr err = NewIconSuite(iconSuite);
	if (err != noErr)
		return err;
	for (long at = 8; at + 8 <= total;) {
		long n = (long) be32(d + at + 4);
		if (n < 8 || at + n > total)
			break;
		ResType type = (ResType) be32(d + at);
		IconSelectorValue sel = selectorOfType(type);
		if (sel & whichIcons) {
			Handle h = NewHandle(n - 8);
			if (h) {
				memcpy(*h, d + at + 8, (size_t) (n - 8));
				AddIconToSuite(h, *iconSuite, type);
			}
		}
		at += n;
	}
	return noErr;
}

// QUIRK: the elements of the family come in the order small, large (observed for the 1-bit data of the two sizes); the
// order among the other data types is that of the smaller sizes first. Evidence: black-box observation on macOS 10.14.4
// i386 (tier 2): a suite with 'ICN#' then 'ics#' gave a family with 'ics#' first. Test: icon_utilities.
OSErr IconSuiteToIconFamily(IconSuiteRef iconSuite, IconSelectorValue whichIcons, IconFamilyHandle *iconFamily)
{
	struct Suite *s = suiteOf(iconSuite);
	if (!s || !iconFamily)
		return paramErr;
	static const ResType order[] = {
		'icm#', 'icm4', 'icm8', 'ics#', 'ics4', 'ics8', 'is32', 's8mk', 'ICN#', 'icl4', 'icl8', 'il32', 'l8mk',
		'ich#', 'ich4', 'ich8', 'ih32', 'h8mk',
	};
	long total = 8;
	for (size_t k = 0; k < sizeof(order) / sizeof(order[0]); k++) {
		Handle h = NULL;
		GetIconFromSuite(&h, iconSuite, order[k]);
		if (h && (selectorOfType(order[k]) & whichIcons))
			total += 8 + GetHandleSize(h);
	}
	Handle fam = NewHandle(total);
	if (!fam)
		return memFullErr;
	uint8_t *d = (uint8_t *) *fam;
	putbe32(d, 'icns');
	putbe32(d + 4, (uint32_t) total);
	long at = 8;
	for (size_t k = 0; k < sizeof(order) / sizeof(order[0]); k++) {
		Handle h = NULL;
		GetIconFromSuite(&h, iconSuite, order[k]);
		if (!h || !(selectorOfType(order[k]) & whichIcons))
			continue;
		long n = GetHandleSize(h);
		putbe32(d + at, order[k]);
		putbe32(d + at + 4, (uint32_t) (n + 8));
		memcpy(d + at + 8, *h, (size_t) n);
		at += n + 8;
	}
	*iconFamily = (IconFamilyHandle) fam;
	return noErr;
}

// ----------------------------------------------------------------------------------------------- icon references

// IconRefs are drawn by IconRefs.c, which fills a bitmap with the icon; the mask of the plot is the pixels that are
// at least half covered
extern int _HIIconRefRender(IconRef icon, int w, int h, SInt16 transform, uint8_t *argbPremultiplied);

static int renderIconRef(IconRef icon, const Rect *dest, IconTransformType transform, struct Rendering *out)
{
	int w = dest->right - dest->left, h = dest->bottom - dest->top;
	memset(out, 0, sizeof(*out));
	if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
		return -2;
	out->width = w;
	out->height = h;
	out->maskRow = ((w + 15) / 16) * 2;
	out->maskBits = calloc((size_t) h, (size_t) out->maskRow);
	out->argb = calloc((size_t) h * w, 4);
	if (!out->maskBits || !out->argb) {
		freeRendering(out);
		return -1;
	}
	if (!_HIIconRefRender(icon, w, h, transform, out->argb)) {
		freeRendering(out);
		return 0;
	}
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			uint8_t *p = out->argb + ((size_t) y * w + x) * 4;
			int a = p[0];
			if (a < 128) {
				p[0] = p[1] = p[2] = p[3] = 0;
				continue;
			}
			// back to straight color, the mask is what makes the pixel part of the plot
			for (int k = 1; k < 4; k++) {
				int v = (p[k] * 255 + a / 2) / a;
				p[k] = (uint8_t) (v > 255 ? 255 : v);
			}
			p[0] = 0xFF;
			out->maskBits[y * out->maskRow + (x >> 3)] |= (uint8_t) (0x80 >> (x & 7));
		}
	return 1;
}

OSErr PlotIconRef(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconServicesUsageFlags theIconServicesUsageFlags, IconRef theIconRef)
{
	// QUIRK: the alignment does not change the rectangle that the icon covers (see PlotIconRefInContext); a NULL icon
	// draws the icon of an unknown kind. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), probe ir7.c
	// (Q rows). Test: iconref (test_plot_icon_ref).
	(void) align;
	(void) theIconServicesUsageFlags;
	if (!theRect)
		return paramErr;
	struct Rendering r;
	int rc = renderIconRef(theIconRef, theRect, transform, &r);
	if (rc == -2)
		return paramErr;
	if (rc < 0)
		return memFullErr;
	if (rc == 0)
		return -2582; // no icon data available
	OSErr err = plotRendering(&r, theRect);
	freeRendering(&r);
	return err;
}

static int iconRefMaskAt(const struct Rendering *r, int x, int y)
{
	if (x < 0 || y < 0 || x >= r->width || y >= r->height)
		return 0;
	return (r->maskBits[y * r->maskRow + (x >> 3)] >> (7 - (x & 7))) & 1;
}

Boolean PtInIconRef(const Point *testPt, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags theIconServicesUsageFlags, IconRef theIconRef)
{
	(void) align;
	(void) theIconServicesUsageFlags;
	struct Rendering r;
	if (!testPt || !iconRect || renderIconRef(theIconRef, iconRect, 0, &r) != 1)
		return false;
	Boolean hit = iconRefMaskAt(&r, testPt->h - iconRect->left, testPt->v - iconRect->top) != 0;
	freeRendering(&r);
	return hit;
}

Boolean RectInIconRef(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef)
{
	(void) align;
	(void) iconServicesUsageFlags;
	struct Rendering r;
	if (!testRect || !iconRect || renderIconRef(theIconRef, iconRect, 0, &r) != 1)
		return false;
	Boolean hit = false;
	for (int y = testRect->top; y < testRect->bottom && !hit; y++)
		for (int x = testRect->left; x < testRect->right; x++)
			if (iconRefMaskAt(&r, x - iconRect->left, y - iconRect->top)) {
				hit = true;
				break;
			}
	freeRendering(&r);
	return hit;
}

OSErr IconRefToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef)
{
	(void) align;
	(void) iconServicesUsageFlags;
	if (!theRgn || !iconRect)
		return paramErr;
	struct Rendering r;
	int rc = renderIconRef(theIconRef, iconRect, 0, &r);
	if (rc == -2)
		return paramErr;
	if (rc < 0)
		return memFullErr;
	if (rc == 0)
		return -2582;
	RgnHandle mask = maskRegion(&r, iconRect);
	freeRendering(&r);
	if (!mask)
		return memFullErr;
	CopyRgn(mask, theRgn);
	DisposeRgn(mask);
	return noErr;
}

// ----------------------------------------------------------------------------------------------- icons of menu items

// Private, for the menus of HIToolbox, which draw into a Quartz context: a color icon or an icon suite stretched to width by
// height pixels, as premultiplied ARGB. 0 when there is nothing to draw.
int _HIIconRenderPixels(const void *icon, Boolean isSuite, int width, int height, IconTransformType transform, uint8_t *argb)
{
	Rect dest = { 0, 0, (short) height, (short) width };
	struct IconSource s;
	struct Rendering r;
	int label = 0;

	if (!icon || !argb || width <= 0 || height <= 0 || width > 1024 || height > 1024)
		return 0;
	if (isSuite) {
		struct Suite *su = suiteOf((IconSuiteRef) icon);
		if (!su || !sourceOfSuite((IconSuiteRef) icon, &dest, &s))
			return 0;
		label = suiteOf((IconSuiteRef) icon)->label;
	} else {
		CIconHandle color = (CIconHandle) icon;
		if (!*color)
			return 0;
		sourceOfCIcon(*color, &s);
		if (!s.pixels)
			return 0;
	}
	int drawn = render(&s, &dest, transform, label, 1, &r);
	if (drawn == 1) {
		for (long i = 0; i < (long) width * height; i++) {
			uint8_t *p = r.argb + i * 4;
			if (r.alpha) {
				int a = p[0] ? r.alpha[i] : 0;
				p[0] = (uint8_t) a;
				for (int c = 1; c < 4; c++)
					p[c] = (uint8_t) ((p[c] * a + 127) / 255);
			}
		}
		memcpy(argb, r.argb, (size_t) width * height * 4);
		freeRendering(&r);
	}
	if (isSuite)
		releaseSource(&s);
	return drawn == 1;
}

#endif
