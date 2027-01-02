/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Graphics state and drawing on the pixel memory of QuickDraw ports (32-bit only, as on macOS).
//
// Every port carries the QuickDraw graphics state (pen, colors, patterns, text settings, clip
// region). Drawing writes real pixels of the port's PixMap: 32-bit ARGB (depth 32/24), 32-bit
// BGRA (depth 0) and 16-bit 1-5-5-5. Text drawing and picture recording are not implemented
// here: DrawString, StringWidth, OpenCPicture and ClosePicture are absent on purpose.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MixedModeCallable.h>
#include "QDLines.h"
#include <CoreGraphics/CGDirectDisplay.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <elfcalls.h>
#include <stdint.h>
#include <sys/mman.h>
#include <stdlib.h>
#include <pthread.h>
#include <limits.h>
#include <string.h>
#include <time.h>


// Transfer modes (Imaging With QuickDraw, 3-10 and 4-34).
enum {
	kSrcCopy = 0, kSrcOr = 1, kSrcXor = 2, kSrcBic = 3, kNotSrcCopy = 4, kNotSrcOr = 5, kNotSrcXor = 6, kNotSrcBic = 7,
	kPatCopy = 8, kPatOr = 9, kPatXor = 10, kPatBic = 11,
	kNotPatCopy = 12, kNotPatOr = 13, kNotPatXor = 14, kNotPatBic = 15,
	kTransparent = 36, kAddOver = 34, kDitherCopy = 64
};

static const QDPattern kBlack = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};
static const QDPattern kWhite = {{0, 0, 0, 0, 0, 0, 0, 0}};
static const QDPattern kGray = {{0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}};
static const QDPattern kLtGray = {{0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22}};
static const QDPattern kDkGray = {{0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD}};
static const RGBColor kRGBBlack = {0, 0, 0};
static const RGBColor kRGBWhite = {0xFFFF, 0xFFFF, 0xFFFF};

static struct QDPort *gPorts;

// ---------------------------------------------------------------- port registry and state

void QDPortInitState(struct QDPort *port)
{
	// The pen starts at 0,0 of the local coordinates, wherever the port's rectangle lies (observed black-box, see
	// tests/src/qd_port_state.c).
	port->penLoc.h = port->penLoc.v = 0;
	port->penSize.h = port->penSize.v = 1;
	port->penMode = kPatCopy;
	port->penVis = 0;
	port->penPat = kBlack;
	port->bkPat = kWhite;
	port->penPix = port->bkPix = port->fillPix = NULL;
	port->penPixOwned = port->bkPixOwned = false;
	port->fgColor = kRGBBlack;
	port->bkColor = kRGBWhite;
	QDPortUpdateColorIndex(port, true);
	QDPortUpdateColorIndex(port, false);
	port->txFont = 0;
	port->txSize = 0;
	port->txMode = kSrcOr;
	port->txFace = 0;
	port->textFlags = 0;
	port->textFlagsOverride = false;
	port->clipRgn = NULL;
	port->globalOrigin.h = port->globalOrigin.v = 0;
	port->fracHPen = (short) 0x8000; // observed: one half
	port->opColor = kRGBBlack;
	port->hiliteColor = kQDSystemHilite;
	port->visRgn = NewRgn();
	if (port->visRgn)
		RectRgn(port->visRgn, &port->portRect);
	port->portPixMap = port->pixMapOverride ? port->pixMapOverride : &port->pixMapPtr;
	port->portVersion = (short) 0xC000; // a color port (CGrafPort)
	port->next = gPorts;
	gPorts = port;
}

void QDPortDisposeState(struct QDPort *port)
{
	for (struct QDPort **p = &gPorts; *p; p = &(*p)->next)
		if (*p == port) {
			*p = port->next;
			break;
		}
	QDPixPatRelease(&port->penPix, &port->penPixOwned);
	QDPixPatRelease(&port->bkPix, &port->bkPixOwned);
	QDPixPatRelease(&port->fillPix, NULL);
	if (port->clipRgn)
		DisposeRgn(port->clipRgn);
	port->clipRgn = NULL;
	if (port->visRgn)
		DisposeRgn(port->visRgn);
	port->visRgn = NULL;
	if (port->dirtyRgn)
		DisposeRgn(port->dirtyRgn);
	port->dirtyRgn = NULL;
	QDRgnDefDispose(port);
	QDPolyDefDispose(port);
	QDDeviceDispose(port);
}

Boolean QDPortIsLive(const struct QDPort *port)
{
	for (struct QDPort *p = gPorts; p; p = p->next)
		if (p == port)
			return true;
	return false;
}

Boolean _QDIsPortPixels(const void *address)
{
	const char *at = address;

	for (struct QDPort *p = gPorts; p; p = p->next)
	{
		if ((p->ownsPixels || p->screenMapped) && p->pixels != NULL && at >= (const char *) p->pixels
				&& at < (const char *) p->pixels + p->length)
			return true;
		if (p->bitsRedirected && (p->ownBits.ownsPixels || p->ownBits.screenMapped) && p->ownBits.pixels != NULL
				&& at >= (const char *) p->ownBits.pixels && at < (const char *) p->ownBits.pixels + p->ownBits.length)
			return true;
	}
	return false;
}

// A BitMap that stands for a color port: the portBits field of a color port holds the handle of its pixel map in the place of
// baseAddr and the two high bits of portVersion (0xC000) in the place of rowBytes, so a program that passes
// (BitMap *) &port->portBits, or a BitMap of its own with a pixel map handle in baseAddr and the two high bits of rowBytes
// set, means that pixel map. Reference: Inside Macintosh: Imaging With QuickDraw, CGrafPort (portPixMap, portVersion).
// QUIRK: only the two high bits of rowBytes are looked at, so 0xFFFF or 0xC001 name a handle as 0xC000 does. The documentation
// gives 0xC000 (the portVersion of a color port). Evidence is an inference (tier 5, needs maintainer approval): a program
// written for the system builds such a BitMap on its stack with the rest of rowBytes left at whatever the stack holds (the
// color it just read, here), and the system takes it for a handle. Test: tests/src/qd_copybits_port_bits.c
// (quirk_only_the_two_high_bits_count)
static Boolean bits_is_pixmap_handle(const BitMap *b)
{
	return b && b->baseAddr && (b->rowBytes & 0xC000) == 0xC000;
}

// The BitMap pointer CopyBits receives for a port is the address of its PixMap, or the portBits of the port (see above). The portBits of
// a GrafPort is at offset 2 of its record: for a port that has that layout (the window of a classic program) that address names the port,
// whatever the pixels it shows. The window's portBits starts inside the display's memory, at the window's place, so a comparison with the
// BitMap of the screen does not find it, and the copy would be taken for one into a 1-bit BitMap. The same holds for a port that OpenPort
// made in the program's record. Reference: Inside Macintosh: Imaging With QuickDraw, "CopyBits" (the destination can be the portBits of
// the current port) and "The GrafPort Record".
static Boolean is_copy_of(const PixMap *pm, const void *bits);

struct QDPort *QDPortFromPixMap(const void *bits)
{
	for (struct QDPort *p = gPorts; p; p = p->next)
		if ((const void *) &p->pixMap == bits || (p->grafPortLayout && (const char *) p + 2 == (const char *) bits)) {
			QDPortTakeRowBytes(p);
			return p;
		}
	struct QDPort *record = QDPortFromBitsInRecord(bits);
	if (record)
		return record;
	// The portBits of a color port made in the program's own record holds the handle of the port's pixel map, which may be one that the
	// program made: it is the current port when the pixels that the port draws into are those of that map.
	if (bits_is_pixmap_handle((const BitMap *) bits)) {
		PixMapHandle handle = (PixMapHandle) ((const BitMap *) bits)->baseAddr;
		struct QDPort *owner = QDPortFromPixMapHandle(handle);
		if (owner)
			return owner;
		bits = *handle;
	}
	struct QDPort *current = (struct QDPort *) gCurrentPort;
	return current && bits && QDPortIsLive(current) && is_copy_of(&current->pixMap, bits) ? current : NULL;
}

// A program may pass a copy of the record of the current port's pixel map: it names the same pixels at the same coordinates, so the copy is
// one into the current port, clipped to its clipping and visible regions.
// QUIRK: the reference says only that a copy into the pixel map of the current port is clipped to those regions, not how that pixel map is
// recognized. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2): CopyBits into a 50-byte copy of the pixel map of a GWorld is
// clipped to the clipping region when the GWorld is current, and not when another port is.
// Test: quirk_copy_of_the_pixel_map in tests/src/qd_copybits_port_bits.c
static Boolean is_copy_of(const PixMap *pm, const void *bits)
{
	const PixMap *other = bits;

	return pm->baseAddr != NULL && other->baseAddr == pm->baseAddr && other->rowBytes < 0 && other->rowBytes == pm->rowBytes
		&& EqualRect(&other->bounds, &pm->bounds) && other->pixelSize == pm->pixelSize;
}

struct QDPort *QDPortCurrent(void);

// The current port, or NULL when there is none (before the program has made one current, or after the current port was disposed
// of): a drawing or pen call then has nothing to act on and does nothing. QDError is not touched: it reports the memory, stack and
// region failures of QuickDraw operations (Imaging With QuickDraw, "QDError"), and the absence of a port is not one of them, so a
// program that checks it after such a call must not find an error it never caused.
static struct QDPort *current(void)
{
	struct QDPort *p = PORT_FROM(gCurrentPort);
	if (p == NULL || !QDPortIsLive(p))
		return NULL;
	return p;
}

// Not an Apple API, and exported on purpose: the Window Manager (HIToolbox, MacWindows.c) records where a window port
// lies on the screen, which no public call of QuickDraw sets.
void QDPortSetGlobalOrigin(CGrafPtr port, short h, short v)
{
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p)) {
		p->globalOrigin.h = h;
		p->globalOrigin.v = v;
		p->isWindowPort = true; // only window ports have a place on the screen
		QDPortUpdateScreenMapping(p);
	}
}

struct QDPort *QDPortCurrent(void)
{
	return current();
}

// ---------------------------------------------------------------- pixels

// The byte that holds the pixel at x, y, or NULL outside the pixels. *shift is the position of the pixel in the byte for the
// maps of 1, 2 and 4 bits per pixel (the leftmost pixel is in the high bits: Imaging With QuickDraw, "Pixel Maps"), 0 for the others.
static uint8_t *pixel_at(struct QDPort *p, int x, int y, int *shift)
{
	const Rect *b = &p->pixMap.bounds;
	p->changed = true; // (what is read as well: a window port that is flushed too often is cheaper than one that is not flushed)
	*shift = 0;
	if (x < b->left || x >= b->right || y < b->top || y >= b->bottom)
		return NULL;
	if (p->pixMap.pixelSize < 8) {
		int bit = (x - b->left) * p->pixMap.pixelSize;
		*shift = 8 - p->pixMap.pixelSize - (bit & 7);
		return (uint8_t *) p->pixels + (size_t) (y - b->top) * p->rowBytes + (size_t) (bit >> 3);
	}
	return (uint8_t *) p->pixels + (size_t) (y - b->top) * p->rowBytes
		+ (size_t) (x - b->left) * (p->pixMap.pixelSize / 8);
}

// The luminance of a color in 16 bits, with the weights of the NTSC primaries
static uint16_t luminance(RGBColor c)
{
	return (uint16_t) ((299u * c.red + 587u * c.green + 114u * c.blue) / 1000u);
}

// The pixel value of the gray level of a color in an indexed map of fewer than 8 bits that has no color table: the nearest value of
// the default ramp, where 0 is white and the last value is black. At 1 bit a color whose luminance is below half is black, so RGB red
// (a luminance of about a quarter) is black and not white. Imaging With QuickDraw, "Color Tables": a pixel takes the nearest color of
// the table, and the standard tables of 1, 2 and 4 bits run from white to black.
static unsigned gray_index(RGBColor c, unsigned mask)
{
	return ((0xFFFFu - luminance(c)) * mask + 0x7FFFu) / 0xFFFFu;
}

// The color of an index in a color table: an entry of a table that is indexed by position (the device flag, or a table that names
// palette entries, whose value fields are those), or the entry with that value
static Boolean ctab_color(CTabHandle t, unsigned index, RGBColor *c)
{
	if (!t || !*t)
		return false;
	const ColorTable *ct = *t;
	unsigned n = (unsigned) ct->ctSize + 1;
	if (n > 256)
		return false;
	if (ct->ctFlags & (0x8000 | kQDColorTablePalette)) {
		if (index >= n)
			return false;
		*c = ct->ctTable[index].rgb;
		return true;
	}
	for (unsigned i = 0; i < n; i++)
		if ((unsigned) (uint16_t) ct->ctTable[i].value == index) {
			*c = ct->ctTable[i].rgb;
			return true;
		}
	return false;
}

// The index of the entry of a color table that is nearest to a color
static unsigned ctab_nearest_search(CTabHandle t, RGBColor c)
{
	const ColorTable *ct = *t;
	unsigned n = (unsigned) ct->ctSize + 1, best = 0, position = 0;
	long long bestDist = -1;   // 64 bits: a squared difference of 16-bit components does not fit a 32-bit long
	if (n > 256)
		n = 256;
	// reserved and animated entries of the screen's table are not there for a color search
	const unsigned char *marks = _QDMainTableMarks(t);
	const unsigned char held = kQDEntryReserved | kQDEntryAnimated;
	for (unsigned i = 0; i < n; i++) {
		if (marks && (marks[i] & held))
			continue;
		long long dr = (long long) c.red - ct->ctTable[i].rgb.red, dg = (long long) c.green - ct->ctTable[i].rgb.green,
			db = (long long) c.blue - ct->ctTable[i].rgb.blue;
		long long dist = dr * dr + dg * dg + db * db;
		if (bestDist < 0 || dist < bestDist) {
			bestDist = dist;
			position = i;
		}
	}
	if (bestDist >= 0 && n == (unsigned) ct->ctSize + 1 && !(marks && (marks[ct->ctSize] & held)))
		position = (unsigned) QDPreferLastBlack(t, position);
	if (n)
		best = (ct->ctFlags & 0x8000) ? position : (unsigned) (uint16_t) ct->ctTable[position].value;
	return best;
}

// The index of the entry nearest to a color is remembered, so that a fill (one color for all its pixels) and a copy with
// few colors search the table once for each color. The memo is of one generation of the color tables (QDColorTablesChanged) and
// the table it was made for, with its seed; a thread has its own. Same result as the search.
enum { kNearMemo = 512 };
struct NearMemo { CTabHandle table; unsigned generation; SInt32 seed; short size; RGBColor color; unsigned index; };
static __thread struct NearMemo gNear[kNearMemo];

static unsigned ctab_nearest(CTabHandle t, RGBColor c)
{
	unsigned generation = QDColorTablesGeneration();
	unsigned h = (((unsigned) c.red * 31u + c.green) * 31u + c.blue) ^ (unsigned) ((uintptr_t) t >> 3);
	struct NearMemo *m = &gNear[(h ^ (h >> 9)) % kNearMemo];
	const ColorTable *ct = *t;
	if (m->table == t && m->generation == generation && m->seed == ct->ctSeed && m->size == ct->ctSize &&
			m->color.red == c.red && m->color.green == c.green && m->color.blue == c.blue)
		return m->index;
	unsigned index = ctab_nearest_search(t, c);
	*m = (struct NearMemo) { t, generation, ct->ctSeed, ct->ctSize, c, index };
	return index;
}

// The color of a pixel value of an indexed port and the pixel value that is nearest to a color, for the Quartz bridge (QDBridge.c):
// those of its color table, or without one the gray ramp of the depth that store() below draws with (1 bit: one is black)
Boolean QDPortIndexedColor(const struct QDPort *p, unsigned index, RGBColor *c)
{
	if (p->pixMap.pmTable && *p->pixMap.pmTable)
		return ctab_color(p->pixMap.pmTable, index, c);
	if (p->pixMap.pixelSize >= 8)
		return false;
	unsigned mask = (1u << p->pixMap.pixelSize) - 1;
	uint16_t v = (uint16_t) (0xFFFF - index * 0xFFFFu / mask);
	*c = (RGBColor) { v, v, v };
	return true;
}

unsigned QDPortNearestIndex(const struct QDPort *p, RGBColor c)
{
	unsigned mask = (1u << p->pixMap.pixelSize) - 1;
	if (p->pixMap.pmTable && *p->pixMap.pmTable)
		return ctab_nearest(p->pixMap.pmTable, c) & mask;
	return gray_index(c, mask);
}

// The port whose own colors are being drawn with, when its record holds another pixel value for one of them than the one
// found for the color: the color is written as that value
static __thread struct {
	const struct QDPort *port;
	RGBColor fg, bg;
	long fgValue, bkValue;
} gPortPixels;

static void store(struct QDPort *p, uint8_t *a, int shift, RGBColor c)
{
	p->changed = true;
	if (gPortPixels.port == p) {
		const RGBColor *fg = &gPortPixels.fg, *bg = &gPortPixels.bg;
		long value = -1;
		if (c.red == fg->red && c.green == fg->green && c.blue == fg->blue)
			value = gPortPixels.fgValue;
		else if (c.red == bg->red && c.green == bg->green && c.blue == bg->blue)
			value = gPortPixels.bkValue;
		if (value >= 0) {
			unsigned mask = (1u << p->pixMap.pixelSize) - 1;
			a[0] = (uint8_t) ((a[0] & ~(mask << shift)) | (((unsigned) value & mask) << shift));
			return;
		}
	}
	if (p->pixMap.pixelSize < 8) {
		// an index into the color table, or without one the gray ramp of the depth (1 bit: one is black)
		unsigned mask = (1u << p->pixMap.pixelSize) - 1, index;
		if (p->pixMap.pmTable && *p->pixMap.pmTable)
			index = ctab_nearest(p->pixMap.pmTable, c) & mask;
		else
			index = gray_index(c, mask);
		a[0] = (uint8_t) ((a[0] & ~(mask << shift)) | (index << shift));
	} else if (p->pixMap.pixelSize == 8) {
		// with a color table: its nearest entry; without one 8-bit gray, where 0 is white
		if (p->pixMap.pmTable && *p->pixMap.pmTable)
			a[0] = (uint8_t) ctab_nearest(p->pixMap.pmTable, c);
		else
			a[0] = (uint8_t) (0xFF - (luminance(c) >> 8));
	} else if (p->pixMap.pixelSize == 16) {
		uint16_t v = (uint16_t) (((c.red >> 11) << 10) | ((c.green >> 11) << 5) | (c.blue >> 11));
		if (p->pixMap.pixelFormat == 0x4C353535 /* L555 */) { a[1] = v >> 8; a[0] = v & 0xFF; }
		else { a[0] = v >> 8; a[1] = v & 0xFF; }
	} else if (p->pixMap.pixelFormat == 0x42475241 /* BGRA */) {
		a[0] = c.blue >> 8; a[1] = c.green >> 8; a[2] = c.red >> 8; a[3] = 0xFF;
	} else {
		a[0] = 0xFF; a[1] = c.red >> 8; a[2] = c.green >> 8; a[3] = c.blue >> 8;
	}
}

