/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The bridge between QuickDraw ports and Quartz (32-bit only, as on macOS): a Quartz context over a port's
// pixels, and the conversion between a port's local coordinates and the screen's global ones.
#ifndef __LP64__

#include <CoreGraphics/CoreGraphics.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "QDPortPrivate.h"

enum {
	kBGRAPixelFormat = 0x42475241, // 'BGRA': the display depth, the first byte in memory is blue
	kRowBytesFlag = 0x8000
};

// The part of the port's rectangle, in the port's coordinates, that has pixels: all of it for a port with pixels of its own, the part
// that is on the display for one that has the display's memory laid out for it (see QDPortOriginPixels). False when there is none.
static Boolean portPixelArea(const struct QDPort *port, Rect *area) {
	Boolean mapped = port->bitsRedirected ? port->ownBits.screenMapped : port->screenMapped;
	const PixMap *map = port->bitsRedirected ? &port->ownBits.pixMap : &port->pixMap;

	*area = port->portRect;
	if (!mapped)
		return true;
	return SectRect(&port->portRect, &map->bounds, area);
}

// The bitmap layout of the port's pixels for Quartz: the 32-bit ports are premultiplied ARGB, big-endian
// (the alpha first in memory) or, at the display depth, BGRA, which is the little-endian ARGB value. A 16-bit port (1-5-5-5)
// has no bitmap layout that Quartz draws in: its context is made over a 32-bit copy (see IndexedShadow).
static CGContextRef createPortContext(struct QDPort *port) {
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	if (space == NULL)
		return NULL;
	// The context draws into the pixels the port has. A window that is partly or wholly off the display, or larger than it, has the
	// display's memory laid out for it and pixels only for the part on the display; a context of the whole rectangle would address
	// memory past it (or before it), so the context covers that part and its coordinates are moved to follow the port's.
	size_t width = (size_t) (port->portRect.right - port->portRect.left);
	size_t height = (size_t) (port->portRect.bottom - port->portRect.top);
	Rect area;
	Boolean hasPixels = portPixelArea(port, &area);
	size_t depthBytes = 4;
	char *data = QDPortOriginPixels(port);
	size_t left = 0, top = 0, areaWidth = width, areaHeight = height;
	if (!hasPixels) {
		// nothing of the port is on the display: what is drawn goes to a pixel of the context's own
		data = NULL;
		left = 0;
		top = height > 0 ? height - 1 : 0;
		areaWidth = 1;
		areaHeight = 1;
	} else if (area.left != port->portRect.left || area.top != port->portRect.top || area.right != port->portRect.right
			|| area.bottom != port->portRect.bottom) {
		left = (size_t) (area.left - port->portRect.left);
		top = (size_t) (area.top - port->portRect.top);
		areaWidth = (size_t) (area.right - area.left);
		areaHeight = (size_t) (area.bottom - area.top);
		data += (ptrdiff_t) top * (ptrdiff_t) port->rowBytes + (ptrdiff_t) (left * depthBytes);
	}
	CGContextRef context;
	if (port->pixMap.pixelFormat == kBGRAPixelFormat) {
		context = CGBitmapContextCreate(data, areaWidth, areaHeight, 8, data != NULL ? port->rowBytes : 0, space,
				kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	} else {
		context = CGBitmapContextCreate(data, areaWidth, areaHeight, 8, data != NULL ? port->rowBytes : 0, space,
				kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedFirst);
	}
	CGColorSpaceRelease(space);
	// The coordinates are the port's: x is the local x, y runs up from the port's bottom edge. The context's rows start at the local
	// row `top`, so its bottom edge is `height - top - areaHeight` rows above the port's.
	if (context != NULL && (left != 0 || top + areaHeight != height))
		CGContextTranslateCTM(context, -(CGFloat) left, -(CGFloat) (height - top - areaHeight));
	return context;
}

// An indexed window port (the window of a program of the classic launcher on a display of 1 to 8 bits, the pixels being indices into the
// display's color table, or levels of gray) has no pixels Quartz can draw in. Its context draws in a 32-bit copy of the port's rectangle, made with the
// colors of the port's color table; QDEndCGContext() gives each pixel that the drawing changed the nearest color of the table, as the
// drawing of QuickDraw does, and leaves the others as they were, so that their indices are not rewritten with a near color's. A pixel
// is one the drawing changed when it differs from the copy as it was made (`original`), not from the port's pixel at the end: QuickDraw
// may have drawn in the port while the context was out, and that drawing is to stay.
// This is for the window ports of the programs of the classic launcher, which can set the screen to 8 bits; the window of a Mac OS X
// program has 32-bit pixels. An offscreen world of 8 bits keeps having no Quartz context (see QDBeginCGContext).
static struct IndexedShadow {
	CGContextRef context;
	struct QDPort *port;
	uint32_t *pixels;
	uint32_t *original;  // the pixels as they were when the context was made
	size_t width, height;
	Boolean direct16;   // a 16-bit port: its pixels are 1-5-5-5, not indices
} gShadows[16];

// The pixel value at x, y of an indexed port whose first pixel is origin, and the same stored
static unsigned pixelAt(const struct QDPort *port, const uint8_t *origin, size_t x, size_t y) {
	unsigned depth = (unsigned) port->pixMap.pixelSize;
	const uint8_t *row = origin + y * port->rowBytes;
	if (depth == 8)
		return row[x];
	size_t bit = (x + QDPortOriginSkip(port)) * depth;
	return (row[bit / 8] >> (8 - depth - bit % 8)) & ((1u << depth) - 1);
}

static void setPixelAt(const struct QDPort *port, uint8_t *origin, size_t x, size_t y, unsigned value) {
	unsigned depth = (unsigned) port->pixMap.pixelSize;
	uint8_t *row = origin + y * port->rowBytes;
	if (depth == 8) {
		row[x] = (uint8_t) value;
		return;
	}
	size_t bit = (x + QDPortOriginSkip(port)) * depth;
	unsigned shift = 8 - depth - (unsigned) (bit % 8), mask = ((1u << depth) - 1) << shift;
	row[bit / 8] = (uint8_t) ((row[bit / 8] & ~mask) | ((value << shift) & mask));
}

// A 16-bit port's pixel as the 32-bit one of the shadow and back. The 1-5-5-5 value is in the port's byte order; each 5-bit field is
// widened by repeating its top bits, so that full intensity is 255 and the conversion back gives the same field.
static uint16_t pixel16At(const struct QDPort *port, const uint8_t *row, size_t x) {
	return port->pixMap.pixelFormat == 0x4C353535 ? (uint16_t) (row[2 * x] | row[2 * x + 1] << 8)
		: (uint16_t) (row[2 * x] << 8 | row[2 * x + 1]);
}

static void setPixel16At(const struct QDPort *port, uint8_t *row, size_t x, uint16_t v) {
	if (port->pixMap.pixelFormat == 0x4C353535) {
		row[2 * x] = (uint8_t) (v & 0xFF);
		row[2 * x + 1] = (uint8_t) (v >> 8);
	} else {
		row[2 * x] = (uint8_t) (v >> 8);
		row[2 * x + 1] = (uint8_t) (v & 0xFF);
	}
}

static uint32_t widen555(uint16_t v) {
	uint32_t r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
	return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static uint16_t narrow555(uint32_t c) {
	return (uint16_t) ((((c >> 19) & 31) << 10) | (((c >> 11) & 31) << 5) | ((c >> 3) & 31));
}

static uint32_t packColor(RGBColor c) {
	return 0xFF000000u | (uint32_t) (c.red >> 8) << 16 | (uint32_t) (c.green >> 8) << 8 | (c.blue >> 8);
}

// The pixels of the port as 32-bit ones (premultiplied ARGB in the byte order of the machine, as the context's bitmap says)
static uint32_t *createIndexedShadow(struct QDPort *port, size_t width, size_t height) {
	uint32_t palette[256];
	unsigned count = 1u << port->pixMap.pixelSize;
	for (unsigned i = 0; i < count; i++) {
		RGBColor c = { 0, 0, 0 };
		QDPortIndexedColor(port, i, &c);
		palette[i] = packColor(c);
	}
	uint32_t *pixels = calloc(width * height, 4);
	if (pixels == NULL)
		return NULL;
	Rect area;
	if (!portPixelArea(port, &area))
		return pixels;
	const uint8_t *from = (const uint8_t *) QDPortOriginPixels(port);
	for (size_t y = (size_t) (area.top - port->portRect.top); y < (size_t) (area.bottom - port->portRect.top); y++)
		for (size_t x = (size_t) (area.left - port->portRect.left); x < (size_t) (area.right - port->portRect.left); x++)
			pixels[y * width + x] = palette[pixelAt(port, from, x, y)];
	return pixels;
}

static CGContextRef createIndexedContext(struct QDPort *port, struct IndexedShadow *shadow) {
	size_t width = (size_t) (port->portRect.right - port->portRect.left);
	size_t height = (size_t) (port->portRect.bottom - port->portRect.top);
	if (width == 0 || height == 0)
		return NULL;
	Boolean direct16 = port->pixMap.pixelSize == 16;
	uint32_t *pixels = NULL;
	if (direct16) {
		pixels = malloc(width * height * 4);
		if (pixels != NULL) {
			const uint8_t *from = (const uint8_t *) QDPortOriginPixels(port);
			for (size_t y = 0; y < height; y++)
				for (size_t x = 0; x < width; x++)
					pixels[y * width + x] = widen555(pixel16At(port, from + y * port->rowBytes, x));
		}
	} else
		pixels = createIndexedShadow(port, width, height);
	if (pixels == NULL)
		return NULL;
	uint32_t *original = malloc(width * height * 4);
	if (original == NULL) {
		free(pixels);
		return NULL;
	}
	memcpy(original, pixels, width * height * 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = space ? CGBitmapContextCreate(pixels, width, height, 8, width * 4, space,
			kCGBitmapByteOrder32Host | kCGImageAlphaPremultipliedFirst) : NULL;
	CGColorSpaceRelease(space);
	if (context == NULL) {
		free(original);
		free(pixels);
		return NULL;
	}
	*shadow = (struct IndexedShadow) { context, port, pixels, original, width, height, direct16 };
	return context;
}

// Puts what the context drew into a 16-bit port: every pixel that differs from its value when the shadow was made
static void commitDirect16Shadow(struct IndexedShadow *shadow) {
	struct QDPort *port = shadow->port;
	uint8_t *to = (uint8_t *) QDPortOriginPixels(port);
	for (size_t y = 0; y < shadow->height; y++) {
		uint8_t *row = to + y * port->rowBytes;
		for (size_t x = 0; x < shadow->width; x++) {
			uint32_t color = shadow->pixels[y * shadow->width + x];
			if (color != shadow->original[y * shadow->width + x])
				setPixel16At(port, row, x, narrow555(color));
		}
	}
	port->changed = true;
}

// Puts what the context drew into the port's pixels: every pixel that is not the color of its own index any more
static void commitIndexedShadow(struct IndexedShadow *shadow) {
	struct QDPort *port = shadow->port;
	if (shadow->direct16) {
		commitDirect16Shadow(shadow);
		return;
	}
	uint8_t *to = (uint8_t *) QDPortOriginPixels(port);
	uint32_t lastColor = 0;
	unsigned lastIndex = 0;
	Boolean haveLast = false;
	Rect area;
	if (!portPixelArea(port, &area)) {
		port->changed = true;
		return;
	}
	for (size_t y = (size_t) (area.top - port->portRect.top); y < (size_t) (area.bottom - port->portRect.top); y++)
		for (size_t x = (size_t) (area.left - port->portRect.left); x < (size_t) (area.right - port->portRect.left); x++) {
			uint32_t color = shadow->pixels[y * shadow->width + x];
			if (color == shadow->original[y * shadow->width + x])
				continue;
			if (!haveLast || color != lastColor) {
				RGBColor c = { (unsigned short) (((color >> 16) & 0xFF) * 257), (unsigned short) (((color >> 8) & 0xFF) * 257),
					(unsigned short) ((color & 0xFF) * 257) };
				lastIndex = QDPortNearestIndex(port, c);
				lastColor = color;
				haveLast = true;
			}
			setPixelAt(port, to, x, y, lastIndex);
		}
	port->changed = true;
}

// Reads the port's pixels into a shadow, as when it was made
static void reloadShadow(struct IndexedShadow *shadow) {
	struct QDPort *port = shadow->port;
	size_t width = shadow->width, height = shadow->height;
	if (width != (size_t) (port->portRect.right - port->portRect.left) ||
			height != (size_t) (port->portRect.bottom - port->portRect.top))
		return;
	if (shadow->direct16) {
		const uint8_t *from = (const uint8_t *) QDPortOriginPixels(port);
		for (size_t y = 0; y < height; y++)
			for (size_t x = 0; x < width; x++)
				shadow->pixels[y * width + x] = widen555(pixel16At(port, from + y * port->rowBytes, x));
	} else {
		uint32_t *pixels = createIndexedShadow(port, width, height);
		if (pixels == NULL)
			return;
		memcpy(shadow->pixels, pixels, width * height * 4);
		free(pixels);
	}
	memcpy(shadow->original, shadow->pixels, width * height * 4);
}

// The contexts that QDBeginCGContext() gave out, with the port rectangle position that their coordinates follow:
// SyncCGContextOriginWithPort() moves them when the port's origin changed (SetOrigin).
static struct ContextOrigin {
	CGContextRef context;
	short left, top;
} gContexts[16];
static pthread_mutex_t gContextsLock = PTHREAD_MUTEX_INITIALIZER;

// Whether the port's pixels are the screen's: a window port, or a port that has the main device's pixel map (the Window
// Manager port on the classic screen, or a port given qd.screenBits). Only a world with pixels of its own is offscreen.
static Boolean portIsOnScreen(const struct QDPort *port) {
	if (port->isWindowPort)
		return true;
	GDHandle device = GetMainDevice();
	if (device == NULL || *device == NULL || (*device)->gdPMap == NULL || *(*device)->gdPMap == NULL)
		return false;
	const void *screen = (*(*device)->gdPMap)->baseAddr;
	return screen != NULL && port->pixels == screen;
}

// Applies the position of the port rectangle to the context's coordinates: x is the local x and y runs up from the
// port's bottom edge, which the context is created with, shifted by the local y of the port's top. Observed black-box
// on Mac OS X 10.14.4 (tier 2): in a port with the rectangle 200,100,206,104 the point (100, -200) is the lower left
// corner of the port, and in a port after SetOrigin(5, 7) it is (5, -7); see tests/src/qd_cgcontext_origin.c.
static void followPort(CGContextRef context, struct QDPort *port, short oldLeft, short oldTop) {
	CGContextTranslateCTM(context, (CGFloat) (oldLeft - port->portRect.left), (CGFloat) (port->portRect.top - oldTop));
}

// A Quartz context that draws into the port. Its coordinates are those of the port's rectangle: x is the local
// x, y runs up with the port's lower left corner at y = -(local y of the top). The port is flushed when the context is
// given back with QDEndCGContext().
OSStatus QDBeginCGContext(CGrafPtr inPort, CGContextRef *outContext) {
	return QDBeginCGContextIn(inPort, outContext, NULL);
}

// QDBeginCGContext for a caller that draws only in `area` of the port (in the port's coordinates; NULL: anywhere in it): what the
// program wrote into the screen's memory is applied to that part first
OSStatus QDBeginCGContextIn(CGrafPtr inPort, CGContextRef *outContext, const Rect *area) {
	if (outContext == NULL)
		return paramErr;
	*outContext = NULL;
	if (inPort == NULL || !QDPortIsLive(PORT_FROM(inPort)))
		return paramErr;
	struct QDPort *port = PORT_FROM(inPort);
	QDPortTakeScreenWrites(port, area);
	// The 8-bit gray ports have no Quartz context: Quartz draws 0 as black, these ports have it white. The 8-bit ports that have
	// a color table (window ports and offscreen worlds) are given one over a copy in 32 bits (see IndexedShadow), and so are the
	// ports on the screen of 1, 2 and 4 bits (the screen of a classic program).
	struct IndexedShadow shadow = { 0 };
	CGContextRef context;
	if (port->pixMap.pixelSize == 16) {
		context = createIndexedContext(port, &shadow);
	} else if (port->pixMap.pixelSize < 8) {
		// QUIRK: an offscreen world of 1, 2 or 4 bits has no context, and the error is paramErr (so the Appearance drawing calls,
		// which draw through this function, return paramErr there and draw nothing). Not documented. Evidence: black-box
		// observation on Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/qd_cgcontext_offscreen_indexed.c
		if (!portIsOnScreen(port))
			return paramErr;
		context = createIndexedContext(port, &shadow);
	} else if (port->pixMap.pixelSize == 8) {
		if (port->pixMap.pmTable == NULL || *port->pixMap.pmTable == NULL)
			return cDepthErr;
		context = createIndexedContext(port, &shadow);
	} else
		context = createPortContext(port);
	if (context == NULL)
		return memFullErr;
	followPort(context, port, 0, 0);
	pthread_mutex_lock(&gContextsLock);
	for (size_t i = 0; i < sizeof(gContexts) / sizeof(gContexts[0]); i++)
		if (gContexts[i].context == NULL) {
			gContexts[i].context = context;
			gContexts[i].left = port->portRect.left;
			gContexts[i].top = port->portRect.top;
			break;
		}
	if (shadow.context != NULL)
		for (size_t i = 0; i < sizeof(gShadows) / sizeof(gShadows[0]); i++)
			if (gShadows[i].context == NULL) {
				gShadows[i] = shadow;
				break;
			}
	pthread_mutex_unlock(&gContextsLock);
	port->lockCount++;
	*outContext = context;
	return noErr;
}

// The older form of QDBeginCGContext: the context is the caller's, who releases it with CGContextRelease before the port is
// resized or disposed of, as its pixels are replaced. SyncCGContextOriginWithPort does not know these contexts (paramErr).
// No end call could copy a shadow back, so only 32-bit ports are served. The caller then holds the port's pixels.
OSStatus CreateCGContextForPort(CGrafPtr inPort, CGContextRef *outContext) {
	if (outContext == NULL)
		return paramErr;
	*outContext = NULL;
	if (inPort == NULL || !QDPortIsLive(PORT_FROM(inPort)))
		return paramErr;
	struct QDPort *port = PORT_FROM(inPort);
	if (port->pixMap.pixelSize != 32)
		return port->pixMap.pixelSize < 8 ? paramErr : cDepthErr;
	QDPortTakeScreenWrites(port, NULL);
	CGContextRef context = createPortContext(port);
	if (context == NULL)
		return memFullErr;
	followPort(context, port, 0, 0);
	port->exposed = true;
	*outContext = context;
	return noErr;
}

// Flushes what the context drew (QDFlushPortBuffer) and releases the context.
OSStatus QDEndCGContext(CGrafPtr inPort, CGContextRef *inoutContext) {
	if (inPort == NULL || !QDPortIsLive(PORT_FROM(inPort)) || inoutContext == NULL || *inoutContext == NULL)
		return paramErr;
	struct QDPort *port = PORT_FROM(inPort);
	struct IndexedShadow shadow = { 0 };
	pthread_mutex_lock(&gContextsLock);
	for (size_t i = 0; i < sizeof(gContexts) / sizeof(gContexts[0]); i++)
		if (gContexts[i].context == *inoutContext)
			gContexts[i].context = NULL;
	for (size_t i = 0; i < sizeof(gShadows) / sizeof(gShadows[0]); i++)
		if (gShadows[i].context == *inoutContext) {
			shadow = gShadows[i];
			gShadows[i].context = NULL;
		}
	pthread_mutex_unlock(&gContextsLock);
	CGContextFlush(*inoutContext);
	if (shadow.context != NULL) {
		commitIndexedShadow(&shadow);
		free(shadow.original);
		free(shadow.pixels);
	}
	CGContextRelease(*inoutContext);
	*inoutContext = NULL;
	if (port->lockCount > 0)
		port->lockCount--;
	QDFlushPortBuffer(inPort, NULL);
	// what the context drew is a drawing call of its own, which ends here (QDScreenDrawingEnd)
	QDScreenDrawingBegin();
	QDScreenDrawingEnd();
	return noErr;
}

// A context of a port with fewer than 32 bits draws into a copy, which is put into the port when the context is given back and would
// cover what QuickDraw drew there meanwhile. A caller that lets QuickDraw draw into the port while it holds a context calls this
// before and after: what the contexts drew so far goes into the port, and their copies take the port's pixels again.
void QDSynchronizeCGContexts(CGrafPtr port) {
	if (port == NULL || !QDPortIsLive(PORT_FROM(port)))
		return;
	pthread_mutex_lock(&gContextsLock);
	for (size_t i = 0; i < sizeof(gShadows) / sizeof(gShadows[0]); i++)
		if (gShadows[i].context != NULL && gShadows[i].port == PORT_FROM(port)) {
			CGContextFlush(gShadows[i].context);
			commitIndexedShadow(&gShadows[i]);
			reloadShadow(&gShadows[i]);
		}
	pthread_mutex_unlock(&gContextsLock);
}

// Makes the context follow the port rectangle again after the origin of the port changed. A context that is not one of
// QDBeginCGContext() is left alone (paramErr).
OSStatus SyncCGContextOriginWithPort(CGContextRef inContext, CGrafPtr port) {
	if (inContext == NULL || port == NULL || !QDPortIsLive(PORT_FROM(port)))
		return paramErr;
	struct QDPort *p = PORT_FROM(port);
	OSStatus result = paramErr;
	pthread_mutex_lock(&gContextsLock);
	for (size_t i = 0; i < sizeof(gContexts) / sizeof(gContexts[0]); i++)
		if (gContexts[i].context == inContext) {
			followPort(inContext, p, gContexts[i].left, gContexts[i].top);
			gContexts[i].left = p->portRect.left;
			gContexts[i].top = p->portRect.top;
			result = noErr;
			break;
		}
	pthread_mutex_unlock(&gContextsLock);
	return result;
}

// Local is relative to the top left of the port's bounds, global to the screen
static Boolean portOffset(CGrafPtr port, short *dh, short *dv) {
	if (port == NULL || !QDPortIsLive(PORT_FROM(port)))
		return false;
	struct QDPort *p = PORT_FROM(port);
	*dh = (short) (p->globalOrigin.h - p->portRect.left);
	*dv = (short) (p->globalOrigin.v - p->portRect.top);
	return true;
}

void QDGlobalToLocalPoint(CGrafPtr port, Point *point) {
	short dh, dv;
	if (point == NULL || !portOffset(port, &dh, &dv))
		return;
	point->h = (short) (point->h - dh);
	point->v = (short) (point->v - dv);
}

void QDLocalToGlobalPoint(CGrafPtr port, Point *point) {
	short dh, dv;
	if (point == NULL || !portOffset(port, &dh, &dv))
		return;
	point->h = (short) (point->h + dh);
	point->v = (short) (point->v + dv);
}

void QDGlobalToLocalRect(CGrafPtr port, Rect *bounds) {
	short dh, dv;
	if (bounds == NULL || !portOffset(port, &dh, &dv))
		return;
	OffsetRect(bounds, (short) -dh, (short) -dv);
}

void QDLocalToGlobalRect(CGrafPtr port, Rect *bounds) {
	short dh, dv;
	if (bounds == NULL || !portOffset(port, &dh, &dv))
		return;
	OffsetRect(bounds, dh, dv);
}

RgnHandle QDLocalToGlobalRegion(CGrafPtr port, RgnHandle region)
{
	short dh, dv;
	if (IsValidRgnHandle(region) && portOffset(port, &dh, &dv))
		OffsetRgn(region, dh, dv);
	return region;
}

RgnHandle QDGlobalToLocalRegion(CGrafPtr port, RgnHandle region)
{
	short dh, dv;
	if (IsValidRgnHandle(region) && portOffset(port, &dh, &dv))
		OffsetRgn(region, (short) -dh, (short) -dv);
	return region;
}

// Gives the port the size and the pixel buffer of a window that was resized (not part of the public API):
// the port keeps its identity and what it shows where the old and the new size overlap (a window that changes size
// keeps what is drawn in it, and only what it gains is to be drawn: Inside Macintosh: Macintosh Toolbox Essentials,
// Window Manager, "SizeWindow"). The rest starts out transparent. The whole port is flushed again, as the window
// system's window has a new size.
OSStatus _QDResizePort(CGrafPtr inPort, short width, short height) {
	if (inPort == NULL || !QDPortIsLive(PORT_FROM(inPort)) || width < 1 || height < 1)
		return paramErr;
	struct QDPort *port = PORT_FROM(inPort);
	short pixelSize = port->pixMap.pixelSize;
	size_t rowBytes = QDPortRowBytes((size_t) width, pixelSize);
	Ptr pixels = _RecordNewPtr(rowBytes * (size_t) height);
	if (pixels == NULL)
		return memFullErr;

	// the pixels keep their place from the top left corner of the port
	Rect held;
	if (port->pixels != NULL && SectRect(&port->portRect, &port->pixMap.bounds, &held)) {
		size_t bytes = (size_t) pixelSize / 8;
		int left = held.left - port->portRect.left, right = held.right - port->portRect.left;
		int top = held.top - port->portRect.top, bottom = held.bottom - port->portRect.top;
		int skip = held.left - port->pixMap.bounds.left;
		if (right > width)
			right = width;
		if (bottom > height)
			bottom = height;
		const char *first = (const char *) port->pixels
				+ (size_t) (held.top - port->pixMap.bounds.top) * port->rowBytes;
		for (int y = top; y < bottom && right > left; y++) {
			const char *from = first + (size_t) (y - top) * port->rowBytes;
			char *to = pixels + (size_t) y * rowBytes;

			if (pixelSize >= 8) {
				memcpy(to + (size_t) left * bytes, from + (size_t) skip * bytes, (size_t) (right - left) * bytes);
				continue;
			}
			// several pixels in a byte, which need not lie at the same place in it
			unsigned mask = (1u << pixelSize) - 1;
			for (int x = left; x < right; x++) {
				size_t source = (size_t) (skip + x - left) * (size_t) pixelSize, target = (size_t) x * (size_t) pixelSize;
				unsigned value = (unsigned char) from[source / 8] >> (8 - pixelSize - source % 8) & mask;

				to[target / 8] |= (char) (value << (8 - pixelSize - target % 8));
			}
		}
	}

	QDPortFreePixels(port);
	port->ownsPixels = true;
	port->pixels = pixels;
	port->length = rowBytes * (size_t) height;
	port->rowBytes = rowBytes;
	port->portRect = (Rect) { port->portRect.top, port->portRect.left,
		(short) (port->portRect.top + height), (short) (port->portRect.left + width) };
	port->pixMap.baseAddr = pixels;
	port->pixMap.rowBytes = (short) (kRowBytesFlag | (rowBytes & 0x3FFF));
	port->pixMap.bounds = port->portRect;
	QDPortResetVisible(port);
	QDPortUpdateScreenMapping(port);
	port->changed = true;
	return noErr;
}

#endif /* !__LP64__ */