static uint16_t widen8(uint8_t v) { return (uint16_t) (v << 8 | v); }

static uint16_t widen5(unsigned v) { v &= 31; return (uint16_t) ((v << 11) | (v << 6) | (v << 1) | (v >> 4)); }

static RGBColor load(struct QDPort *p, const uint8_t *a, int shift)
{
	RGBColor c;
	if (p->pixMap.pixelSize < 8) {
		unsigned mask = (1u << p->pixMap.pixelSize) - 1, index = (a[0] >> shift) & mask;
		if (!ctab_color(p->pixMap.pmTable, index, &c))
			c.red = c.green = c.blue = (uint16_t) (0xFFFF - index * 0xFFFF / mask);
	} else if (p->pixMap.pixelSize == 8) {
		if (!ctab_color(p->pixMap.pmTable, a[0], &c))
			c.red = c.green = c.blue = widen8((uint8_t) (0xFF - a[0]));
	} else if (p->pixMap.pixelSize == 16) {
		unsigned v = p->pixMap.pixelFormat == 0x4C353535 ? ((unsigned) a[1] << 8 | a[0]) : ((unsigned) a[0] << 8 | a[1]);
		c.red = widen5(v >> 10); c.green = widen5(v >> 5); c.blue = widen5(v);
	} else if (p->pixMap.pixelFormat == 0x42475241) {
		c.red = widen8(a[2]); c.green = widen8(a[1]); c.blue = widen8(a[0]);
	} else {
		c.red = widen8(a[1]); c.green = widen8(a[2]); c.blue = widen8(a[3]);
	}
	return c;
}

// The rectangle a region is when it is one (a NULL region is the whole plane), for the fills that can go by rows. It is
// read from the region at each use: clipRgn of a port is a field that a program may change through its handle (Imaging With QuickDraw, "GrafPort").
static Boolean region_as_rect(RgnHandle rgn, Rect *out)
{
	if (rgn == NULL) {
		SetRect(out, -32767, -32767, 32767, 32767);
		return true;
	}
	if (*rgn == NULL || (*rgn)->rgnSize != 10)
		return false;
	*out = (*rgn)->rgnBBox;
	return true;
}

RGBColor QDReadPixMapColor(const PixMap *pixMap, unsigned x, unsigned y)
{
	struct QDPort view = {0};
	view.pixMap = *pixMap;
	unsigned bit = x * pixMap->pixelSize;
	const uint8_t *pixel = (const uint8_t *) pixMap->baseAddr + y * (pixMap->rowBytes & 0x3FFF) + bit / 8;
	int shift = pixMap->pixelSize < 8 ? 8 - pixMap->pixelSize - (bit & 7) : 0;
	return load(&view, pixel, shift);
}

void QDWritePixMapColor(PixMap *pixMap, unsigned x, unsigned y, RGBColor color)
{
	struct QDPort view = {0};
	view.pixMap = *pixMap;
	unsigned bit = x * pixMap->pixelSize;
	uint8_t *pixel = (uint8_t *) pixMap->baseAddr + y * (pixMap->rowBytes & 0x3fff) + bit / 8;
	int shift = pixMap->pixelSize < 8 ? 8 - pixMap->pixelSize - (bit & 7) : 0;
	if (pixMap->pixelSize == 32) {
		unsigned unused = pixMap->pixelFormat == 'BGRA' ? 3 : 0;
		uint8_t preserved = pixel[unused];
		store(&view, pixel, shift, color);
		pixel[unused] = preserved;
	} else
		store(&view, pixel, shift, color);
}

static Boolean clipped_in(struct QDPort *p, int x, int y)
{
	if (p->visRgn) {
		Point v = {(short) y, (short) x};
		if (!PtInRgn(v, p->visRgn))
			return false;
	}
	Rect clip;
	if (region_as_rect(p->clipRgn, &clip))
		return x >= clip.left && x < clip.right && y >= clip.top && y < clip.bottom;
	Point pt = {(short) y, (short) x};
	return PtInRgn(pt, p->clipRgn);
}

static Boolean pattern_bit(const QDPattern *pat, int x, int y)
{
	return (pat->pat[y & 7] >> (7 - (x & 7))) & 1;
}

// The pixel pattern the current fill takes its pixels from, or NULL for the bit pattern given (set around the calls
// that draw with the pen, background or fill pixel pattern of a port)
static __thread QDPixPatHandle gPix;

static short screen_depth(void)
{
	GDHandle gd = GetMainDevice();
	return gd && *gd && (*gd)->gdPMap && *(*gd)->gdPMap ? (*(*gd)->gdPMap)->pixelSize : 0;
}

// Pattern transfer of a color of a pixel pattern. The transfer modes work on the inverted values, in which black is
// the set bit, as for bit patterns: patOr keeps the darker of the destination and the pattern, and so on (observed on
// Mac OS X 10.14.4, tier 2, probe pp1.c; test qd_pixel_patterns). The modes that are not pattern copies, ors, xors or
// bics of the pattern (blend and the like) leave the pixel unchanged.
static void color_pattern_pixel(struct QDPort *p, uint8_t *a, int shift, RGBColor pat, short mode)
{
	if (mode < kPatCopy || mode > kNotPatBic)
		return;
	RGBColor dst = load(p, a, shift);
	uint16_t s[3] = {pat.red, pat.green, pat.blue}, d[3] = {dst.red, dst.green, dst.blue}, r[3];
	for (int i = 0; i < 3; i++) {
		uint16_t pb = (uint16_t) ~((mode & 4) ? (uint16_t) ~s[i] : s[i]), db = (uint16_t) ~d[i], v;
		switch (mode & 3) {
			case 0: v = pb; break;
			case 1: v = db | pb; break;
			case 2: v = db ^ pb; break;
			default: v = db & (uint16_t) ~pb; break;
		}
		r[i] = (uint16_t) ~v;
	}
	store(p, a, shift, (RGBColor) {r[0], r[1], r[2]});
}

static Boolean same_pixel(RGBColor a, RGBColor b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

// The hilite mode (Imaging With QuickDraw, "Highlighting"): a pixel of the background color becomes one of the port's highlight color,
// and one of the highlight color becomes the background color; the others stay. The colors are compared as the pixels hold them.
static void hilite_pixel(struct QDPort *p, uint8_t *a, int shift, RGBColor bg)
{
	RGBColor now = load(p, a, shift), back, high;

	store(p, a, shift, bg);
	back = load(p, a, shift);
	store(p, a, shift, p->hiliteColor);
	high = load(p, a, shift);
	if (same_pixel(now, back))
		return;   // the highlight color is stored
	store(p, a, shift, same_pixel(now, high) ? bg : now);
}

// Pattern transfer of one pixel (Imaging With QuickDraw, Table 3-1, color behaviour 4-34).
static void pattern_pixel(struct QDPort *p, int x, int y, const QDPattern *pat, short mode,
		RGBColor fg, RGBColor bg)
{
	int shift;
	uint8_t *a = pixel_at(p, x, y, &shift);
	if (a == NULL || !clipped_in(p, x, y))
		return;
	Boolean bit;
	if (gPix) {
		RGBColor c;
		short own;
		int kind = QDPixPatColor(gPix, (GrafPtr) p, x - p->patternOrigin.h, y - p->patternOrigin.v, &c, &own, &bit);
		if (kind == 0)
			return;
		if (kind == 2) {
			// (the index of a palette entry is that of the screen's table)
			if (own >= 0 && mode == kPatCopy && p->pixMap.pixelSize <= 8 && p->pixMap.pixelSize == screen_depth()) {
				unsigned mask = (1u << p->pixMap.pixelSize) - 1;
				p->changed = true;
				a[0] = (uint8_t) ((a[0] & ~(mask << shift)) | (((unsigned) own & mask) << shift));
			} else {
				color_pattern_pixel(p, a, shift, c, mode);
			}
			return;
		}
	} else {
		bit = pattern_bit(pat, x - p->patternOrigin.h, y - p->patternOrigin.v);
	}
	if (mode == hilite) {
		if (bit)
			hilite_pixel(p, a, shift, bg);
		return;
	}
	if (mode & 4)
		bit = !bit;
	switch (mode & 3) {
		case 0: store(p, a, shift, bit ? fg : bg); break;
		case 1: if (bit) store(p, a, shift, fg); break;
		case 2:
			if (bit && p->pixMap.pixelSize <= 8) {
				// an index is inverted as it is, whatever colors the table has: the same drawing a second time brings the picture back
				// (observed on Mac OS X 10.14.4, i386; test: tests/src/qd_line_pen_modes.c)
				p->changed = true;
				a[0] ^= (uint8_t) (((1u << p->pixMap.pixelSize) - 1) << shift);
			} else if (bit) {
				RGBColor c = load(p, a, shift);
				c.red = ~c.red; c.green = ~c.green; c.blue = ~c.blue;
				store(p, a, shift, c);
			}
			break;
		case 3: if (bit) store(p, a, shift, bg); break;
	}
}

// A source transfer mode given to PenMode draws as the pattern mode of the same operation.
#define PENMODE(p) ((p)->penMode < kPatCopy ? ((p)->penMode & 7) + kPatCopy : (p)->penMode)

// A fill with a solid pattern (every row all ones or all zeros) that copies the pattern, in a port whose pixels are whole bytes and whose
// visible and clip regions are rectangles: the pixel value is worked out once and written along each row. The same pixels as the
// per-pixel path below gives (that path is also the one for patterns, other modes, pixel patterns and regions of several rectangles).
static Boolean fill_solid_rows(struct QDPort *p, const Rect *area, const QDPattern *pat, short mode, RGBColor fg, RGBColor bg)
{
	Rect vis, clip, part;
	unsigned bytes = p->pixMap.pixelSize / 8;

	if (gPix || (mode & 3) != 0 || mode < kPatCopy || mode > kNotPatBic || p->pixMap.pixelSize < 8 || p->pixels == NULL)
		return false;
	for (int i = 1; i < 8; i++)
		if (pat->pat[i] != pat->pat[0])
			return false;
	if (pat->pat[0] != 0x00 && pat->pat[0] != 0xFF)
		return false;
	if (!region_as_rect(p->visRgn, &vis))
		return false;
	if (!region_as_rect(p->clipRgn, &clip))
		return false;
	if (!SectRect(area, &vis, &part) || !SectRect(&part, &clip, &part))
		return true; // nothing of the fill is visible
	Boolean bit = pat->pat[0] == 0xFF;
	if (mode & 4)
		bit = !bit;
	uint8_t pixel[4];
	store(p, pixel, 0, bit ? fg : bg);
	int shift;
	uint8_t *row = pixel_at(p, part.left, part.top, &shift);
	if (row == NULL)
		return true;
	size_t width = (size_t) (part.right - part.left);
	for (int y = part.top; y < part.bottom; y++, row += p->rowBytes) {
		uint8_t *at = row;
		if (bytes == 1)
			memset(at, pixel[0], width);
		else
			for (size_t x = 0; x < width; x++, at += bytes)
				memcpy(at, pixel, bytes);
	}
	return true;
}

static void fill_rect_pixels(struct QDPort *p, const Rect *r, const QDPattern *pat, short mode, RGBColor fg, RGBColor bg)
{
	Rect area;
	if (r == NULL || !SectRect(r, &p->pixMap.bounds, &area))
		return;
	QDPortTakeScreenWrites(p, &area);
	if (fill_solid_rows(p, &area, pat, mode, fg, bg))
		return;
	for (int y = area.top; y < area.bottom; y++)
		for (int x = area.left; x < area.right; x++)
			pattern_pixel(p, x, y, pat, mode, fg, bg);
}

static void fill_rect(struct QDPort *p, const Rect *r, const QDPattern *pat, short mode, RGBColor fg, RGBColor bg)
{
	Boolean portColors = !gPix && (mode & 3) != 2 && mode != hilite;
	QDScreenDrawingBegin();
	if (portColors)
		QDPortColorsBegin(p);
	fill_rect_pixels(p, r, pat, mode, fg, bg);
	QDPortColorsEnd();
	QDScreenDrawingEnd();
}

// Drawing with the pen, the background or the fill pixel pattern of the port when it has one
static void pen_fill_rect(struct QDPort *p, const Rect *r) { gPix = p->penPix; fill_rect(p, r, &p->penPat, PENMODE(p), p->fgColor, p->bkColor); gPix = NULL; }
static void back_fill_rect(struct QDPort *p, const Rect *r) { gPix = p->bkPix; fill_rect(p, r, &p->bkPat, kPatCopy, p->fgColor, p->bkColor); gPix = NULL; }
static void fill_fill_rect(struct QDPort *p, const Rect *r) { gPix = p->fillPix; fill_rect(p, r, &p->fillPat, kPatCopy, p->fgColor, p->bkColor); gPix = NULL; }

// ---------------------------------------------------------------- pen and colors

void PenNormal(void)
{
	struct QDPort *p = current();
	if (!p) return;
	p->penSize.h = p->penSize.v = 1;
	p->penMode = kPatCopy;
	p->penPat = kBlack;
	QDPixPatRelease(&p->penPix, &p->penPixOwned);
}

void PenSize(short width, short height)
{
	struct QDPort *p = current();
	if (!p) return;
	p->penSize.h = width;
	p->penSize.v = height;
}

void PenMode(short mode)
{
	struct QDPort *p = current();
	if (!p) return;
	// The mode is kept as given (GetPortPenMode returns it); drawing uses the pattern mode that a source mode selects.
	p->penMode = mode;
}

void PenPat(const QDPattern *pat)
{
	struct QDPort *p = current();
	if (p && pat) { p->penPat = *pat; QDPixPatRelease(&p->penPix, &p->penPixOwned); QDRecordPenPat(p, pat); }
}

void BackPat(const QDPattern *pat)
{
	struct QDPort *p = current();
	if (p && pat) { p->bkPat = *pat; QDPixPatRelease(&p->bkPix, &p->bkPixOwned); }   // BkPat is not recorded in a picture
}

void HidePen(void) { struct QDPort *p = current(); if (p) p->penVis--; }
void ShowPen(void) { struct QDPort *p = current(); if (p) p->penVis++; }

void GetPen(Point *pt) { struct QDPort *p = current(); if (p && pt) *pt = p->penLoc; }

void GetPenState(PenState *s)
{
	struct QDPort *p = current();
	if (!p || !s) return;
	s->pnLoc = p->penLoc; s->pnSize = p->penSize; s->pnMode = p->penMode; s->pnPat = p->penPat;
}

void SetPenState(const PenState *s)
{
	struct QDPort *p = current();
	if (!p || !s) return;
	p->penLoc = s->pnLoc; p->penSize = s->pnSize; p->penMode = s->pnMode; p->penPat = s->pnPat;
	QDPixPatRelease(&p->penPix, &p->penPixOwned);
}

void RGBForeColor(const RGBColor *c) {
	struct QDPort *p = current();
	if (p && c) { p->fgColor = QDMatchRGBColor(*c); QDPortUpdateColorIndex(p, true); QDRecordColor(p, true, c); }
}

void RGBBackColor(const RGBColor *c) {
	struct QDPort *p = current();
	if (p && c) { p->bkColor = QDMatchRGBColor(*c); QDPortUpdateColorIndex(p, false); QDRecordColor(p, false, c); }
}

void GetForeColor(RGBColor *c) { struct QDPort *p = current(); if (p && c) *c = p->fgColor; }
void GetBackColor(RGBColor *c) { struct QDPort *p = current(); if (p && c) *c = p->bkColor; }

// The eight classic colors (Imaging With QuickDraw, 4-61).
static RGBColor classic(long color)
{
	switch (color) {
		case 30: return kRGBWhite;                                  // whiteColor
		case 69: return (RGBColor) {0xFC00, 0xF37D, 0x052F};       // yellowColor
		case 137: return (RGBColor) {0xF2D7, 0x0856, 0x84EC};      // magentaColor
		case 205: return (RGBColor) {0xDD6B, 0x08C2, 0x06A2};      // redColor
		case 273: return (RGBColor) {0x0241, 0xAB54, 0xEAFF};      // cyanColor
		case 341: return (RGBColor) {0x0000, 0x8000, 0x11B0};      // greenColor
		case 409: return (RGBColor) {0x0000, 0x0000, 0xD400};      // blueColor
		default: return kRGBBlack;                                  // blackColor (33)
	}
}

// The color that ForeColor and BackColor give a port: on a black-and-white (1-bit) port every color of the eight other than white is
// black (Imaging With QuickDraw, "ForeColor": all nonwhite colors appear as black on black-and-white screens), including the light
// ones (yellow) that the nearest of black and white would make white.
static RGBColor classic_for(const struct QDPort *p, long color)
{
	if (p->pixMap.pixelSize == 1) {
		if (p->colorBitSelected)
			return ((UInt32) color & (1u << p->colrBit)) ? kRGBBlack : kRGBWhite;
		if (color != 30)
			return kRGBBlack;
	}
	return classic(color);
}

// A basic graphics port keeps one of the eight color numbers where a color port keeps a pixel value (Imaging With QuickDraw,
// "The GrafPort Record" and "The CGrafPort Record").
static Boolean basic_port(const struct QDPort *p)
{
	return p->colorNumbers || p->grafPortLayout || !QDPortIsColor(p);
}

// The number of the one of the eight colors that is nearest to c
static long nearest_classic_color(RGBColor c)
{
	static const long colors[] = { 33, 30, 69, 137, 205, 273, 341, 409 };
	long best = 33;
	uint64_t least = UINT64_MAX;
	for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
		RGBColor k = classic(colors[i]);
		int64_t r = (int64_t) c.red - k.red, g = (int64_t) c.green - k.green, b = (int64_t) c.blue - k.blue;
		uint64_t distance = (uint64_t) (r * r + g * g + b * b);
		if (distance < least) { least = distance; best = colors[i]; }
	}
	return best;
}

// The pixel value of a color in the pixels of the port, as drawing stores it (store)
static long pixel_value(const struct QDPort *p, RGBColor c)
{
	short depth = p->pixMap.pixelSize;
	if (depth <= 8) {
		unsigned mask = (1u << depth) - 1;
		if (p->pixMap.pmTable && *p->pixMap.pmTable)
			return ctab_nearest(p->pixMap.pmTable, c) & mask;
		return depth < 8 ? gray_index(c, mask) : 0xFF - (luminance(c) >> 8);
	}
	if (depth == 16)
		return ((c.red >> 11) << 10) | ((c.green >> 11) << 5) | (c.blue >> 11);
	return ((long) (c.red >> 8) << 16) | ((c.green >> 8) << 8) | (c.blue >> 8);
}

void ColorBit(short whichBit)
{
	struct QDPort *p = current();
	if (!p || whichBit < 0 || whichBit >= 32)
		return;
	p->colrBit = whichBit;
	p->colorBitSelected = true;
	if (basic_port(p) && p->pixMap.pixelSize == 1) {
		p->fgColor = classic_for(p, p->fgColorIndex);
		p->bkColor = classic_for(p, p->bkColorIndex);
	}
	QDCallerPortsPublish();
}

void GrafDevice(short device)
{
	struct QDPort *p = current();
	if (p) {
		p->portDevice = device;
		QDCallerPortsPublish();
	}
}

void QDSetPatternOrigin(Point origin)
{
	struct QDPort *p = current();
	if (p)
		p->patternOrigin = origin;
}

void QDGetPatternOrigin(Point *origin)
{
	struct QDPort *p = current();
	if (p && origin)
		*origin = p->patternOrigin;
}

void QDPortUpdateColorIndex(struct QDPort *p, Boolean fore)
{
	RGBColor c = fore ? p->fgColor : p->bkColor;
	long value = basic_port(p) ? nearest_classic_color(c) : pixel_value(p, c);
	if (fore)
		p->fgColorIndex = p->fgMapped = value;
	else
		p->bkColorIndex = p->bkMapped = value;
}

// Color QuickDraw draws with the pixel values in the port's fgColor and bkColor fields; the RGB colors beside them are the
// ones asked for (Inside Macintosh: Imaging With QuickDraw, "Color QuickDraw": RGBForeColor places the closest match in
// fgColor, and that is the color used). A value there other than the one found for the RGB color was put there since, by the
// program or for a palette entry, and is drawn as it is. Test: tests/src/qd_port_pixel_value.c
void QDPortColorsBegin(struct QDPort *p)
{
	if (basic_port(p) || p->pixMap.pixelSize > 8 || (p->fgColorIndex == p->fgMapped && p->bkColorIndex == p->bkMapped))
		return;
	gPortPixels.port = p;
	gPortPixels.fg = p->fgColor;
	gPortPixels.bg = p->bkColor;
	gPortPixels.fgValue = p->fgColorIndex != p->fgMapped ? p->fgColorIndex : -1;
	gPortPixels.bkValue = p->bkColorIndex != p->bkMapped ? p->bkColorIndex : -1;
}

void QDPortColorsEnd(void)
{
	gPortPixels.port = NULL;
}

// An explicit or animated entry is drawn with its own number as the index, whatever colors the table holds at the moment
// (Advanced Color Imaging, "Palette Manager").
void QDPortUsePaletteIndex(Boolean fore, short entry)
{
	struct QDPort *p = current();
	if (!p || basic_port(p) || p->pixMap.pixelSize > 8)
		return;
	long value = entry & ((1 << p->pixMap.pixelSize) - 1);
	if (fore)
		p->fgColorIndex = value;
	else
		p->bkColorIndex = value;
}

// A basic port keeps the number the program gave.
static void set_classic_color(struct QDPort *p, Boolean fore, long color)
{
	RGBColor c = classic_for(p, color);
	if (fore)
		p->fgColor = c;
	else
		p->bkColor = c;
	QDPortUpdateColorIndex(p, fore);
	if (basic_port(p)) {
		if (fore)
			p->fgColorIndex = color;
		else
			p->bkColorIndex = color;
	}
	QDRecordColor(p, fore, &c);
}

void ForeColor(long color) { struct QDPort *p = current(); if (p) set_classic_color(p, true, color); }
void BackColor(long color) { struct QDPort *p = current(); if (p) set_classic_color(p, false, color); }

// ---------------------------------------------------------------- text state

void TextFont(short font) { struct QDPort *p = current(); if (p) p->txFont = font; }
void TextSize(short size) { struct QDPort *p = current(); if (p) p->txSize = size; }
void TextMode(short mode) { struct QDPort *p = current(); if (p) p->txMode = mode; }
void TextFace(StyleParameter face) { struct QDPort *p = current(); if (p) p->txFace = (Style) face; }
short GetPortTextFont(CGrafPtr port) { struct QDPort *p = PORT_FROM(port); return QDPortIsLive(p) ? p->txFont : 0; }
short GetPortTextSize(CGrafPtr port) { struct QDPort *p = PORT_FROM(port); return QDPortIsLive(p) ? p->txSize : 0; }
short GetPortTextMode(CGrafPtr port) { struct QDPort *p = PORT_FROM(port); return QDPortIsLive(p) ? p->txMode : 0; }
Style GetPortTextFace(CGrafPtr port) { struct QDPort *p = PORT_FROM(port); return QDPortIsLive(p) ? p->txFace : 0; }

// ---------------------------------------------------------------- clip region

void ClipRect(const Rect *r)
{
	struct QDPort *p = current();
	if (!p || !r) return;
	if (p->clipRgn == NULL)
		p->clipRgn = NewRgn();
	RectRgn(p->clipRgn, r);
}

void QDPortSetClip(struct QDPort *p, RgnHandle rgn)
{
	if (p->clipRgn == NULL)
		p->clipRgn = NewRgn();
	CopyRgn(rgn, p->clipRgn);
}

void SetClip(RgnHandle rgn)
{
	struct QDPort *p = current();
	if (!p || !rgn) return;
	QDPortSetClip(p, rgn);
}

void GetClip(RgnHandle rgn)
{
	struct QDPort *p = current();
	if (!p || !rgn) return;
	if (p->clipRgn)
		CopyRgn(p->clipRgn, rgn);
	else
		SetRectRgn(rgn, -32767, -32767, 32767, 32767);
}

// ---------------------------------------------------------------- shapes

// ---------------------------------------------------------------- drawing through the port's procedures
//
// Rectangles, regions and lines are drawn through the bottleneck procedures of the port (SetPortGrafProcs): a procedure
// that the port has replaces the standard drawing of its kind, and the standard drawing is what StdRect, StdRgn and
// StdLine do (a replacement calls them to draw). A graphics verb (frame, paint, erase, invert, fill) says what is to
// be done. Reference: Inside Macintosh: Imaging With QuickDraw, "Customizing QuickDraw Operations".

typedef void (*RectProc)(SInt8 verb, const Rect *r);
typedef void (*RgnProc)(SInt8 verb, RgnHandle rgn);
typedef void (*LineProc)(Point newPt);
// the first fields of the procedure record (CQDProcs, in the order of the Quickdraw reference)
struct ProcTable { void *textProc; LineProc lineProc; RectProc rectProc; void *rRectProc; void *ovalProc; void *arcProc; void *polyProc;
	RgnProc rgnProc; };

enum { kVerbFrame = 0, kVerbPaint = 1, kVerbErase = 2, kVerbInvert = 3, kVerbFill = 4 };

static void std_rect(struct QDPort *p, int verb, const Rect *r)
{
	// QUIRK: while a region is being defined only the frame calls contribute an outline; paint, erase, invert and fill
	// neither contribute nor draw. Observed black-box on Mac OS X 10.14.4 (i386, tier 2).
	// Test: tests/src/qd_region_define.c (quirk_only_frames_define_regions)
	if (p->rgnSave) { if (verb == kVerbFrame) QDRgnDefRect(p, r); return; }
	if (QDStdDrawingHidden(p)) return;
	switch (verb) {
		case kVerbFrame: {
			// The frame lies inside the rectangle, pen width on the sides and pen height on top and bottom.
			if (!r || r->right <= r->left || r->bottom <= r->top) return;
			short pw = p->penSize.h, ph = p->penSize.v;
			if (pw <= 0 || ph <= 0) return;
			if (r->right - r->left <= 2 * pw || r->bottom - r->top <= 2 * ph) {
				pen_fill_rect(p, r);
				return;
			}
			Rect side;
			SetRect(&side, r->left, r->top, r->right, r->top + ph); pen_fill_rect(p, &side);
			SetRect(&side, r->left, r->bottom - ph, r->right, r->bottom); pen_fill_rect(p, &side);
			SetRect(&side, r->left, r->top + ph, r->left + pw, r->bottom - ph); pen_fill_rect(p, &side);
			SetRect(&side, r->right - pw, r->top + ph, r->right, r->bottom - ph); pen_fill_rect(p, &side);
			break;
		}
		case kVerbPaint: pen_fill_rect(p, r); break;
		case kVerbErase: back_fill_rect(p, r); break;
		case kVerbInvert: fill_rect(p, r, &kBlack, kPatXor, p->fgColor, p->bkColor); break;
		case kVerbFill: fill_fill_rect(p, r); break;
	}
}

static void rect_entry(int verb, const Rect *r, const QDPattern *pat)
{
	struct QDPort *p = current();
	if (!p) return;
	if (verb == kVerbFill && !pat) return;
	QDRecordRect(p, 0x30u + (unsigned) verb, r, pat);
	if (pat) { p->fillPat = *pat; QDPixPatRelease(&p->fillPix, NULL); }
	struct ProcTable *procs = p->grafProcs;
	if (procs && procs->rectProc) { procs->rectProc((SInt8) verb, r); return; }
	std_rect(p, verb, r);
}

void StdRect(SInt8 verb, const Rect *r) { struct QDPort *p = current(); if (p) std_rect(p, verb, r); }

void PaintRect(const Rect *r) { rect_entry(kVerbPaint, r, NULL); }
void EraseRect(const Rect *r) { rect_entry(kVerbErase, r, NULL); }
void InvertRect(const Rect *r) { rect_entry(kVerbInvert, r, NULL); }
void FillRect(const Rect *r, const QDPattern *pat) { rect_entry(kVerbFill, r, pat); }
void FrameRect(const Rect *r) { rect_entry(kVerbFrame, r, NULL); }

void MoveTo(short h, short v) { struct QDPort *p = current(); if (p) { if (p->rgnSave) QDRgnDefMove(p); p->penLoc.h = h; p->penLoc.v = v; } }
void Move(short dh, short dv) { struct QDPort *p = current(); if (p) { if (p->rgnSave) QDRgnDefMove(p); p->penLoc.h += dh; p->penLoc.v += dv; } }

// The first and the last pixel on each row of a line that goes down from (x0, y0). False without memory.
static Boolean line_rows(int x0, int y0, int x1, int y1, int *left, int *right)
{
	int dx = x1 - x0, dy = y1 - y0, ax = abs(dx);
	Boolean steep = dy > ax;
	int major = steep ? dy : ax, minor = steep ? ax : dy;
	int stackOffsets[256];
	int *offsets = major < 256 ? stackOffsets : malloc((size_t) (major + 1) * sizeof(int));
	if (!offsets)
		return false;
	// The line is worked out from its end with the smaller minor coordinate.
	QDLineMinorOffsets(major, minor, steep, steep ? dx >= 0 : dx > 0, offsets);
	for (int row = 0; row <= dy; row++) {
		left[row] = INT_MAX;
		right[row] = INT_MIN;
	}
	for (int i = 0; i <= major; i++) {
		int row = steep ? (dx >= 0 ? i : dy - i) : offsets[i];
		int x = steep ? (dx >= 0 ? x0 : x1) + offsets[i] : x0 + (dx > 0 ? i : -i);
		if (x < left[row])
			left[row] = x;
		if (x > right[row])
			right[row] = x;
	}
	if (offsets != stackOffsets)
		free(offsets);
	return true;
}

// A line covers every pixel that the pen touches on its way, and each of them is drawn once, however often the pen passes over it: a mode
// like patXor shows the difference (observed on Mac OS X 10.14.4, i386; test: tests/src/qd_line_pen_modes.c). The pen
// rectangle hangs below and to the right of each pixel of the line (which pixels: QDLines.c). These go one step at a time on both axes
// and never turn back, so the area has one run of pixels on each row, which is what is painted.
static void draw_line(struct QDPort *p, int x0, int y0, int x1, int y1)
{
	if (y1 < y0) {
		int t = x0; x0 = x1; x1 = t;
		t = y0; y0 = y1; y1 = t;
	}
	int lineRows = y1 - y0 + 1, penWidth = p->penSize.h, penHeight = p->penSize.v;
	int stackEdges[512];
	int *left = lineRows <= 256 ? stackEdges : malloc((size_t) lineRows * 2 * sizeof(int)), *right = left + lineRows;
	if (!left)
		return;
	if (line_rows(x0, y0, x1, y1, left, right)) {
		Rect run = {0, 0, 0, 0};
		for (int row = 0; row < lineRows + penHeight - 1; row++) {
			// the rows of the line whose pen rectangles reach this one
			int first = row < penHeight ? 0 : row - penHeight + 1, last = row < lineRows ? row : lineRows - 1;
			int runLeft = left[first] < left[last] ? left[first] : left[last];
			int runRight = (right[first] > right[last] ? right[first] : right[last]) + penWidth;
			short top = (short) (y0 + row);
			if (run.bottom == top && run.left == (short) runLeft && run.right == (short) runRight && row > 0) {
				run.bottom++;
				continue;
			}
			if (row > 0)
				pen_fill_rect(p, &run);
			SetRect(&run, (short) runLeft, top, (short) runRight, (short) (top + 1));
		}
		pen_fill_rect(p, &run);
	}
	if (left != stackEdges)
		free(left);
}

static void std_line_pixels(struct QDPort *p, short h, short v)
{
	int x0 = p->penLoc.h, y0 = p->penLoc.v, x1 = h, y1 = v;
	p->penLoc.h = h;
	p->penLoc.v = v;
	Point from = {(short) y0, (short) x0}, to = {v, h};
	if (p->polySave)
		QDPolyDefLine(p, from, to);
	if (p->rgnSave) {
		QDRgnDefLine(p, from, to);
		return;
	}
	if (QDStdDrawingHidden(p) || p->penSize.h <= 0 || p->penSize.v <= 0) return;
	{
		Rect box = { (short) ((y0 < y1 ? y0 : y1) - p->penSize.v), (short) ((x0 < x1 ? x0 : x1) - p->penSize.h),
			(short) ((y0 < y1 ? y1 : y0) + 2 * p->penSize.v), (short) ((x0 < x1 ? x1 : x0) + 2 * p->penSize.h) };
		QDPortTakeScreenWrites(p, &box);
	}
	draw_line(p, x0, y0, x1, y1);
}

static void std_line(struct QDPort *p, short h, short v)
{
	QDScreenDrawingBegin();
	std_line_pixels(p, h, v);
	QDScreenDrawingEnd();
}

void StdLine(Point newPt) { struct QDPort *p = current(); if (p) std_line(p, newPt.h, newPt.v); }

void LineTo(short h, short v)
{
	struct QDPort *p = current();
	if (!p) return;
	{ Point from = {p->penLoc.v, p->penLoc.h}, to = {v, h}; QDRecordLine(p, from, to); }
	struct ProcTable *procs = p->grafProcs;
	if (procs && procs->lineProc) { Point to = {v, h}; procs->lineProc(to); return; }
	std_line(p, h, v);
}

void Line(short dh, short dv) { struct QDPort *p = current(); if (p) LineTo(p->penLoc.h + dh, p->penLoc.v + dv); }

// Fills the area of the region with the pattern, in the given transfer mode.
static void fill_region(struct QDPort *p, RgnHandle rgn, const QDPattern *pat, short mode, RGBColor fg, RGBColor bg)
{
	Rect b, area;
	GetRegionBounds(rgn, &b);
	if (!SectRect(&b, &p->pixMap.bounds, &area)) return;
	if (!gPix && (mode & 3) != 2 && mode != hilite)
		QDPortColorsBegin(p);
	for (int y = area.top; y < area.bottom; y++)
		for (int x = area.left; x < area.right; x++) {
			Point pt = {(short) y, (short) x};
			if (PtInRgn(pt, rgn))
				pattern_pixel(p, x, y, pat, mode, fg, bg);
		}
	QDPortColorsEnd();
}

static void pen_fill_region(struct QDPort *p, RgnHandle rgn) { gPix = p->penPix; fill_region(p, rgn, &p->penPat, PENMODE(p), p->fgColor, p->bkColor); gPix = NULL; }
static void back_fill_region(struct QDPort *p, RgnHandle rgn) { gPix = p->bkPix; fill_region(p, rgn, &p->bkPat, kPatCopy, p->fgColor, p->bkColor); gPix = NULL; }
static void fill_fill_region(struct QDPort *p, RgnHandle rgn) { gPix = p->fillPix; fill_region(p, rgn, &p->fillPat, kPatCopy, p->fgColor, p->bkColor); gPix = NULL; }

static void std_rgn_pixels(struct QDPort *p, int verb, RgnHandle rgn)
{
	if (!rgn) return;
	if (p->rgnSave) { if (verb == kVerbFrame) QDRgnDefRgn(p, rgn); return; }
	if (QDStdDrawingHidden(p)) return;
	if (*rgn != NULL) {
		Rect box = (*rgn)->rgnBBox;

		InsetRect(&box, (short) -p->penSize.h, (short) -p->penSize.v);
		QDPortTakeScreenWrites(p, &box);
	}
	switch (verb) {
		case kVerbFrame: {
			// The outline of the region is drawn with the pen inside the region: what is left of the region when it is
			// inset by the pen size.
			if (p->penSize.h <= 0 || p->penSize.v <= 0) return;
			RgnHandle inner = NewRgn(), edge = NewRgn();
			if (!inner || !edge) {
				if (inner) DisposeRgn(inner);
				if (edge) DisposeRgn(edge);
				gQDError = cNoMemErr;
				return;
			}
			CopyRgn(rgn, inner);
			InsetRgn(inner, p->penSize.h, p->penSize.v);
			DiffRgn(rgn, inner, edge);
			pen_fill_region(p, edge);
			DisposeRgn(inner);
			DisposeRgn(edge);
			break;
		}
		case kVerbPaint: pen_fill_region(p, rgn); break;
		case kVerbErase: back_fill_region(p, rgn); break;
		case kVerbInvert: fill_region(p, rgn, &kBlack, kPatXor, p->fgColor, p->bkColor); break;
		case kVerbFill: fill_fill_region(p, rgn); break;
	}
}

static void std_rgn(struct QDPort *p, int verb, RgnHandle rgn)
{
	QDScreenDrawingBegin();
	std_rgn_pixels(p, verb, rgn);
	QDScreenDrawingEnd();
}

static void rgn_entry(int verb, RgnHandle rgn, const QDPattern *pat)
{
	struct QDPort *p = current();
	if (!p || !rgn) return;
	if (verb == kVerbFill && !pat) return;
	if (pat) { p->fillPat = *pat; QDPixPatRelease(&p->fillPix, NULL); }
	struct ProcTable *procs = p->grafProcs;
	if (procs && procs->rgnProc) { procs->rgnProc((SInt8) verb, rgn); return; }
	std_rgn(p, verb, rgn);
}

void StdRgn(SInt8 verb, RgnHandle rgn) { struct QDPort *p = current(); if (p) std_rgn(p, verb, rgn); }

void FillRgn(RgnHandle rgn, const QDPattern *pat) { rgn_entry(kVerbFill, rgn, pat); }

// FillCRect and FillCRgn draw with a pixel pattern in pattern copy mode whatever the pen mode is (observed on Mac OS X
// 10.14.4, tier 2, probe pp1.c, test qd_pixel_patterns); the pattern is kept as the fill pixel pattern of the port.
static Boolean take_fill_pix(struct QDPort *p, QDPixPatHandle pp)
{
	QDPixPatHandle c = QDPixPatClone(pp);
	if (!c) { gQDError = cNoMemErr; return false; }
	QDPixPatRelease(&p->fillPix, NULL);
	p->fillPix = c;
	return true;
}

void FillCRect(const Rect *r, QDPixPatHandle pp)
{
	struct QDPort *p = current();
	if (!p || !r || !pp || !*pp || !take_fill_pix(p, pp)) return;
	struct ProcTable *procs = p->grafProcs;
	if (procs && procs->rectProc) { procs->rectProc(kVerbFill, r); return; }
	std_rect(p, kVerbFill, r);
}

void FillCRgn(RgnHandle rgn, QDPixPatHandle pp)
{
	struct QDPort *p = current();
	if (!p || !rgn || !pp || !*pp || !take_fill_pix(p, pp)) return;
	struct ProcTable *procs = p->grafProcs;
	if (procs && procs->rgnProc) { procs->rgnProc(kVerbFill, rgn); return; }
	std_rgn(p, kVerbFill, rgn);
}
void PaintRgn(RgnHandle rgn) { rgn_entry(kVerbPaint, rgn, NULL); }
void EraseRgn(RgnHandle rgn) { rgn_entry(kVerbErase, rgn, NULL); }
void InvertRgn(RgnHandle rgn) { rgn_entry(kVerbInvert, rgn, NULL); }
void FrameRgn(RgnHandle rgn) { rgn_entry(kVerbFrame, rgn, NULL); }

// Moves the bits of r by (dh, dv) inside r; the uncovered part is erased and returned.
// QUIRK: the bits are moved with CopyBits (so by the bits procedure of the port) and the uncovered part is erased with EraseRgn (the
// region procedure, verb erase): a bits procedure and a region procedure of the application are called once each. Observed black-box
// on Mac OS X 10.14.4 (i386, tier 2) with counting procedures. Test: tests/src/qd_std_procs.c (ScrollRect). With a hidden pen nothing
// changes (QDStdDrawingHidden).
static void scroll_rect(const Rect *r, short dh, short dv, RgnHandle updateRgn)
{
	struct QDPort *p = current();
	if (updateRgn) SetEmptyRgn(updateRgn);
	if (!p || !r) return;
	Rect area;
	if (!SectRect(r, &p->pixMap.bounds, &area)) return;
	QDPortTakeScreenWrites(p, &area);
	// What is scrolled is the rectangle inside the visible and the clip region (Inside Macintosh: Imaging With QuickDraw, "ScrollRect"): no
	// pixel from outside that area comes in, and the part of the area that none of its own pixels moves to is erased.
	RgnHandle all = NewRgn(), moved = NewRgn(), own = updateRgn ? NULL : NewRgn();
	RgnHandle uncovered = updateRgn ? updateRgn : own;
	if (!all || !moved || !uncovered) {
		gQDError = cNoMemErr;
	} else {
		RectRgn(all, &area);
		SectRgn(all, p->visRgn, all);
		SectRgn(all, p->clipRgn, all);
		CopyRgn(all, moved);
		OffsetRgn(moved, dh, dv);
		SectRgn(all, moved, moved);
		if (!EmptyRgn(moved)) {
			Rect to, from;
			GetRegionBounds(moved, &to);
			from = to;
			OffsetRect(&from, (short) -dh, (short) -dv);
			CopyBits((const BitMap *) &p->pixMap, (const BitMap *) &p->pixMap, &from, &to, 0, moved);
		}
		DiffRgn(all, moved, uncovered);
		EraseRgn(uncovered);
	}
	if (all) DisposeRgn(all);
	if (moved) DisposeRgn(moved);
	if (own) DisposeRgn(own);
}

void ScrollRect(const Rect *r, short dh, short dv, RgnHandle updateRgn)
{
	QDScreenDrawingBegin();
	scroll_rect(r, dh, dv, updateRgn);
	QDScreenDrawingEnd();
}

// A pixel of the drawing that goes through no Quartz context (text in a map of fewer than 16 bits): stored if the clip lets it.
void QDPortPlot(struct QDPort *p, int x, int y, RGBColor c)
{
	int shift;
	uint8_t *a = pixel_at(p, x, y, &shift);
	if (a && clipped_in(p, x, y))
		store(p, a, shift, c);
}

// The pixels of a rectangle that the clip lets through, or with a mask those of them whose byte in it is 128 or more, all in one
// color: what QDPortPlot does pixel by pixel, with the clip and the pixel value of the color worked out once. The mask's byte of
// the pixel at column i and row j is mask[j * rowStride + i * pixelStride]. A region is asked about each pixel only when it is
// not a rectangle.
void QDPortPlotArea(struct QDPort *p, int left, int top, int width, int height, const uint8_t *mask, int pixelStride,
		int rowStride, RGBColor c)
{
	const Rect *b = &p->pixMap.bounds;
	int x0 = left > b->left ? left : b->left, x1 = left + width < b->right ? left + width : b->right;
	int y0 = top > b->top ? top : b->top, y1 = top + height < b->bottom ? top + height : b->bottom;
	RgnHandle regions[2] = { p->visRgn, p->clipRgn };
	RgnHandle shaped[2] = { NULL, NULL };
	for (int i = 0; i < 2; i++) {
		if (!regions[i])
			continue;
		Rect r;
		GetRegionBounds(regions[i], &r);
		if (!IsRegionRectangular(regions[i]))
			shaped[i] = regions[i];
		if (r.left > x0) x0 = r.left;
		if (r.right < x1) x1 = r.right;
		if (r.top > y0) y0 = r.top;
		if (r.bottom < y1) y1 = r.bottom;
	}
	p->changed = true;
	if (x0 >= x1 || y0 >= y1)
		return;
	int depth = p->pixMap.pixelSize, bytes = depth < 8 ? 1 : depth / 8;
	uint8_t value[4] = { 0, 0, 0, 0 };
	store(p, value, 0, c);
	unsigned bits = depth < 8 ? (1u << depth) - 1 : 0;
	for (int y = y0; y < y1; y++) {
		for (int x = x0; x < x1; x++) {
			if (mask && mask[(y - top) * rowStride + (x - left) * pixelStride] < 128)
				continue;
			Point pt = { (short) y, (short) x };
			if ((shaped[0] && !PtInRgn(pt, shaped[0])) || (shaped[1] && !PtInRgn(pt, shaped[1])))
				continue;
			int shift;
			uint8_t *a = pixel_at(p, x, y, &shift);
			if (!a)
				continue;
			if (depth < 8)
				*a = (uint8_t) ((*a & ~(bits << shift)) | ((value[0] & bits) << shift));
			else
				memcpy(a, value, (size_t) bytes);
		}
	}
}

void QDPortInvert(struct QDPort *p, int x, int y)
{
	int shift;
	uint8_t *a = pixel_at(p, x, y, &shift);
	if (a && clipped_in(p, x, y)) {
		RGBColor c = load(p, a, shift);
		c.red = (UInt16) ~c.red; c.green = (UInt16) ~c.green; c.blue = (UInt16) ~c.blue;
		store(p, a, shift, c);
	}
}

// ---------------------------------------------------------------- pixels and color conversion

void GetCPixel(short h, short v, RGBColor *c)
{
	struct QDPort *p = current();
	if (!p || !c) return;
	int shift;
	// (a pixel the program wrote into the screen's memory there is the window's: QDPortTakeScreenWrites)
	Rect pixel = { v, h, (short) (v + 1), (short) (h + 1) };
	QDPortTakeScreenWrites(p, &pixel);
	uint8_t *a = pixel_at(p, h, v, &shift);
	// A point outside the pixels leaves the color as the caller had it (observed black-box on Mac OS X 10.14.4).
	if (a)
		*c = load(p, a, shift);
}

// GetPixel: whether the pixel is black. The pixel is black when its color is nearer to black than to white (the luminance of
// its RGB color is below half), which for a black and white pixel map is its bit and for deeper maps the plain reading of the question.
// A point outside the pixels is not black. Reference: Inside Macintosh volume I, QuickDraw (GetPixel).
Boolean GetPixel(short h, short v)
{
	RGBColor c = { 0xFFFF, 0xFFFF, 0xFFFF };
	GetCPixel(h, v, &c);
	return luminance(c) < 0x8000;
}

static void set_c_pixel(short h, short v, const RGBColor *c)
{
	struct QDPort *p = current();
	if (!p || !c) return;
	int shift;
	Rect pixel = { v, h, (short) (v + 1), (short) (h + 1) };
	QDPortTakeScreenWrites(p, &pixel);
	uint8_t *a = pixel_at(p, h, v, &shift);
	if (a && clipped_in(p, h, v)) store(p, a, shift, *c);
}

void SetCPixel(short h, short v, const RGBColor *c)
{
	QDScreenDrawingBegin();
	set_c_pixel(h, v, c);
	QDScreenDrawingEnd();
}

// ---------------------------------------------------------------- globals

QDPattern *GetQDGlobalsBlack(QDPattern *pat) { if (pat) *pat = kBlack; return pat; }
QDPattern *GetQDGlobalsWhite(QDPattern *pat) { if (pat) *pat = kWhite; return pat; }
QDPattern *GetQDGlobalsGray(QDPattern *pat) { if (pat) *pat = kGray; return pat; }
QDPattern *GetQDGlobalsLightGray(QDPattern *pat) { if (pat) *pat = kLtGray; return pat; }
QDPattern *GetQDGlobalsDarkGray(QDPattern *pat) { if (pat) *pat = kDkGray; return pat; }

// The standard arrow cursor ('CURS' 0 data, hot spot at 1,1).
static struct Cursor gArrow = {
		{0x0000, 0x4000, 0x6000, 0x7000, 0x7800, 0x7C00, 0x7E00, 0x7F00,
		 0x7F80, 0x7C00, 0x6C00, 0x4600, 0x0600, 0x0300, 0x0300, 0x0000},
		{(SInt16) 0xC000, (SInt16) 0xE000, (SInt16) 0xF000, (SInt16) 0xF800, (SInt16) 0xFC00, (SInt16) 0xFE00, (SInt16) 0xFF00, (SInt16) 0xFF80,
		 (SInt16) 0xFFC0, (SInt16) 0xFFE0, (SInt16) 0xFE00, (SInt16) 0xEF00, (SInt16) 0xCF00, (SInt16) 0x8780, 0x0780, 0x0380},
		{1, 1}};

struct Cursor *GetQDGlobalsArrow(struct Cursor *arrow)
{
	if (arrow) *arrow = gArrow;
	return arrow;
}

void SetQDGlobalsArrow(const Cursor *arrow)
{
	if (arrow)
		gArrow = *arrow;
}

// The screen as the BitMap of classic QuickDraw, qd.screenBits: its bounds, and when the main device has pixels in memory (a
// program of the era of direct screen access, see SetDepth) also the base address and row size of those pixels, at the depth that
// the main device has: the BitMap is the one of the entire main screen (Imaging With QuickDraw, "The BitMap Record") and so says
// where the main device's pixels are and how long a row is. A BitMap cannot say the depth: a CopyBits into a BitMap that has the
// main device's base address and row size of a deeper screen writes into those pixels (see surf_open). Otherwise there is no
// addressable screen memory (baseAddr is NULL, rowBytes 0).
BitMap *GetQDGlobalsScreenBits(BitMap *bits)
{
	if (!bits) return NULL;
	CGRect r = CGDisplayBounds(CGMainDisplayID());
	memset(bits, 0, sizeof(*bits));
	SetRect(&bits->bounds, 0, 0, (short) r.size.width, (short) r.size.height);
	GDHandle main = GetMainDevice();
	if (main && *main && (*main)->gdPMap && *(*main)->gdPMap) {
		const PixMap *pm = *(*main)->gdPMap;
		if (pm->baseAddr != NULL) {
			bits->baseAddr = pm->baseAddr;
			bits->rowBytes = (short) (pm->rowBytes & 0x3FFF);
			bits->bounds = pm->bounds;
		}
	}
	return bits;
}

// ---------------------------------------------------------------- coordinates

void GlobalToLocal(Point *pt)
{
	struct QDPort *p = current();
	if (!p || !pt) return;
	pt->h -= p->globalOrigin.h - p->portRect.left;
	pt->v -= p->globalOrigin.v - p->portRect.top;
}

void LocalToGlobal(Point *pt)
{
	struct QDPort *p = current();
	if (!p || !pt) return;
	pt->h += p->globalOrigin.h - p->portRect.left;
	pt->v += p->globalOrigin.v - p->portRect.top;
}

// ---------------------------------------------------------------- GWorld state

const BitMap *GetPortBitMapForCopyBits(CGrafPtr port)
{
	struct QDPort *p = PORT_FROM(port);
	if (!p || !QDPortIsLive(p)) { gQDError = paramErr; return NULL; }
	p->exposed = true;
	return (const BitMap *) &p->pixMap;
}

// ---------------------------------------------------------------- CopyBits, CopyMask, CopyDeepMask

static Boolean copy_mode_supported(short mode)
{
	switch (mode & ~kDitherCopy) {
		case kSrcCopy: case kSrcOr: case kSrcXor: case kSrcBic: case kNotSrcCopy:
		case kNotSrcOr: case kNotSrcXor: case kNotSrcBic:
		case kTransparent: case kAddOver: case customXFer:
			return true;
		default:
			return false;
	}
}

static Boolean is_white(RGBColor c) { return c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF; }

// A source, destination or mask of a copy: the pixel map of a port, or a BitMap or PixMap of the caller (rowBytes
// with the high bit set marks a pixel map), described by a port record that is not in the registry.
struct Surf {
	struct QDPort *p;
	struct QDPort tmp;
	Boolean plain; // a BitMap: one bit per pixel, no color table
};

static Boolean surf_open(struct Surf *s, const BitMap *b)
{
	PixMap screen;

	s->plain = false;
	s->p = QDPortFromPixMap(b);
	if (s->p)
		return true;
	if (!b)
		return false;
	// The pixel map of a port that is not one of ours (a pixel map the program made)
	if (bits_is_pixmap_handle(b)) {
		PixMapHandle handle = (PixMapHandle) b->baseAddr;
		if (!*handle)
			return false;
		b = (const BitMap *) *handle;
	}
	// The BitMap of the main screen (qd.screenBits) of a screen that has more than one bit a pixel stands for the screen's pixel map: it
	// has no depth of its own, and the pixels that it names are those of the main device, at the device's depth and with its colors
	if (b->rowBytes >= 0 && _QDScreenPixMapOfBitMap(b, &screen))
		b = (const BitMap *) &screen;
	memset(&s->tmp, 0, sizeof(s->tmp));
	s->p = &s->tmp;
	if (b->rowBytes < 0) {
		const PixMap *pm = (const PixMap *) b;
		switch (pm->pixelSize) {
			case 1: case 2: case 4: case 8: case 16: case 32: break;
			default: return false;
		}
		s->tmp.pixMap = *pm;
		s->tmp.pixels = pm->baseAddr;
		s->tmp.rowBytes = (size_t) (pm->rowBytes & 0x3FFF);
	} else {
		s->plain = true;
		s->tmp.pixMap.baseAddr = b->baseAddr;
		s->tmp.pixMap.bounds = b->bounds;
		s->tmp.pixMap.pixelSize = 1;
		s->tmp.pixels = b->baseAddr;
		s->tmp.rowBytes = (size_t) (b->rowBytes & 0x3FFF);
	}
	s->tmp.length = s->tmp.rowBytes * (size_t) (s->tmp.pixMap.bounds.bottom - s->tmp.pixMap.bounds.top);
	return s->tmp.pixels != NULL && s->tmp.rowBytes > 0;
}

// The color of the pixel at x, y; false outside the map. The maps of fewer than 8 bits per pixel are indexed through the
// color table, or black and white (1 bit, one is black) or a gray ramp without one.
static Boolean surf_get(struct QDPort *p, int x, int y, RGBColor *c)
{
	int shift;
	uint8_t *a = pixel_at(p, x, y, &shift);
	if (!a)
		return false;
	*c = load(p, a, shift);
	return true;
}

static void surf_put(struct QDPort *p, int x, int y, RGBColor c)
{
	int shift;
	uint8_t *a = pixel_at(p, x, y, &shift);
	if (a)
		store(p, a, shift, c);
}

// The source pixels of one destination column or row of a copy that scales s pixels to d: the nearest one, and the box
// from..to that its color comes from. Made once per column and row: 64-bit divisions are slow on 32-bit PowerPC.
struct Step {
	int nearest, from, to;
};

static struct Step scale_step(int i, int s, int d, Boolean average)
{
	struct Step a;
	a.nearest = a.from = (int) ((int64_t) i * s / d);
	a.to = a.from + 1;
	if (average && s > d) {
		a.from = (int) ((2 * (int64_t) i * s + d) / (2 * d));
		a.to = (int) ((2 * ((int64_t) i + 1) * s + d) / (2 * d));
	}
	return a;
}

// The source color for a destination pixel of a copy that scales the source rectangle sw by sh to dw by dh. An axis
// that is enlarged takes the nearest source pixel. An axis that is shrunk averages the box of source pixels from
// round(x * sw / dw) to round((x + 1) * sw / dw), each channel on its own and rounding down, for sources of 16 and 32 bits
// per pixel.
// QUIRK: QuickDraw averages when it shrinks (documented only as "scaling"); 8 to 4, 8 to 2, 8 to 3 and 6 to 4 pixel
// shrinks and the one-axis shrinks were observed on Mac OS X 10.14.4 (tier 2), probe pc1.c. The indexed and one-bit
// sources were not probed and keep taking the nearest pixel. Test: tests/src/qd_copybits_shrink.c
static Boolean sample_source(struct QDPort *rs, const Rect *srcRect, const struct Step *col, const struct Step *row, RGBColor *c)
{
	int x0 = col->from, x1 = col->to, y0 = row->from, y1 = row->to;
	if (x1 == x0 + 1 && y1 == y0 + 1)
		return surf_get(rs, srcRect->left + x0, srcRect->top + y0, c);
	unsigned long r = 0, g = 0, b = 0, n = 0;
	for (int yy = y0; yy < y1; yy++)
		for (int xx = x0; xx < x1; xx++) {
			RGBColor p;
			if (!surf_get(rs, srcRect->left + xx, srcRect->top + yy, &p)) continue;
			r += p.red; g += p.green; b += p.blue; n++;
		}
	if (!n)
		return false;
	c->red = (UInt16) (r / n); c->green = (UInt16) (g / n); c->blue = (UInt16) (b / n);
	return true;
}

// Whether the pixel values of the two maps mean the same colors: both are indexed, of the same depth of 2, 4 or 8 bits, and their color
// tables are the same table or carry the same seed. QuickDraw copies the pixel values as they are then, without a trip through colors (Imaging With QuickDraw,
// "Color Tables" and the table seed). A trip through colors would give an index that has the same color as the pixel's, which is a
// different pixel when the program gives entries of equal colors different meanings later (palette changes).
static Boolean same_indexes(const struct QDPort *s, const struct QDPort *d)
{
	const int depth = s->pixMap.pixelSize;
	if ((depth != 2 && depth != 4 && depth != 8) || d->pixMap.pixelSize != depth || !s->pixMap.pmTable || !d->pixMap.pmTable ||
			!*s->pixMap.pmTable || !*d->pixMap.pmTable)
		return false;
	return s->pixMap.pmTable == d->pixMap.pmTable || (*s->pixMap.pmTable)->ctSeed == (*d->pixMap.pmTable)->ctSeed;
}

// Whether the classic environment keeps the source pixel value in a copy between 8-bit indexed maps: their color tables give the
// position of the value the same color. That is the case for every value when the two tables hold the same colors, whatever their
// seeds.
// QUIRK: in the classic environment a srcCopy between 8-bit indexed maps keeps a pixel value whose color is the same in both tables,
// instead of matching the color again. Matching it again gives the first or last of several entries of equal color, so a program
// that keeps its offscreen table a copy of the screen's colors under a seed of its own (GetCTSeed), fades both to black and copies
// while they are black lost every pixel value of the copy: the copy came out black when the colors came back. Imaging With
// QuickDraw only says that tables of the same seed are not translated. Mac OS X 10.14.4 does match the color again (observed
// black-box, i386, tier 2: two tables of equal faded colors and different seeds gave 255 for every black entry). That the classic
// system kept the value is inference from a 68k program written for it that relies on it, so this needs maintainer approval.
// Applies to every caller in the classic environment. Test: tests/src/qd_copybits_equal_colors.c
static Boolean same_color_at(const struct QDPort *s, const struct QDPort *d, unsigned value)
{
	const ColorTable *st = *s->pixMap.pmTable, *dt = *d->pixMap.pmTable;
	if (value > (unsigned) st->ctSize || value > (unsigned) dt->ctSize)
		return false;
	if ((!(st->ctFlags & 0x8000) && (unsigned) (uint16_t) st->ctTable[value].value != value)
			|| (!(dt->ctFlags & 0x8000) && (unsigned) (uint16_t) dt->ctTable[value].value != value))
		return false;
	const RGBColor *a = &st->ctTable[value].rgb, *b = &dt->ctTable[value].rgb;
	return a->red == b->red && a->green == b->green && a->blue == b->blue;
}

// QUIRK: a srcCopy of 32-bit pixels into a 32-bit pixel map moves the whole pixel: the high (alpha) byte of the source pixel
// ends up in the destination, which the color-based copy otherwise sets to 0xFF. Observed on macOS 10.14.4 (i386, tier 2):
// source alpha 0, 80, 160 and 240 arrive unchanged. Only the unscaled and enlarging (nearest pixel) case was observed; a
// shrinking copy takes the high byte of the nearest pixel (GUESS). Test: tests/src/qd_alpha_byte.c
static void copy_high_byte(struct QDPort *d, int dx, int dy, struct QDPort *rs, int sx, int sy)
{
	int shift;
	uint8_t *from = pixel_at(rs, sx, sy, &shift), *to = pixel_at(d, dx, dy, &shift);
	if (from && to)
		to[d->pixMap.pixelFormat == 0x42475241 ? 3 : 0] = from[rs->pixMap.pixelFormat == 0x42475241 ? 3 : 0];
}

// Whether the Boolean source modes (srcOr, srcXor, srcBic and their not variants) combine the pixel values of the two maps instead of
// treating the source as a mask of black bits: both maps hold direct pixels (16 or 32 bits) and the colors are the default ones.
// QUIRK: with direct pixels in both maps and the default black foreground and white background, these modes act on the components of
// the pixel values bit by bit, where a set bit is white (the bit-level meaning of the modes with black as the set bit): srcOr gives
// source AND destination, srcXor the inverse of source XOR destination, srcBic the inverse of the source OR the destination, and the
// not variants likewise (notSrcOr: inverse of source AND destination, notSrcXor: source XOR destination, notSrcBic: source OR
// destination). Imaging With QuickDraw describes the modes for bits and black and white only. Observed on Mac OS X 10.14.4 (i386, tier
// 2): source 20 40 80 and destination 10 01 C2 as 32-bit components gave 00 00 80, CF BE BD, DF BF FF, 10 01 42, 30 41 42 and 30 41 C2
// (probe vd-upstream/mac-probes/g8/boolmode.py). The high byte of the pixel is not modelled (the destination's is kept) and
// other foreground and background colors keep the mask behavior. Test: tests/src/qd_copybits_boolean_modes.c
static Boolean direct_boolean_modes(const struct QDPort *s, const struct QDPort *d, Boolean plain, RGBColor fg, RGBColor bg)
{
	return !plain && s->pixMap.pixelSize >= 16 && d->pixMap.pixelSize >= 16 && fg.red == 0 && fg.green == 0 && fg.blue == 0 && is_white(bg);
}

// QUIRK: with indexed pixels in both maps and the default colors, the Boolean source modes combine the pixel values bit by bit, after the
// color of the source pixel was translated to the destination's color table: srcOr gives source OR destination, srcXor their XOR, srcBic
// destination AND NOT source, and the not variants the same with the inverted source value. So a program that clears the shape of a sprite with
// srcBic (value 0, white) and then adds the sprite with srcOr gets the colors of the sprite. Imaging With QuickDraw describes the modes for
// black and white and speaks of "weighted portions" for other colors. Observed on Mac OS X 10.14.4 (i386, tier 2) between two 8-bit
// worlds, with one color table and with a source table in another order. GUESS: 2 and 4 bits are the same. Other foreground and background
// colors keep the mask behavior. Test: tests/src/qd_copybits_boolean_indexed.c
static Boolean indexed_boolean_modes(const struct QDPort *s, const struct QDPort *d, Boolean plain, RGBColor fg, RGBColor bg)
{
	return !plain && s->pixMap.pixelSize <= 8 && d->pixMap.pixelSize <= 8 && s->pixMap.pixelSize > 1 && d->pixMap.pixelSize > 1
		&& s->pixMap.pmTable && *s->pixMap.pmTable && d->pixMap.pmTable && *d->pixMap.pmTable
		&& fg.red == 0 && fg.green == 0 && fg.blue == 0 && is_white(bg);
}

static uint8_t boolean_value(short mode, unsigned source, unsigned destination)
{
	switch (mode) {
		case kSrcOr: return (uint8_t) (source | destination);
		case kSrcXor: return (uint8_t) (source ^ destination);
		case kSrcBic: return (uint8_t) (~source & destination);
		case kNotSrcOr: return (uint8_t) (~source | destination);
		case kNotSrcXor: return (uint8_t) (~source ^ destination);
		default: return (uint8_t) (source & destination); // kNotSrcBic
	}
}

// Narrows *r to what it has in common with b.
static void narrow(Rect *r, const Rect *b)
{
	if (r->left < b->left) r->left = b->left;
	if (r->top < b->top) r->top = b->top;
	if (r->right > b->right) r->right = b->right;
	if (r->bottom > b->bottom) r->bottom = b->bottom;
}

// The common copy, a row at a time: an unscaled copy of pixel values that need no conversion (direct pixels of one format, or
// indexes of one color table), where everything that clips it is a rectangle. Returns false, with nothing written, for any
// other copy. The pixels written are the ones the general loop of copy_pixels writes. (dx, dy) is the source coordinate
// minus the destination coordinate.
static Boolean copy_rows(struct QDPort *s, struct QDPort *d, const Rect *dstRect, int dx, int dy, Boolean indexes,
		RgnHandle maskRgn, Boolean useClip)
{
	int size = d->pixMap.pixelSize;
	// (the rows of the maps of fewer than 8 bits per pixel do not start on byte boundaries everywhere)
	if (s->pixMap.pixelSize != size || size < 8
			|| !(indexes || ((size == 16 || size == 32) && s->pixMap.pixelFormat == d->pixMap.pixelFormat)))
		return false;
	RgnHandle regions[3] = { maskRgn, useClip ? d->visRgn : NULL, useClip ? d->clipRgn : NULL };
	Rect r = *dstRect, bounds;
	for (int i = 0; i < 3; i++) {
		if (!regions[i])
			continue;
		if (IsRegionRectangular(regions[i]))
			narrow(&r, GetRegionBounds(regions[i], &bounds));
		else
			return false;
	}
	narrow(&r, &d->pixMap.bounds);
	const Rect *sb = &s->pixMap.bounds;
	int left = r.left, right = r.right, top = r.top, bottom = r.bottom;
	if (left < sb->left - dx) left = sb->left - dx;
	if (right > sb->right - dx) right = sb->right - dx;
	if (top < sb->top - dy) top = sb->top - dy;
	if (bottom > sb->bottom - dy) bottom = sb->bottom - dy;
	if (left >= right)
		return true;
	// the unused bit of a 16-bit pixel is written as 0, as the general loop does
	int unused = d->pixMap.pixelFormat == 0x4C353535 ? 1 : 0;
	size_t length = (size_t) (right - left) * (size_t) (size / 8);
	for (int y = top; y < bottom; y++) {
		int shift;
		uint8_t *to = pixel_at(d, left, y, &shift), *from = pixel_at(s, left + dx, y + dy, &shift);
		if (!to || !from)
			continue;
		memcpy(to, from, length);
		if (size == 16)
			for (size_t i = (size_t) unused; i < length; i += 2)
				to[i] &= 0x7F;
	}
	return true;
}

OSErr GetPortCustomXFerProc(CGrafPtr port, CustomXFerProcPtr *proc, UInt32 *flags, UInt32 *refCon)
{
	struct QDPort *p = PORT_FROM(port);
	if (!p || !QDPortIsLive(p) || (!proc && !flags && !refCon))
		return paramErr;
	if (proc)
		*proc = p->customXFer;
	if (flags)
		*flags = p->customXFerFlags;
	if (refCon)
		*refCon = p->customXFerRefCon;
	return noErr;
}

OSErr SetPortCustomXFerProc(CGrafPtr port, CustomXFerProcPtr proc, UInt32 flags, UInt32 refCon)
{
	struct QDPort *p = PORT_FROM(port);
	if (!p || !QDPortIsLive(p) || (flags & ~(kXFer1PixelAtATime | kXFerConvertPixelToRGB32)))
		return paramErr;
	p->customXFer = proc;
	p->customXFerFlags = flags;
	p->customXFerRefCon = refCon;
	return noErr;
}

static void copyRawPixel(uint8_t *dst, int dstShift, const uint8_t *src, int srcShift, unsigned depth)
{
	if (depth >= 8) {
		memcpy(dst, src, depth / 8);
	} else {
		unsigned mask = (1u << depth) - 1;
		*dst = (uint8_t) ((*dst & ~(mask << dstShift)) | (((*src >> srcShift) & mask) << dstShift));
	}
}

struct OpaqueQDRegionBitsRef {
	struct OpaqueQDRegionBitsRef *next;
	Rect bounds;
	Rect regionBounds;
	short depth;
	OSType pixelFormat;
	uint32_t *pixels;
	uint8_t *present;
};

static pthread_mutex_t gSavedBitsLock = PTHREAD_MUTEX_INITIALIZER;
static QDRegionBitsRef gSavedBits;

QDRegionBitsRef QDSaveRegionBits(RgnHandle region)
{
	struct QDPort *p = current();
	if (!p || !IsValidRgnHandle(region)) {
		gQDError = paramErr;
		return NULL;
	}

	QDRegionBitsRef saved = calloc(1, sizeof(*saved));
	if (!saved) {
		gQDError = memFullErr;
		return NULL;
	}
	GetRegionBounds(region, &saved->regionBounds);
	saved->depth = p->pixMap.pixelSize;
	saved->pixelFormat = p->pixMap.pixelFormat;
	if (SectRect(&saved->regionBounds, &p->pixMap.bounds, &saved->bounds)) {
		size_t width = saved->bounds.right - saved->bounds.left;
		size_t height = saved->bounds.bottom - saved->bounds.top;
		if (width > SIZE_MAX / sizeof(*saved->pixels) / height)
			goto noMemory;
		saved->pixels = calloc(width * height, sizeof(*saved->pixels));
		saved->present = calloc(width * height, sizeof(*saved->present));
		if (!saved->pixels || !saved->present)
			goto noMemory;

		QDPortTakeScreenWrites(p, &saved->bounds);
		for (int y = saved->bounds.top; y < saved->bounds.bottom; y++)
			for (int x = saved->bounds.left; x < saved->bounds.right; x++) {
				Point point = { (short) y, (short) x };
				if (PtInRgn(point, region)) {
					size_t index = (size_t) (y - saved->bounds.top) * width + (x - saved->bounds.left);
					int shift;
					uint8_t *source = pixel_at(p, x, y, &shift);
					copyRawPixel((uint8_t *) &saved->pixels[index], 0, source, shift, saved->depth);
					saved->present[index] = 1;
				}
			}
	}
	pthread_mutex_lock(&gSavedBitsLock);
	saved->next = gSavedBits;
	gSavedBits = saved;
	pthread_mutex_unlock(&gSavedBitsLock);
	gQDError = noErr;
	return saved;

noMemory:
	free(saved->present);
	free(saved->pixels);
	free(saved);
	gQDError = memFullErr;
	return NULL;
}

// Search by pointer identity before touching a snapshot passed to the API.
static QDRegionBitsRef *findSavedBits(QDRegionBitsRef saved)
{
	QDRegionBitsRef *link = &gSavedBits;
	while (*link && *link != saved)
		link = &(*link)->next;
	return link;
}

OSStatus QDRestoreRegionBits(RgnHandle region, QDRegionBitsRef regionBits)
{
	struct QDPort *p = current();
	if (!p || !regionBits || !IsValidRgnHandle(region))
		return paramErr;
	Rect bounds;
	GetRegionBounds(region, &bounds);

	QDScreenDrawingBegin();
	pthread_mutex_lock(&gSavedBitsLock);
	QDRegionBitsRef saved = *findSavedBits(regionBits);
	if (!saved || saved->depth != p->pixMap.pixelSize || saved->pixelFormat != p->pixMap.pixelFormat) {
		pthread_mutex_unlock(&gSavedBitsLock);
		QDScreenDrawingEnd();
		return paramErr;
	}

	// GUESS: align a moved restore region with the saved region by its bounding-box origin.
	int dh = bounds.left - saved->regionBounds.left, dv = bounds.top - saved->regionBounds.top;
	size_t width = saved->bounds.right - saved->bounds.left;
	QDPortTakeScreenWrites(p, &bounds);
	for (int y = saved->bounds.top; y < saved->bounds.bottom; y++)
		for (int x = saved->bounds.left; x < saved->bounds.right; x++) {
			size_t index = (size_t) (y - saved->bounds.top) * width + (x - saved->bounds.left);
			int dx = x + dh, dy = y + dv;
			if (!saved->present[index] || dx < bounds.left || dx >= bounds.right ||
					dy < bounds.top || dy >= bounds.bottom)
				continue;
			Point point = { (short) dy, (short) dx };
			if (!PtInRgn(point, region) || !clipped_in(p, dx, dy))
				continue;
			int shift;
			uint8_t *destination = pixel_at(p, dx, dy, &shift);
			if (destination)
				copyRawPixel(destination, shift, (const uint8_t *) &saved->pixels[index], 0, saved->depth);
		}
	// QUIRK: restoring disposes of the saved bits (on Mac OS X 10.14.4 a second restore or a dispose of them
	// crashes). Here such a call gets paramErr. Test: graphics_carbon_legacy.
	*findSavedBits(saved) = saved->next;
	pthread_mutex_unlock(&gSavedBitsLock);
	free(saved->present);
	free(saved->pixels);
	free(saved);
	QDScreenDrawingEnd();
	return noErr;
}

OSStatus QDDisposeRegionBits(QDRegionBitsRef regionBits)
{
	if (!regionBits)
		return paramErr;
	pthread_mutex_lock(&gSavedBitsLock);
	QDRegionBitsRef *link = findSavedBits(regionBits);
	QDRegionBitsRef saved = *link;
	if (saved)
		*link = saved->next;
	pthread_mutex_unlock(&gSavedBitsLock);
	if (!saved)
		return paramErr;
	free(saved->present);
	free(saved->pixels);
	free(saved);
	return noErr;
}

static uint8_t *packedPixel(uint8_t *row, unsigned index, unsigned depth, int *shift)
{
	unsigned bit = index * depth;
	*shift = depth < 8 ? 8 - depth - (bit & 7) : 0;
	return row + bit / 8;
}

static void callCustomXFer(struct QDPort *d, const Rect *bounds, int x, int y, const RGBColor *source,
		unsigned count, uint8_t *pixels, size_t bufferSize)
{
	unsigned depth = d->pixMap.pixelSize;
	Boolean packedRGB = (d->customXFerFlags & kXFerConvertPixelToRGB32) != 0;
	struct QDPort converted = {0};
	converted.pixMap = d->pixMap;
	if (packedRGB) {
		converted.pixMap.pixelSize = 32;
		converted.pixMap.pixelFormat = 'ARGB';
	}
	unsigned transferDepth = converted.pixMap.pixelSize;
	uint8_t *dest = pixels + bufferSize, *result = dest + bufferSize;
	memset(pixels, 0, bufferSize * 3);
	for (unsigned i = 0; i < count; i++) {
		int shift, nativeShift;
		uint8_t *native = pixel_at(d, x + (int) i, y, &nativeShift);
		uint8_t *input = packedPixel(pixels, i, transferDepth, &shift);
		store(&converted, input, shift, source[i]);
		uint8_t *old = packedPixel(dest, i, transferDepth, &shift);
		if (packedRGB)
			store(&converted, old, shift, load(d, native, nativeShift));
		else
			copyRawPixel(old, shift, native, nativeShift, depth);
	}
	memcpy(result, dest, bufferSize);
	// GUESS: initialize the result with the destination so a callback can leave an individual pixel unchanged.
	CustomXFerRec info = { 0, pixels, dest, result, d->customXFerRefCon, transferDepth, count,
		{ (short) y, (short) x }, *bounds };
	_MixedModeCallableProc(d->customXFer)(&info);
	for (unsigned i = 0; i < count; i++) {
		int shift, nativeShift;
		uint8_t *native = pixel_at(d, x + (int) i, y, &nativeShift);
		uint8_t *output = packedPixel(result, i, transferDepth, &shift);
		if (packedRGB)
			store(d, native, nativeShift, load(&converted, output, shift));
		else
			copyRawPixel(native, nativeShift, output, shift, depth);
	}
}

// The pixel values of a map whose color table names palette entries, for a copy into a port with a palette
struct PaletteLink { RGBColor color; short index; Boolean linked; };

// A color table with bit 14 of ctFlags set is a table of palette entries: the position in the table is the pixel value and the value
// field names the entry of the palette of the port that is drawn into. A pixel of an animated or explicit entry gets the entry's own
// index of the screen, so that AnimatePalette and AnimateEntry change what a program composed off the screen and copied; any other
// entry gives its color (Apple's "develop", January 1990, "All About the Palette Manager", and Winter 1991, "Palette Manager Animation";
// Inside Macintosh volume VI, chapter 20). Returns NULL when the copy is an ordinary one. A port without any palette takes the colors of
// the table itself (QDPaletteLinkedEntry).
static struct PaletteLink *palette_link(const struct QDPort *s, struct QDPort *d)
{
	CTabHandle table = s->pixMap.pmTable;
	if (s->pixMap.pixelSize > 8 || !table || !*table || !((*table)->ctFlags & kQDColorTablePalette)
			|| !QDPortHasPalette((GrafPtr) d))
		return NULL;
	struct PaletteLink *link = calloc(256, sizeof(*link));
	if (!link)
		return NULL;
	for (unsigned i = 0; i < 256 && i <= (unsigned) (*table)->ctSize; i++)
		link[i].linked = QDPaletteLinkedEntry((GrafPtr) d, (unsigned) (uint16_t) (*table)->ctTable[i].value, &link[i].color, &link[i].index);
	return link;
}

// The copy: pixels of the source rectangle, scaled to the destination rectangle by taking the nearest source pixel,
// in the transfer mode, where the region contains the pixel (in destination coordinates) and, when there is a mask, where the
// mask does (CopyMask) or in proportion to it (CopyDeepMask). The mask is sampled over the destination rectangle the
// same way as the source.
static void copy_pixels(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
		short mode, RgnHandle maskRgn, const BitMap *maskBits, const Rect *maskRect, Boolean deep)
{
	struct Surf ss, ds, ms;
	if (!srcRect || !dstRect || !copy_mode_supported(mode) || !surf_open(&ss, srcBits) || !surf_open(&ds, dstBits)
			|| (maskBits && (!maskRect || !surf_open(&ms, maskBits)))) {
		gQDError = paramErr;
		return;
	}
	struct QDPort *s = ss.p, *d = ds.p, *m = maskBits ? ms.p : NULL;
	struct QDPort covered;
	PixMap screen;
	gQDError = noErr;
	// A picture records a copy into the bits of its port (Inside Macintosh: Imaging With QuickDraw, "StdBits"), from any
	// bit image. A program may name those bits by a BitMap record of its own, so the current port is matched by where its
	// pixels are. CopyMask and CopyDeepMask are not recorded.
	if (!maskBits) {
		struct QDPort *c = current();
		if (c && d != c && d->pixMap.baseAddr == c->pixMap.baseAddr && d->pixMap.bounds.left == c->pixMap.bounds.left
				&& d->pixMap.bounds.top == c->pixMap.bounds.top)
			QDRecordCopyBits(s, c, srcRect, dstRect, mode);
		else if (QDPortFromPixMap(dstBits))
			QDRecordCopyBits(s, d, srcRect, dstRect, mode);
	}
	// QUIRK: in the classic environment a hidden pen (HidePen) does not suppress a bit-image transfer. The QuickDraw reference only
	// says that the pen does not draw while pnVis is negative, and CopyBits does not draw with the pen, so this is the reading
	// of the documentation that leaves the transfer alone. Mac OS X does suppress it (observed black-box on 10.14.4, tier 2,
	// tests/src/qd_hidden_pen.c), and that behavior stays for programs outside the classic launcher. That the classic system
	// itself did not suppress it is inference (a 68k Toolbox program was observed in Darling to copy bits through a hidden pen),
	// so this needs maintainer approval. Applies to every caller in the classic environment.
	// Test: tests/m68k-classic/copybits1.
	if (!_QDIsClassicEnvironment() && QDPortFromPixMap(dstBits) && QDStdDrawingHidden(d)) return;
	int sw = srcRect->right - srcRect->left, sh = srcRect->bottom - srcRect->top;
	int dw = dstRect->right - dstRect->left, dh = dstRect->bottom - dstRect->top;
	if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
	// A rectangle that reaches beyond the bounds of a BitMap is clipped to them: pixels outside the bounds are neither read
	// nor written, whatever storage lies beyond the rows the bounds describe (pixel_at refuses them).
	if (QDPortFromPixMap(srcBits))
		QDPortTakeScreenWrites(s, srcRect);
	if (QDPortFromPixMap(dstBits)) {
		QDPortTakeScreenWrites(d, dstRect);
		if ((GrafPtr) d != gCurrentPort && QDPortCoveredScreenPixMap(d, dstRect, &screen)) {
			covered = *d;
			covered.pixMap = screen;
			covered.pixels = screen.baseAddr;
			covered.rowBytes = (size_t) (screen.rowBytes & 0x3FFF);
			covered.length = covered.rowBytes * (size_t) (screen.bounds.bottom - screen.bounds.top);
			d = &covered;
		}
	}
	int mw = maskBits ? maskRect->right - maskRect->left : 0, mh = maskBits ? maskRect->bottom - maskRect->top : 0;
	if (maskBits && (mw <= 0 || mh <= 0)) return;
	// The destination clip applies when copying into the current port.
	Boolean useClip = !ds.plain && QDPortFromPixMap(dstBits) && (GrafPtr) d == gCurrentPort;
	// The foreground and background colors of the current port (of the destination's when it is a port) turn the bits
	// of a BitMap into colors
	struct QDPort *colors = QDPortFromPixMap(dstBits) ? ds.p : PORT_FROM(gCurrentPort);
	RGBColor fg = kRGBBlack, bg = kRGBWhite;
	if (colors && QDPortIsLive(colors)) { fg = colors->fgColor; bg = colors->bkColor; }
	short m_ = mode & ~kDitherCopy;
	// the source column and the mask column of each destination column, then the clip mask of one row
	struct Column { struct Step src; int mask; } *cols = malloc((size_t) dw * (sizeof *cols + 1));
	if (!cols) { gQDError = cNoMemErr; return; }
	uint8_t *in = (uint8_t *) (cols + dw);
	uint8_t *tmp = NULL;
	if (s->pixels == d->pixels) { // overlapping copies read a snapshot of the source
		tmp = malloc(s->length);
		if (!tmp) { free(cols); gQDError = cNoMemErr; return; }
		memcpy(tmp, s->pixels, s->length);
	}
	struct QDPort snap;
	struct QDPort *rs = s;
	if (tmp) { snap = *s; snap.pixels = (Ptr) tmp; rs = &snap; }
	Boolean matching = QDColorMatchingActive();
	Boolean bitwise = !matching && m_ >= kSrcOr && m_ <= kNotSrcBic && m_ != kNotSrcCopy && !m && direct_boolean_modes(s, d, ss.plain || ds.plain, fg, bg);
	Boolean values = !matching && m_ >= kSrcOr && m_ <= kNotSrcBic && m_ != kNotSrcCopy && !m && indexed_boolean_modes(s, d, ss.plain || ds.plain, fg, bg);
	Boolean sameValues = values && same_indexes(s, d);
	Boolean raw = !matching && !m && m_ == kSrcCopy && !ss.plain && same_indexes(s, d);
	struct PaletteLink *link = !raw && !sameValues && !ss.plain && !ds.plain ? palette_link(s, ds.p) : NULL;
	// (the index of an entry is that of the screen's table)
	Boolean ownIndexes = link && d->pixMap.pixelSize == screen_depth() && d->pixMap.pixelSize <= 8 && (m_ == kSrcCopy || m_ == kTransparent || values);
	Boolean keep = !link && !matching && !raw && !m && m_ == kSrcCopy && !ss.plain && !ds.plain && _QDIsClassicEnvironment() && s->pixMap.pixelSize == 8
		&& d->pixMap.pixelSize == 8 && s->pixMap.pixelType == 0 && d->pixMap.pixelType == 0 && s->pixMap.pmTable && *s->pixMap.pmTable
		&& d->pixMap.pmTable && *d->pixMap.pmTable;
	if (!link && !matching && !m && m_ == kSrcCopy && !ss.plain && !ds.plain && sw == dw && sh == dh
			&& copy_rows(rs, d, dstRect, srcRect->left - dstRect->left, srcRect->top - dstRect->top, raw, maskRgn, useClip)) {
		free(tmp);
		free(cols);
		free(link);
		return;
	}
	RGBColor *customSource = NULL;
	uint8_t *customPixels = NULL;
	size_t transferBuffer = (size_t) dw * 4;
	if (m_ == customXFer) {
		if (!d->customXFer || m) {
			free(tmp);
			free(cols);
			free(link);
			gQDError = paramErr;
			return;
		}
		customSource = malloc((size_t) dw * sizeof(*customSource));
		customPixels = malloc(transferBuffer * 3);
		if (!customSource || !customPixels) {
			free(customSource);
			free(customPixels);
			free(tmp);
			free(cols);
			free(link);
			gQDError = memFullErr;
			return;
		}
	}
	Boolean average = rs->pixMap.pixelSize >= 16;
	for (int x = 0; x < dw; x++) {
		cols[x].src = scale_step(x, sw, dw, average);
		cols[x].mask = m ? (int) ((int64_t) x * mw / dw) : 0;
	}
	// the columns that the destination has pixels for
	int first = d->pixMap.bounds.left - dstRect->left, end = d->pixMap.bounds.right - dstRect->left;
	if (first < 0) first = 0;
	if (end > dw) end = dw;
	d->changed = true; // as pixel_at does, even when nothing is inside the clip
	for (int y = 0; y < dh; y++) {
		int dy = dstRect->top + y, x0 = first, x1 = end;
		if (dy < d->pixMap.bounds.top || dy >= d->pixMap.bounds.bottom || x0 >= x1) continue;
		// the clip of the row, in the order visRgn, clip, mask
		memset(in + x0, 1, (size_t) (x1 - x0));
		if (useClip && d->visRgn && !QDRegionMaskRow(d->visRgn, dy, dstRect->left + x0, x1 - x0, in + x0)) continue;
		if (useClip && d->clipRgn) {
			Rect clip;
			if (region_as_rect(d->clipRgn, &clip)) {
				if (dy < clip.top || dy >= clip.bottom) continue;
				if (x0 < clip.left - dstRect->left) x0 = clip.left - dstRect->left;
				if (x1 > clip.right - dstRect->left) x1 = clip.right - dstRect->left;
				if (x0 >= x1) continue;
			} else if (!QDRegionMaskRow(d->clipRgn, dy, dstRect->left + x0, x1 - x0, in + x0))
				continue;
		}
		if (maskRgn && !QDRegionMaskRow(maskRgn, dy, dstRect->left + x0, x1 - x0, in + x0)) continue;
		struct Step row = scale_step(y, sh, dh, average);
		if (customSource) {
			for (int x = x0; x < x1;) {
				unsigned count = 0;
				while (x + (int) count < x1 && in[x + count] &&
						sample_source(rs, srcRect, &cols[x + count].src, &row, &customSource[count])) {
					count++;
					if (d->customXFerFlags & kXFer1PixelAtATime)
						break;
				}
				if (count)
					callCustomXFer(d, dstRect, dstRect->left + x, dy, customSource, count, customPixels, transferBuffer);
				x += count ? (int) count : 1;
			}
			continue;
		}
		int sy = srcRect->top + row.nearest;
		int my = m ? maskRect->top + (int) ((int64_t) y * mh / dh) : 0;
		for (int x = x0; x < x1; x++) {
			if (!in[x]) continue;
			int dx = dstRect->left + x, sx = srcRect->left + cols[x].src.nearest;
			RGBColor o;
			if (raw || keep) {
				int from_, to_;
				uint8_t *da = pixel_at(d, dx, dy, &to_);
				if (!da) continue;
				uint8_t *sa = pixel_at(rs, sx, sy, &from_);
				if (!sa) continue;
				if (raw && d->pixMap.pixelSize < 8) {
					uint8_t v = (uint8_t) ((*sa >> from_) & ((1u << d->pixMap.pixelSize) - 1));
					copyRawPixel(da, to_, &v, 0, d->pixMap.pixelSize);
					d->changed = true;
					continue;
				}
				if (raw || same_color_at(rs, d, *sa)) {
					*da = *sa;
					d->changed = true;
					continue;
				}
			}
			if (!surf_get(d, dx, dy, &o)) continue;
			unsigned weight = 255;
			if (m) {
				RGBColor mc;
				if (!surf_get(m, maskRect->left + cols[x].mask, my, &mc)) continue;
				uint16_t lum = luminance(mc);
				if (deep) weight = (unsigned) ((0xFFFFu - lum) * 255u / 0xFFFFu);
				else if (lum >= 0x8000) continue;
				if (weight == 0) continue;
			}
			RGBColor c;
			if (!sample_source(rs, srcRect, &cols[x].src, &row, &c)) continue;
			short own = -1;
			if (link) {
				int shift_;
				const uint8_t *sa = pixel_at(rs, sx, sy, &shift_);
				const struct PaletteLink *l = &link[(*sa >> shift_) & ((1u << rs->pixMap.pixelSize) - 1)];
				if (l->linked) {
					c = l->color;
					if (ownIndexes) own = l->index;
				}
			}
			if (values) {
				int from_, to_;
				const uint8_t *sa = pixel_at(rs, sx, sy, &from_);
				uint8_t *da = pixel_at(d, dx, dy, &to_);
				unsigned mask = (1u << d->pixMap.pixelSize) - 1;
				unsigned v = sameValues ? (unsigned) (*sa >> from_) & mask : own >= 0 ? (unsigned) own : ctab_nearest(d->pixMap.pmTable, c);
				uint8_t result = (uint8_t) (boolean_value(m_, v, (unsigned) (*da >> to_)) & mask);
				copyRawPixel(da, to_, &result, 0, d->pixMap.pixelSize);
				continue;
			}
			if (ss.plain && m_ == kSrcCopy) c = luminance(c) < 0x8000 ? fg : bg;
			else if (matching) c = QDMatchRGBColor(c);
			if (bitwise) {
				RGBColor *dc = &o, r;
				switch (m_) {
					case kSrcOr: r.red = c.red & dc->red; r.green = c.green & dc->green; r.blue = c.blue & dc->blue; break;
					case kSrcXor: r.red = ~(c.red ^ dc->red); r.green = ~(c.green ^ dc->green); r.blue = ~(c.blue ^ dc->blue); break;
					case kSrcBic: r.red = ~c.red | dc->red; r.green = ~c.green | dc->green; r.blue = ~c.blue | dc->blue; break;
					case kNotSrcOr: r.red = ~c.red & dc->red; r.green = ~c.green & dc->green; r.blue = ~c.blue & dc->blue; break;
					case kNotSrcXor: r.red = c.red ^ dc->red; r.green = c.green ^ dc->green; r.blue = c.blue ^ dc->blue; break;
					default: r.red = c.red | dc->red; r.green = c.green | dc->green; r.blue = c.blue | dc->blue; break; // kNotSrcBic
				}
				c = r;
			} else
			switch (m_) {
				case kSrcCopy: break;
				case kNotSrcCopy: c.red = ~c.red; c.green = ~c.green; c.blue = ~c.blue; break;
				// the not variants of or, xor and bic act on the inverted source (Imaging With QuickDraw, Table 3-1)
				case kNotSrcOr: c.red = ~c.red; c.green = ~c.green; c.blue = ~c.blue; if (is_white(c)) continue; c = fg; break;
				case kNotSrcBic: c.red = ~c.red; c.green = ~c.green; c.blue = ~c.blue; if (is_white(c)) continue; c = bg; break;
				case kNotSrcXor: c.red = ~c.red; c.green = ~c.green; c.blue = ~c.blue; if (is_white(c)) continue; c.red = ~o.red; c.green = ~o.green; c.blue = ~o.blue; break;
				case kSrcOr: if (is_white(c)) continue; c = fg; break;        // black source bits paint
				case kSrcBic: if (is_white(c)) continue; c = bg; break;
				case kSrcXor: if (is_white(c)) continue; c.red = ~o.red; c.green = ~o.green; c.blue = ~o.blue; break;
				case kTransparent: if (c.red == bg.red && c.green == bg.green && c.blue == bg.blue) continue; break;
				case kAddOver: c.red = (UInt16) (c.red + o.red); c.green = (UInt16) (c.green + o.green); c.blue = (UInt16) (c.blue + o.blue); break;
			}
			if (weight < 255) {
				// The blend is made on the top 8 bits of each channel and rounds down (observed black-box, see
				// tests/src/qd_copymask_portpix.c)
				c.red = widen8((uint8_t) (((o.red >> 8) * (255 - weight) + (c.red >> 8) * weight) / 255));
				c.green = widen8((uint8_t) (((o.green >> 8) * (255 - weight) + (c.green >> 8) * weight) / 255));
				c.blue = widen8((uint8_t) (((o.blue >> 8) * (255 - weight) + (c.blue >> 8) * weight) / 255));
			}
			if (own >= 0 && weight == 255) {
				int shift_;
				uint8_t *da = pixel_at(d, dx, dy, &shift_), value = (uint8_t) own;
				copyRawPixel(da, shift_, &value, 0, d->pixMap.pixelSize);
				continue;
			}
			surf_put(d, dx, dy, c);
			if (m_ == kSrcCopy && !m && !ds.plain && !ss.plain && d->pixMap.pixelSize == 32 && s->pixMap.pixelSize == 32)
				copy_high_byte(d, dx, dy, rs, sx, sy);
		}
	}
	free(customPixels);
	free(customSource);
	free(tmp);
	free(cols);
	free(link);
}

static void copy_core(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
		short mode, RgnHandle maskRgn, const BitMap *maskBits, const Rect *maskRect, Boolean deep)
{
	QDScreenDrawingBegin();
	copy_pixels(srcBits, dstBits, srcRect, dstRect, mode, maskRgn, maskBits, maskRect, deep);
	QDScreenDrawingEnd();
}

// Copies between bit maps and pixel maps (those of ports, and BitMaps and PixMaps of the caller of any depth from 1 to 32
// bits) with nearest-neighbour scaling. A source or destination that is not a map, or a mode that is not supported, leaves
// the destination untouched and sets QDError.
// A copy into the current port goes through the bits procedure of the port (the standard one is StdBits); copies into other
// maps, and the mask copies, are the standard drawing.
void CopyBits(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect,
		short mode, RgnHandle maskRgn)
{
	struct QDPort *p = current();
	CQDProcsPtr procs = p ? (CQDProcsPtr) p->grafProcs : NULL;
	if (procs && procs->bitsProc && dstBits && QDPortFromPixMap(dstBits) == p) {
		procs->bitsProc(srcBits, srcRect, dstRect, mode, maskRgn);
		return;
	}
	copy_core(srcBits, dstBits, srcRect, dstRect, mode, maskRgn, NULL, NULL, false);
}

// ---------------------------------------------------------------- SeedCFill, CalcCMask

// The masks are written into a one-bit BitMap of the caller, whose rows are cleared over their whole width first.
static void mask_clear_rows(const BitMap *dst, int rows)
{
	for (int y = 0; y < rows; y++)
		memset(dst->baseAddr + (size_t) y * (size_t) (dst->rowBytes & 0x3FFF), 0, (size_t) (dst->rowBytes & 0x3FFF));
}

static void mask_set(const BitMap *dst, int x, int y)
{
	dst->baseAddr[(size_t) y * (size_t) (dst->rowBytes & 0x3FFF) + (size_t) (x >> 3)] |= (uint8_t) (0x80 >> (x & 7));
}

static Boolean mask_target(const BitMap *dst, const Rect *dstRect, int w, int h)
{
	return dst && dst->baseAddr && dst->rowBytes >= 0 && dstRect && dstRect->right - dstRect->left == w && dstRect->bottom - dstRect->top == h
		&& dstRect->left >= dst->bounds.left && dstRect->top >= dst->bounds.top && dstRect->bottom <= dst->bounds.bottom
		&& dstRect->right - dst->bounds.left <= (dst->rowBytes & 0x3FFF) * 8;
}

// Marks the seed pixel of the destination mask rectangle.
// QUIRK: only the seed pixel is marked, whatever the colors and matchData are (the documentation describes the marking of
// the connected pixels of the seed's color; the system was observed to mark just the seed, with 32-bit and 8-bit
// sources). Observed on Mac OS X 10.14.4 (tier 2), probes pa2.c and pa3.c. The search procedure is not called: what the
// system does with one depends on values the procedure does not set (position), so it was not characterised.
// Test: tests/src/qd_seed_color_fill.c
void SeedCFill(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect, short seedH, short seedV,
		ColorSearchUPP matchProc, long matchData)
{
	(void) matchData;
	(void) matchProc;
	struct Surf ss;
	if (!srcRect || !dstRect || !surf_open(&ss, srcBits)) { gQDError = paramErr; return; }
	int w = srcRect->right - srcRect->left, h = srcRect->bottom - srcRect->top;
	if (w <= 0 || h <= 0 || !mask_target(dstBits, dstRect, w, h)) { gQDError = paramErr; return; }
	gQDError = noErr;
	int ox = dstRect->left - dstBits->bounds.left, oy = dstRect->top - dstBits->bounds.top;
	mask_clear_rows(dstBits, oy + h);
	if (seedH >= srcRect->left && seedH < srcRect->right && seedV >= srcRect->top && seedV < srcRect->bottom) {
		mask_set(dstBits, ox + (seedH - srcRect->left), oy + (seedV - srcRect->top));
	}
}

// Marks the pixels that are of the seed color or enclosed by pixels of it: those that cannot be reached from the edge of the
// rectangle through pixels that are not of the seed color (four-connected). The color must match exactly. The bits of the
// rows of the destination outside the rectangle are set. Observed on Mac OS X 10.14.4 (tier 2), probes pa2.c and pa3.c.
// The search procedure is not called (see SeedCFill). Test: tests/src/qd_seed_color_fill.c
void CalcCMask(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect, const RGBColor *seedRGB,
		ColorSearchUPP matchProc, long matchData)
{
	(void) matchData;
	(void) matchProc;
	struct Surf ss;
	if (!srcRect || !dstRect || !seedRGB || !surf_open(&ss, srcBits)) { gQDError = paramErr; return; }
	int w = srcRect->right - srcRect->left, h = srcRect->bottom - srcRect->top;
	if (w <= 0 || h <= 0 || !mask_target(dstBits, dstRect, w, h)) { gQDError = paramErr; return; }
	gQDError = noErr;
	size_t n = (size_t) w * (size_t) h;
	uint8_t *outside = calloc(n, 1);
	int *stack = malloc(n * sizeof(int));
	if (!outside || !stack) { free(outside); free(stack); gQDError = cNoMemErr; return; }
	int sp = 0;
	{
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				Boolean edge = x == 0 || y == 0 || x == w - 1 || y == h - 1;
				RGBColor c;
				if (!edge || !surf_get(ss.p, srcRect->left + x, srcRect->top + y, &c)) continue;
				if (c.red != seedRGB->red || c.green != seedRGB->green || c.blue != seedRGB->blue) { outside[y * w + x] = 1; stack[sp++] = y * w + x; }
			}
		while (sp > 0) {
			int at = stack[--sp], x = at % w, y = at / w;
			static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
			for (int k = 0; k < 4; k++) {
				int nx = x + dx[k], ny = y + dy[k];
				RGBColor c;
				if (nx < 0 || ny < 0 || nx >= w || ny >= h || outside[ny * w + nx]) continue;
				if (!surf_get(ss.p, srcRect->left + nx, srcRect->top + ny, &c)) continue;
				if (c.red == seedRGB->red && c.green == seedRGB->green && c.blue == seedRGB->blue) continue;
				outside[ny * w + nx] = 1;
				stack[sp++] = ny * w + nx;
			}
		}
	}
	int ox = dstRect->left - dstBits->bounds.left, oy = dstRect->top - dstBits->bounds.top, rowBits = (dstBits->rowBytes & 0x3FFF) * 8;
	mask_clear_rows(dstBits, oy + h);
	for (int y = 0; y < h; y++)
		for (int bit = 0; bit < rowBits; bit++) {
			Boolean inside = bit >= ox && bit < ox + w;
			if (!inside || !outside[y * w + (bit - ox)])
				mask_set(dstBits, bit, oy + y);
		}
	free(outside);
	free(stack);
}

// The color search procedures
ColorSearchUPP NewColorSearchUPP(ColorSearchProcPtr userRoutine) { return userRoutine; }
void DisposeColorSearchUPP(ColorSearchUPP userUPP) { (void) userUPP; }
Boolean InvokeColorSearchUPP(RGBColor *rgb, long *position, ColorSearchUPP userUPP) { return userUPP(rgb, position); }


// Copies the source pixels where the one-bit-deep mask has a black pixel (CopyMask) or, with the pixels of a mask of
// several bits, in proportion to its darkness (CopyDeepMask, which also takes a transfer mode and a region). The
// rectangle of the mask is mapped to the destination rectangle.
void CopyMask(const BitMap *srcBits, const BitMap *maskBits, const BitMap *dstBits, const Rect *srcRect,
		const Rect *maskRect, const Rect *dstRect)
{
	if (!maskBits) { gQDError = paramErr; return; }
	copy_core(srcBits, dstBits, srcRect, dstRect, kSrcCopy, NULL, maskBits, maskRect, false);
}

void CopyDeepMask(const BitMap *srcBits, const BitMap *maskBits, const BitMap *dstBits, const Rect *srcRect,
		const Rect *maskRect, const Rect *dstRect, short mode, RgnHandle maskRgn)
{
	if (!maskBits) { gQDError = paramErr; return; }
	copy_core(srcBits, dstBits, srcRect, dstRect, mode, maskRgn, maskBits, maskRect, true);
}

// Copies bits into the current port: the standard procedure of the bits bottleneck, which a procedure of the
// application calls to draw the bits after its own work.
void StdBits(const BitMap *srcBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn)
{
	struct QDPort *p = current();
	if (!p) return;
	copy_core(srcBits, (const BitMap *) &p->pixMap, srcRect, dstRect, mode, maskRgn, NULL, NULL, false);
}

// ---------------------------------------------------------------- GWorld update

enum { kReallocPix = 1L << 20, kMapPix = 1L << 16, kNewDepth = 1L << 17, kNewRowBytes = 1L << 19, kClipPix = 1L << 28, kStretchPix = 1L << 29,
	kGwFlagErr = 1L << 31 };

// True when the two color tables hold the same colors in the same entries.
static Boolean sameColors(CTabHandle a, CTabHandle b)
{
	if (a == b)
		return true;
	if (!a || !*a || !b || !*b || (*a)->ctSize != (*b)->ctSize || ((*a)->ctFlags & 0x8000) != ((*b)->ctFlags & 0x8000))
		return false;
	for (int i = 0; i <= (*a)->ctSize; i++)
		if ((*a)->ctTable[i].value != (*b)->ctTable[i].value || memcmp(&(*a)->ctTable[i].rgb, &(*b)->ctTable[i].rgb, sizeof(RGBColor)) != 0)
			return false;
	return true;
}

// UpdateGWorld for a world whose depth and size stay: an indexed world that is given a color table of other colors takes
// them (its own table, which its device shares, becomes a copy of the given one, with a new seed). The pixel values then
// stay as they are and show the colors of the new table, unless the program asked for the pixel map to be brought along
// (clipPix or stretchPix), in which case every pixel is given the entry of the new table that is nearest to the color it had.
// Returns whether the table was replaced.
// GUESS: whether a call without clipPix and stretchPix keeps the pixel values. The documentation of UpdateGWorld says that the
// colors are mapped to the new table, but also that clipPix or stretchPix is to be passed "to ensure that the pixel map is
// updated to reflect the new color table", so a call without them is read as replacing the table only (inference, tier 5).
// Test: tests/src/qd_update_gworld_table.c
static size_t colorTableBytes(CTabHandle t);

static Boolean adoptTable(struct QDPort *p, CTabHandle ctab, Boolean mapPixels)
{
	CTabHandle mine = p->ownedTable;
	if (!ctab || !*ctab || !mine || !*mine || p->pixMap.pmTable != mine || p->pixMap.pixelType != 0 || p->pixMap.pixelSize > 8 ||
			sameColors(mine, ctab))
		return false;
	CTabHandle before = mapPixels ? QDCopyColorTable(mine) : NULL;
	if (mapPixels && !before)
		return false;
	size_t bytes = colorTableBytes(ctab);
	SetHandleSize((Handle) mine, (long) bytes);
	if (MemError() != noErr || !*mine) {
		if (before)
			DisposeHandle((Handle) before);
		return false;
	}
	memcpy(*mine, *ctab, bytes);
	(*mine)->ctSeed = GetCTSeed();
	QDColorTablesChanged();
	if (before) {
		struct QDPort was = *p;
		was.pixMap.pmTable = before;
		for (int y = p->pixMap.bounds.top; y < p->pixMap.bounds.bottom; y++)
			for (int x = p->pixMap.bounds.left; x < p->pixMap.bounds.right; x++) {
				RGBColor c;
				if (surf_get(&was, x, y, &c))
					surf_put(p, x, y, c);
			}
		DisposeHandle((Handle) before);
	}
	return true;
}

// QUIRK: the flags UpdateGWorld returns for a world it replaced. The QuickDraw Reference names the flags but does not say which of them a
// call returns. Observed: reallocPix always; newDepth and newRowBytes when the depth or the size changed (newRowBytes also when the row
// bytes happen to stay); for a new size the pixel flag that applies, clipPix when it was passed and stretchPix otherwise, also for a
// call that passed neither, whose pixels are not kept; mapPix when the old or the new pixel map is a 32-bit (direct) one, not between
// two 8-bit ones. Pixel maps of 16 bits are taken to be like 32-bit ones (inference). A 32-bit world given its own size and depth (or
// depth 0) is replaced too: reallocPix and mapPix, a new world, its pixels kept only with clipPix or stretchPix; a world of 1, 8 or 16
// bits is left as it is and the call returns 0 (see sameWorldIsReplaced). Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2). Test: tests/src/qd_update_gworld_flags.c
static GWorldFlags updatedWorldFlags(const struct QDPort *old, const struct QDPort *fresh, GWorldFlags flags)
{
	GWorldFlags result = kReallocPix;
	Boolean newSize = old->portRect.right - old->portRect.left != fresh->portRect.right - fresh->portRect.left ||
		old->portRect.bottom - old->portRect.top != fresh->portRect.bottom - fresh->portRect.top;
	Boolean newDepth = old->pixMap.pixelSize != fresh->pixMap.pixelSize;

	if (newDepth)
		result |= kNewDepth;
	if (newDepth || newSize)
		result |= kNewRowBytes;
	if (newSize)
		result |= (flags & kClipPix) ? kClipPix : kStretchPix;
	if (old->pixMap.pixelSize > 8 || fresh->pixMap.pixelSize > 8)
		result |= kMapPix;
	return result;
}

// QUIRK: UpdateGWorld replaces a 32-bit world even when it is given its own size and depth; see updatedWorldFlags.
static Boolean sameWorldIsReplaced(const struct QDPort *old)
{
	return old->pixMap.pixelSize == 32;
}

GWorldFlags UpdateGWorld(GWorldPtr *world, short depth, const Rect *bounds, CTabHandle ctab, GDHandle gd, GWorldFlags flags)
{
	if (!world || !*world || !bounds) { gQDError = paramErr; return kGwFlagErr; }
	struct QDPort *old = PORT_FROM(*world);
	short oldDepth = old->pixMap.pixelFormat == 0x42475241 ? 0 : old->pixMap.pixelSize;
	if (depth == 0 && old->pixMap.pixelSize == 32) depth = oldDepth;
	Rect ob = old->portRect;
	// The world keeps the byte order of its pixels: the replacement is little-endian when the world is, and a
	// world that is not becomes so when the flags ask for it. (Universal Binary Programming Guidelines, "GWorlds".)
	Boolean oldNative = old->pixMap.pixelFormat == k32BGRAPixelFormat || old->pixMap.pixelFormat == k16LE555PixelFormat;
	Boolean native = oldNative || (flags & kNativeEndianPixMap) != 0;
	if (depth == oldDepth && native == oldNative && bounds->right - bounds->left == ob.right - ob.left
			&& bounds->bottom - bounds->top == ob.bottom - ob.top && !sameWorldIsReplaced(old)) {
		GWorldFlags result = 0;
		if (!gd && adoptTable(old, ctab, (flags & (kClipPix | kStretchPix)) != 0))
			result = kMapPix;
		gQDError = noErr;
		return result;
	}
	GWorldPtr fresh = NULL;
	if (QDNewWorldAt(&fresh, depth, bounds, ctab, gd, native ? kNativeEndianPixMap : 0) != noErr) return kGwFlagErr;
	if (flags & (kClipPix | kStretchPix)) {
		Rect src = old->portRect, dst = PORT_FROM(fresh)->portRect;
		if (flags & kClipPix) {
			int w = src.right - src.left < dst.right - dst.left ? src.right - src.left : dst.right - dst.left;
			int h = src.bottom - src.top < dst.bottom - dst.top ? src.bottom - src.top : dst.bottom - dst.top;
			src.right = src.left + w; src.bottom = src.top + h;
			dst.right = dst.left + w; dst.bottom = dst.top + h;
		}
		GrafPtr save = gCurrentPort;
		gCurrentPort = NULL; // no clip: the copy is not drawing into a port
		CopyBits((const BitMap *) &old->pixMap, (const BitMap *) &PORT_FROM(fresh)->pixMap, &src, &dst, kSrcCopy, NULL);
		gCurrentPort = save;
	}
	if (gCurrentPort == (GrafPtr) old) gCurrentPort = (GrafPtr) fresh;
	GWorldFlags result = updatedWorldFlags(old, PORT_FROM(fresh), flags);
	DisposeGWorld(*world);
	*world = fresh;
	gQDError = noErr;
	return result;
}

#include "QDRecord.inc"

void QDRecordCopyBits(struct QDPort *s, struct QDPort *d, const Rect *src, const Rect *dst, short mode)
{
	if (recording(d) && s && src && dst) rec_copybits(d, s, src, dst, mode);
}


// ---------------------------------------------------------------- window ports and the display depth

// A copy of a color table in a handle of its own, or NULL.
// The bytes of a color table: the header and ctSize + 1 entries (Inside Macintosh: Imaging With QuickDraw, "ColorTable"). The table
// says its own size; the handle that holds it may be one the Memory Manager of this process did not make (the heap of a classic
// program), whose size GetHandleSize cannot tell.
static size_t colorTableBytes(CTabHandle t)
{
	short last = (*t)->ctSize;
	if (last < 0)
		last = -1;
	if (last > 255)
		last = 255;
	return offsetof(ColorTable, ctTable) + (size_t) (last + 1) * sizeof(ColorSpec);
}

CTabHandle QDCopyColorTable(CTabHandle source)
{
	if (!source || !*source)
		return NULL;
	size_t size = colorTableBytes(source);
	CTabHandle copy = (CTabHandle) _RecordNewMMHandle(size);
	if (copy)
		memcpy(*copy, *source, size);
	return copy;
}

// Gives a port the pixel format of another pixel map (depth, type, components, table), keeping what its pixels show as
// well as the format allows: every pixel is read as a color and stored again in the new format. The rows of the new
// pixels are padded the way ports make them. Returns false, leaving the port as it was, when the memory is not there.
Boolean QDPortConvert(struct QDPort *p, const PixMap *format)
{
	Boolean wasMapped = p->screenMapped;

	// A port that has the display's memory laid out for it keeps that layout: its pixels are the display's rectangle, which a window larger
	// than the display (that has no pixels of its own) could not be given at the size of its own rectangle
	int width = wasMapped ? p->pixMap.bounds.right - p->pixMap.bounds.left : p->portRect.right - p->portRect.left;
	int height = wasMapped ? p->pixMap.bounds.bottom - p->pixMap.bounds.top : p->portRect.bottom - p->portRect.top;
	size_t rowBytes = wasMapped ? QDScreenRowBytes((size_t) width, format->pixelSize) : QDPortRowBytes((size_t) width, format->pixelSize);
	Boolean byMmap = false;
	// (an offscreen world's pixel image is a block of the Memory Manager, a window's a record: see QDWorldPixelsNew)
	Ptr pixels = p->isWindowPort || p->embedded ? _RecordNewPtr(rowBytes * (size_t) height) : QDWorldPixelsNew(rowBytes * (size_t) height);
	if (!pixels && wasMapped) {
		void *region = mmap(NULL, rowBytes * (size_t) height, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);

		if (region != MAP_FAILED) {
			pixels = region;
			byMmap = true;
		}
	}
	if (!pixels)
		return false;
	struct QDPort target = *p;
	target.pixMap.pixelType = format->pixelType;
	target.pixMap.pixelSize = format->pixelSize;
	target.pixMap.cmpCount = format->cmpCount;
	target.pixMap.cmpSize = format->cmpSize;
	target.pixMap.pixelFormat = format->pixelFormat;
	target.pixMap.pmTable = format->pmTable;
	target.pixels = pixels;
	target.rowBytes = rowBytes;
	target.pixMap.baseAddr = pixels;
	for (int y = p->pixMap.bounds.top; y < p->pixMap.bounds.bottom; y++)
		for (int x = p->pixMap.bounds.left; x < p->pixMap.bounds.right; x++) {
			RGBColor c;
			if (surf_get(p, x, y, &c))
				surf_put(&target, x, y, c);
		}
	QDPortFreePixels(p);
	p->ownsPixels = true;
	p->screenMapped = wasMapped;
	p->screenMappedByMmap = byMmap;
	p->pixels = pixels;
	p->length = rowBytes * (size_t) height;
	p->rowBytes = rowBytes;
	p->pixMap = target.pixMap;
	p->pixMap.rowBytes = (short) (0x8000 | (rowBytes & 0x3FFF));
	QDPortSyncBitMapView(p);
	if (wasMapped)
		QDPortUpdateScreenMapping(p);
	return true;
}

// The ports that are shown on the screen all change to the pixel format and are flushed, so that what is shown follows.
void QDWindowPortsConvert(const PixMap *format)
{
	for (struct QDPort *p = gPorts; p; p = p->next)
		if (p->isWindowPort && !p->pixMapOverride)
			QDPortConvert(p, format);
}

void QDWindowPortsFlush(void)
{
	for (struct QDPort *p = gPorts; p; p = p->next)
		if (p->isWindowPort)
			QDFlushPortBuffer((CGrafPtr) p, NULL);
	// a palette, gamma or depth change: the windows of a classic program are composed into the screen's memory again
	_QDWindowPortsShownChanged();
}

uint64_t QDNow(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t) ts.tv_sec * 1000000000u + (uint64_t) ts.tv_nsec;
}

extern struct elf_calls *_elfcalls;

// Whether nothing was written into the pixels of the port since the last look, which the system can tell without reading them
// (memory_written of elfcalls.h); false when something was or it cannot tell.
static Boolean portPixelsNotWritten(const struct QDPort *p)
{
	return _elfcalls != NULL && _elfcalls->memory_written != NULL && _elfcalls->memory_written(p->pixels, p->length) == 0;
}

// Whether the pixels of a window port are as they were at the last periodic flush that found them changed (flushShadow). When they
// are, flushing them again shows the same, so it is not done. Otherwise the pixels are kept, to compare with next time.
// The pixels are compared only when they may have been written since the last look: a whole screen of them, for each window, at
// every pass of the event loop is what an emulated program that waits for its input would otherwise spend most of its time on.
// The look comes before the comparison, so that a write made during it counts for the next one.
static Boolean portPixelsUnchanged(struct QDPort *p)
{
	if (p->pixels == NULL || p->length == 0)
		return false;
	if (p->flushShadowValid && p->flushShadow != NULL && p->flushShadowLength == p->length) {
		if (portPixelsNotWritten(p))
			return true;
		const uint32_t *a = (const uint32_t *) p->pixels, *b = (const uint32_t *) p->flushShadow;
		size_t words = p->length / 4, i = 0;
		if ((((uintptr_t) a | (uintptr_t) b | p->length) & 3) == 0) {
			for (; i + 4 <= words; i += 4)
				if ((a[i] ^ b[i]) | (a[i + 1] ^ b[i + 1]) | (a[i + 2] ^ b[i + 2]) | (a[i + 3] ^ b[i + 3]))
					break;
			if (i + 4 > words) {
				for (; i < words; i++)
					if (a[i] != b[i])
						break;
				if (i == words)
					return true;
			}
		} else if (memcmp(p->pixels, p->flushShadow, p->length) == 0) {
			return true;
		}
	}
	return false;
}

// Keeps the pixels of a window port that was just flushed, for portPixelsUnchanged
static void portRememberPixels(struct QDPort *p)
{
	if (p->pixels == NULL || p->length == 0)
		return;
	if (p->flushShadow == NULL || p->flushShadowLength != p->length) {
		free(p->flushShadow);
		p->flushShadow = malloc(p->length);
		p->flushShadowLength = p->flushShadow != NULL ? p->length : 0;
	}
	if (p->flushShadow != NULL) {
		memcpy(p->flushShadow, p->pixels, p->length);
		p->flushShadowValid = true;
	}
}

// The back buffers of the window ports are flushed each time through the event loop (the documentation of QDFlushPortBuffer):
// the Event Manager calls this when the program asks for events. Flushed are the ports that QuickDraw drew into, the
// ones with a dirty region (PortChanged, QDSetDirtyRegion, UnlockPortBits after LockPortBits), and the ones whose pixels the
// program was given the address of (GetPortPixMap, LockPixels), which it may write without any call that says so, and the
// ones whose pixels are laid out as the display's memory (the window ports of the classic launcher), whose address a program
// reads from the port's record without any call at all: those are flushed at most once in a sixtieth of a second, which is
// as often as a display shows a picture.
// (GUESS: the sixtieth of a second; the documentation gives no bound.)
Boolean _QDFlushDirtyPorts(void)
{
	uint64_t now = QDNow();
	Boolean deferred = false;
	for (struct QDPort *p = gPorts; p; p = p->next) {
		// a redirected port is not flushed (QDFlushPortBuffer): changed stays set until its own bits are back
		if (!p->isWindowPort || p->pixMapOverride || p->bitsRedirected)
			continue;
		Boolean dirty = p->changed || (p->dirtyRgn != NULL && !EmptyRgn(p->dirtyRgn));
		if (dirty) {
			QDFlushPortBuffer((CGrafPtr) p, NULL);
		} else if ((p->exposed || p->screenMapped) && now - p->lastFlush >= 16000000u) {
			// pixels that the program may have written without telling: flushed when they differ from what the last such flush showed
			if (portPixelsUnchanged(p)) {
				p->lastFlush = now;
			} else {
				QDFlushPortBuffer((CGrafPtr) p, NULL);
				portRememberPixels(p);
				if (QDPortBitsAreScreenMemory())
					p->composeArea = p->portRect; // (QDWindowPortsComposeOnScreen)
			}
		} else if (p->exposed || p->screenMapped) {
			deferred = true;
		}
	}
	return deferred;
}

// The Window Manager, which knows the order of the windows, tells QuickDraw which part of a window port is shown (the content less the
// windows in front of it): a pixel written into the screen's memory belongs to the window that shows that place (see
// QDWindowPortsTakeScreenWrites). The region is new, in the port's coordinates with the top left of the port at (0, 0), and the caller
// disposes of it; NULL: all of the port is shown. Not set: the ports are not clipped.
static RgnHandle (*gShownRegionProc)(CGrafPtr port);

// (CoreGraphics) what the program wrote into the screen's memory in an area is given to the windows now (see QDPorts.c)
extern CGError _CGSDisplayCollectFramebufferDamage(CGDirectDisplayID display, CGRect area);

void _QDSetPortShownRegionProc(RgnHandle (*proc)(CGrafPtr port))
{
	gShownRegionProc = proc;
}

// The pixels a program wrote into the screen's memory (rows of `screenRowBytes`, `depth` bits a pixel; `before` is the memory as it was
// before, in the same layout) in the rectangle left, top, right, bottom of the display (see screenWritesDamage in QDPorts.c) are copied
// into the pixels of each window port that shows them (not the ones a window in front covers). Only the pixels that differ from before:
// the others were not written, and the window may have drawn there since.
void QDWindowPortsTakeScreenWrites(const char *screen, const char *before, size_t screenRowBytes, size_t depth, int left, int top, int right, int bottom)
{
	size_t bytes = depth / 8;

	for (struct QDPort *p = gPorts; p != NULL; p = p->next) {
		if (!p->isWindowPort || p->pixMapOverride || p->bitsRedirected || p->pixels == NULL || (size_t) p->pixMap.pixelSize != depth)
			continue;
		int width = p->portRect.right - p->portRect.left, height = p->portRect.bottom - p->portRect.top;
		int l = left > p->globalOrigin.h ? left : p->globalOrigin.h, t = top > p->globalOrigin.v ? top : p->globalOrigin.v;
		int r = right < p->globalOrigin.h + width ? right : p->globalOrigin.h + width;
		int b = bottom < p->globalOrigin.v + height ? bottom : p->globalOrigin.v + height;

		if (r <= l || b <= t)
			continue;
		RgnHandle shown = gShownRegionProc != NULL ? gShownRegionProc((CGrafPtr) p) : NULL;
		Point at;

		if (shown != NULL && EmptyRgn(shown)) {
			DisposeRgn(shown);
			continue;
		}
		// the pixel at the port's top left: the first of its own pixels, or its place in the display-sized buffer of the port
		char *origin = QDPortOriginPixels(p);

		if (depth >= 8) {
			for (int y = t; y < b; y++) {
				const char *from = screen + (size_t) y * screenRowBytes + (size_t) l * bytes;
				const char *old = before + (size_t) y * screenRowBytes + (size_t) l * bytes;
				char *to = origin + (size_t) (y - p->globalOrigin.v) * p->rowBytes + (size_t) (l - p->globalOrigin.h) * bytes;

				at.v = (short) (y - p->globalOrigin.v);
				for (int x = l; x < r; x++, from += bytes, old += bytes, to += bytes) {
					at.h = (short) (x - p->globalOrigin.h);
					if (memcmp(from, old, bytes) != 0 && (shown == NULL || PtInRgn(at, shown)))
						memcpy(to, from, bytes);
				}
			}
		} else {
			// 1, 2 and 4 bits: the pixels are packed with the leftmost in the high bits, and the first pixel of the port may
			// start inside a byte (QDPortOriginSkip)
			unsigned mask = (1u << depth) - 1;
			size_t skip = QDPortOriginSkip(p);

			for (int y = t; y < b; y++)
				for (int x = l; x < r; x++) {
					size_t fromBit = (size_t) x * depth, toBit = (skip + (size_t) (x - p->globalOrigin.h)) * depth;
					unsigned shiftFrom = (unsigned) (8 - depth - fromBit % 8);
					unsigned value = ((unsigned char) screen[(size_t) y * screenRowBytes + fromBit / 8] >> shiftFrom) & mask;
					unsigned old = ((unsigned char) before[(size_t) y * screenRowBytes + fromBit / 8] >> shiftFrom) & mask;
					unsigned shift = (unsigned) (8 - depth - toBit % 8);
					unsigned char *byte = (unsigned char *) &origin[(size_t) (y - p->globalOrigin.v) * p->rowBytes + toBit / 8];

					at.v = (short) (y - p->globalOrigin.v);
					at.h = (short) (x - p->globalOrigin.h);
					if (value != old && (shown == NULL || PtInRgn(at, shown)))
						*byte = (unsigned char) ((*byte & ~(mask << shift)) | (value << shift));
				}
		}
		if (shown != NULL)
			DisposeRgn(shown);
		p->changed = true;
	}
}

// ---------------------------------------------------------------- what the windows show, in the screen's memory

// With windows of the window system a window port of a 68k program keeps its pixels in a buffer of its own, which the window system shows,
// while the program is told that the window's pixels are the screen's memory (portBits is qd.screenBits, _QDSetPortBitsAreScreen). On a
// Mac they are one memory, so a program reads back what QuickDraw drew in its windows through either, and a value it writes into the screen
// replaces a window's pixel whatever the screen held before. So what QuickDraw drew in a window during a call of the program (composeArea,
// which QDPortTakeScreenWrites notes) is copied into the screen's memory where the window is shown (gShownRegionProc) when the call is over,
// and all the windows are when what they show changed (a window moved, was shown, hidden, put in front or behind, or closed). What the
// program wrote into the screen before is taken into the windows first (QDPortTakeScreenWrites), and what is copied is then given to
// the windows as the screen's damage, which tells CoreGraphics that it is not a write of the program: the pixels go back to the window they
// came from, which has them already. Where no window is shown (the desk, the frames of the window system) the memory stays as it is.
// Reference: Inside Macintosh: Imaging With QuickDraw, "The GrafPort Record".

// Counts the changes of what the windows show (_QDWindowPortsShownChanged), and the count when the windows were last composed as a whole
static unsigned gShownGeneration = 1;
static unsigned gComposedGeneration;

void _QDWindowPortsShownChanged(void)
{
	__atomic_add_fetch(&gShownGeneration, 1, __ATOMIC_RELAXED);
}

// For the Window Manager, before it changes which window shows what (a window is shown, hidden, moved or collapsed): what the program has
// written into the screen until now belongs to the windows that are there now, not to the one that comes in front of them.
void _QDWindowPortsTakeScreenWrites(void)
{
	CGDirectDisplayID display = CGMainDisplayID();

	if (QDWindowPortsAreScreenMemory())
		_CGSDisplayCollectFramebufferDamage(display, CGRectMake(0, 0, CGDisplayPixelsWide(display), CGDisplayPixelsHigh(display)));
}

// Copies the pixels of the port in `area` (global coordinates, inside the display) that the window shows into the screen's memory
static void composePort(struct QDPort *p, const Rect *area, char *screen, size_t screenRowBytes, size_t depth)
{
	RgnHandle shown = gShownRegionProc != NULL ? gShownRegionProc((CGrafPtr) p) : NULL;
	CGDirectDisplayID display = CGMainDisplayID();
	CGRect global = CGRectMake(area->left, area->top, area->right - area->left, area->bottom - area->top);
	Rect local = *area, bounds;
	Boolean whole;

	OffsetRect(&local, (short) -p->globalOrigin.h, (short) -p->globalOrigin.v);
	if (shown != NULL) {
		// the part of the area the window shows: copied a row at a time when it is a rectangle, else a pixel at a time
		RgnHandle part = NewRgn();

		if (part == NULL) {
			DisposeRgn(shown);
			return;
		}
		RectRgn(part, &local);
		SectRgn(shown, part, shown);
		DisposeRgn(part);
		if (EmptyRgn(shown)) {
			DisposeRgn(shown);
			return;
		}
		GetRegionBounds(shown, &bounds);
		whole = IsRegionRectangular(shown);
	} else {
		bounds = local;
		whole = true;
	}
	// what the program wrote there before is the window's first
	_CGSDisplayCollectFramebufferDamage(display, global);

	char *origin = QDPortOriginPixels(p);
	size_t bytes = depth / 8, skip = depth < 8 ? QDPortOriginSkip(p) : 0;
	unsigned mask = (1u << (depth < 8 ? depth : 0)) - 1;
	Point at;

	for (int y = bounds.top; y < bounds.bottom; y++) {
		char *to = screen + (size_t) (y + p->globalOrigin.v) * screenRowBytes;
		const char *from = origin + (size_t) y * p->rowBytes;

		at.v = (short) y;
		if (depth >= 8 && whole) {
			memcpy(to + (size_t) (bounds.left + p->globalOrigin.h) * bytes, from + (size_t) bounds.left * bytes,
				(size_t) (bounds.right - bounds.left) * bytes);
			continue;
		}
		for (int x = bounds.left; x < bounds.right; x++) {
			at.h = (short) x;
			if (!whole && !PtInRgn(at, shown))
				continue;
			if (depth >= 8) {
				memcpy(to + (size_t) (x + p->globalOrigin.h) * bytes, from + (size_t) x * bytes, bytes);
			} else {
				size_t fromBit = (skip + (size_t) x) * depth, toBit = (size_t) (x + p->globalOrigin.h) * depth;
				unsigned value = ((unsigned char) from[fromBit / 8] >> (8 - depth - fromBit % 8)) & mask;
				unsigned shift = (unsigned) (8 - depth - toBit % 8);
				unsigned char *byte = (unsigned char *) &to[toBit / 8];

				*byte = (unsigned char) ((*byte & ~(mask << shift)) | (value << shift));
			}
		}
	}
	if (shown != NULL)
		DisposeRgn(shown);
	// not a write of the program: the pixels are the window's own
	_CGSDisplayCollectFramebufferDamage(display, global);
}

// For the Window Manager: whether the window ports' portBits is the screen's memory with windows of the window system, so that the windows
// share the screen as on a Mac (MacWindows.c, sharesScreen)
Boolean _QDWindowPortsShareScreen(void)
{
	return QDPortBitsAreScreenMemory();
}

// Called after each call of a 68k program with windows of the window system (the classic launcher): see above. Says whether anything was
// composed.
Boolean _QDWindowPortsComposeOnScreen(void)
{
	if (!QDWindowPortsAreScreenMemory())
		return false;
	// Most calls of a program draw nothing: the display is asked for its memory only when there is something to compose
	unsigned generation = __atomic_load_n(&gShownGeneration, __ATOMIC_RELAXED);
	Boolean all = generation != gComposedGeneration, composed = false;
	Boolean wanted = all;

	for (struct QDPort *p = gPorts; p != NULL && !wanted; p = p->next)
		wanted = p->isWindowPort && !EmptyRect(&p->composeArea);
	if (!wanted)
		return false;
	CGDirectDisplayID display = CGMainDisplayID();
	char *screen = CGDisplayBaseAddress(display);
	size_t screenRowBytes = CGDisplayBytesPerRow(display), depth = CGDisplayBitsPerPixel(display);
	int width = (int) CGDisplayPixelsWide(display), height = (int) CGDisplayPixelsHigh(display);

	if (screen == NULL || screenRowBytes == 0 || width <= 0 || height <= 0)
		return false;
	gComposedGeneration = generation;
	for (struct QDPort *p = gPorts; p != NULL; p = p->next) {
		if (!p->isWindowPort)
			continue;
		Rect drawn = all ? p->portRect : p->composeArea;

		SetRect(&p->composeArea, 0, 0, 0, 0);
		if (p->pixMapOverride || p->bitsRedirected || !p->screenMapped || p->pixels == NULL || (size_t) p->pixMap.pixelSize != depth
			|| EmptyRect(&drawn))
			continue;
		// the drawn part in global coordinates, on the display
		Rect area = drawn, screenRect = { 0, 0, (short) height, (short) width };

		OffsetRect(&area, (short) (p->globalOrigin.h - p->portRect.left), (short) (p->globalOrigin.v - p->portRect.top));
		if (!SectRect(&area, &screenRect, &area))
			continue;
		composePort(p, &area, screen, screenRowBytes, depth);
		composed = true;
	}
	return composed;
}

// The window ports that QuickDraw drew into or that have a dirty region, and no others, flushed now (the program of the classic launcher
// reads the screen's memory after a call that drew, and the screen shows the ports' buffers once they are flushed)
Boolean _QDFlushChangedPorts(void)
{
	Boolean flushed = false;
	for (struct QDPort *p = gPorts; p; p = p->next) {
		if (!p->isWindowPort || p->pixMapOverride || p->bitsRedirected)
			continue;
		if (p->changed || (p->dirtyRgn != NULL && !EmptyRgn(p->dirtyRgn))) {
			QDFlushPortBuffer((CGrafPtr) p, NULL);
			flushed = true;
		}
	}
	return flushed;
}

#endif /* !__LP64__ */

