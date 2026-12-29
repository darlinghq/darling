/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw cursors: black and white cursors (Cursor, SetCursor, GetCursor from 'CURS' resources), colour cursors (GetCCursor
// from 'crsr' resources, SetCCursor, DisposeCCursor), and ObscureCursor.
// Cursors are given to the window system through the cursor SPI of Core Graphics (CGSCursor.h), which draws them over
// the windows of the process. A QuickDraw cursor is 16 by 16 pixels: where the mask is set the pixel is the data's
// (black for a set bit, white for a clear one) and where it is clear the pixel shows what is behind it, which is how an
// image with an alpha channel does it. Reference: Inside Macintosh: Imaging With QuickDraw, "Cursors", and the QuickDraw
// Reference (Carbon).
#include <QD/QD.h>
#ifndef __LP64__
#include "QDPortPrivate.h"
#endif
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CGSCursor.h>

// The window system's "hidden until the mouse moves" flag of the cursor (CoreGraphics SPI, as AppKit's NSCursor uses it)
extern bool _CGSSetCursorHiddenUntilMouseMoves(bool flag);

// Hides the cursor until the mouse moves the next time.
void ObscureCursor(void)
{
	_CGSSetCursorHiddenUntilMouseMoves(true);
}

#ifndef __LP64__

#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <pthread.h>
#include <string.h>

// What the image of a cursor looks like at 16 by 16: premultiplied RGBA pixels
CGImageRef QDCreateCursorImage(const Cursor *c)
{
	static const uint32_t kBlack = 0xFF000000, kWhite = 0xFFFFFFFF;  // ARGB in host byte order, as the context below reads it
	uint32_t pixels[16 * 16];
	for (int y = 0; y < 16; y++) {
		unsigned short data = (unsigned short) c->data[y], mask = (unsigned short) c->mask[y];
		for (int x = 0; x < 16; x++) {
			unsigned bit = 0x8000u >> x;
			uint32_t px = 0;
			if (mask & bit)
				px = (data & bit) ? kBlack : kWhite;
			else if (data & bit)
				px = kBlack; // the pixel that QuickDraw inverts: black
			pixels[y * 16 + x] = px;
		}
	}
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 16, 16, 8, 16 * 4, space, kCGBitmapByteOrder32Host | kCGImageAlphaPremultipliedFirst);
	CGColorSpaceRelease(space);
	if (!context)
		return NULL;
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return image;
}

// Programs set the same cursor again and again, on every pass of their event loop. The last one that was made is kept, so that
// setting it once more gives the window system the cursor object it already has, instead of a new image that it has to take in
// and put on each of its windows.
static pthread_mutex_t g_cursorLock = PTHREAD_MUTEX_INITIALIZER;
static Cursor g_cursorData;
static CGSCursorRef g_cursor;
static CGImageRef g_cursorImage;
// The same for the colour cursors: the pixels and the hot spot of the last one made
static uint32_t g_colorCursorPixels[16 * 16];
static Point g_colorCursorHotSpot;
static CGSCursorRef g_colorCursor;
static CGImageRef g_colorCursorImage;

void SetCursor(const Cursor *crsr)
{
	if (!crsr) {
		gQDError = paramErr;
		return;
	}
	CGSCursorRef cursor = NULL;

	pthread_mutex_lock(&g_cursorLock);
	if (g_cursor && memcmp(&g_cursorData, crsr, sizeof(Cursor)) == 0) {
		cursor = CGSCursorRetain(g_cursor);
	} else {
		CGImageRef image = QDCreateCursorImage(crsr);
		if (image) {
			cursor = CGSCursorCreateWithImage(image, CGSizeMake(16, 16), CGPointMake(crsr->hotSpot.h, crsr->hotSpot.v));
			if (cursor) {
				if (g_cursorImage)
					CGImageRelease(g_cursorImage);
				g_cursorImage = CGImageRetain(image);
			}
			CGImageRelease(image);
		}
		if (cursor) {
			if (g_cursor)
				CGSCursorRelease(g_cursor);
			g_cursor = CGSCursorRetain(cursor);
			g_cursorData = *crsr;
		}
	}
	CGImageRef image = cursor ? CGImageRetain(g_cursorImage) : NULL;
	pthread_mutex_unlock(&g_cursorLock);
	if (cursor) {
		gQDError = (OSErr) QDSelectCursor(cursor, image, crsr->hotSpot);
		CGImageRelease(image);
		CGSCursorRelease(cursor);
	}
}

// The 'CURS' resource is 16 words of data, 16 of mask and the hot spot, all big-endian; the cursor is in the byte order of
// this machine in the handle that is returned. The handle belongs to the caller. NULL when there is no such resource.
CursHandle GetCursor(short cursorID)
{
	Handle res = GetResource('CURS', cursorID);
	if (!res || GetHandleSize(res) < 68)
		return NULL;
	const unsigned char *b = (const unsigned char *) *res;
	CursHandle h = (CursHandle) _RecordNewMMHandle(sizeof(Cursor));
	if (!h)
		return NULL;
	for (int i = 0; i < 16; i++) {
		(*h)->data[i] = (short) ((b[2 * i] << 8) | b[2 * i + 1]);
		(*h)->mask[i] = (short) ((b[32 + 2 * i] << 8) | b[32 + 2 * i + 1]);
	}
	(*h)->hotSpot.v = (short) ((b[64] << 8) | b[65]);
	(*h)->hotSpot.h = (short) ((b[66] << 8) | b[67]);
	return h;
}


// The 'crsr' resource (Inside Macintosh: Imaging With QuickDraw, "Color QuickDraw", the colour cursor resource): a CCrsr record
// whose crsrMap and crsrData hold offsets from the start of the resource to a pixel map and to its pixels; the pixel map's
// pmTable is the offset of its colour table. All big-endian.
enum { kCCrsrHeaderSize = 96, kResPixMapSize = 50, kColorCursorType = (short) 0x8001 };

static unsigned short get16(const unsigned char *b) { return (unsigned short) ((b[0] << 8) | b[1]); }
static unsigned long get32(const unsigned char *b) { return ((unsigned long) b[0] << 24) | ((unsigned long) b[1] << 16) | ((unsigned long) b[2] << 8) | b[3]; }

CCrsrHandle GetCCursor(short crsrID)
{
	Handle res = GetResource('crsr', crsrID);
	if (!res)
		return NULL;
	long size = GetHandleSize(res);
	if (size < kCCrsrHeaderSize)
		return NULL;
	const unsigned char *b = (const unsigned char *) *res;
	unsigned long mapOffset = get32(b + 2), dataOffset = get32(b + 6);

	// a handle the program holds and passes back is made in the heap of the records (MacRecordHeap.h)
	CCrsrHandle h = (CCrsrHandle) _RecordNewMMHandle(sizeof(CCrsr));
	if (!h)
		return NULL;
	(*h)->crsrType = (short) get16(b);
	for (int i = 0; i < 16; i++) {
		(*h)->crsr1Data[i] = (short) get16(b + 20 + 2 * i);
		(*h)->crsrMask[i] = (short) get16(b + 52 + 2 * i);
	}
	(*h)->crsrHotSpot.v = (short) get16(b + 84);
	(*h)->crsrHotSpot.h = (short) get16(b + 86);
	(*h)->crsrID = crsrID;

	// The pixel map and its pixels, when the resource has them whole
	if (mapOffset != 0 && mapOffset + kResPixMapSize <= (unsigned long) size) {
		const unsigned char *m = b + mapOffset;
		PixMapHandle pm = NewPixMap();
		if (pm) {
			(*pm)->rowBytes = (short) get16(m + 4);
			(*pm)->bounds.top = (short) get16(m + 6);
			(*pm)->bounds.left = (short) get16(m + 8);
			(*pm)->bounds.bottom = (short) get16(m + 10);
			(*pm)->bounds.right = (short) get16(m + 12);
			(*pm)->pixelType = (short) get16(m + 30);
			(*pm)->pixelSize = (short) get16(m + 32);
			(*pm)->cmpCount = (short) get16(m + 34);
			(*pm)->cmpSize = (short) get16(m + 36);

			unsigned long tableOffset = get32(m + 42);
			if (tableOffset != 0 && tableOffset + 8 <= (unsigned long) size) {
				const unsigned char *t = b + tableOffset;
				long count = (short) get16(t + 6) + 1;
				if (count > 0 && tableOffset + 8 + 8 * (unsigned long) count <= (unsigned long) size) {
					CTabHandle table = (CTabHandle) _RecordNewMMHandle(sizeof(ColorTable) + (count - 1) * sizeof(ColorSpec));
					if (table) {
						(*table)->ctSeed = (SInt32) get32(t);
						(*table)->ctFlags = (short) get16(t + 4);
						(*table)->ctSize = (short) (count - 1);
						for (long i = 0; i < count; i++) {
							const unsigned char *e = t + 8 + 8 * i;
							(*table)->ctTable[i].value = (short) get16(e);
							(*table)->ctTable[i].rgb.red = get16(e + 2);
							(*table)->ctTable[i].rgb.green = get16(e + 4);
							(*table)->ctTable[i].rgb.blue = get16(e + 6);
						}
						if ((*pm)->pmTable)
							DisposeCTable((*pm)->pmTable);
						(*pm)->pmTable = table;
					}
				}
			}
			(*h)->crsrMap = pm;

			long rowBytes = (*pm)->rowBytes & 0x3FFF, rows = (*pm)->bounds.bottom - (*pm)->bounds.top;
			if (dataOffset != 0 && rowBytes > 0 && rows > 0 && dataOffset + (unsigned long) (rowBytes * rows) <= (unsigned long) size) {
				Handle data = _RecordNewMMHandle((size_t) (rowBytes * rows));
				if (data) {
					memcpy(*data, b + dataOffset, (size_t) (rowBytes * rows));
					(*h)->crsrData = data;
				}
			}
		}
	}
	return h;
}

// The colour of an index of the cursor's table: the entry with that value, else the entry at that place, else black
static uint32_t indexedColor(CTabHandle table, unsigned index)
{
	if (table && *table) {
		long n = (*table)->ctSize + 1;
		const ColorSpec *e = (*table)->ctTable;
		const ColorSpec *found = NULL;
		for (long i = 0; i < n && !found; i++)
			if ((unsigned short) e[i].value == index)
				found = &e[i];
		if (!found && index < (unsigned long) n)
			found = &e[index];
		if (found)
			return 0xFF000000u | ((uint32_t) (found->rgb.red >> 8) << 16) | ((uint32_t) (found->rgb.green >> 8) << 8) | (found->rgb.blue >> 8);
	}
	return 0xFF000000u;
}

// The colour of pixel (x, y) of the cursor's pixel map, as opaque 0xAARRGGBB; black if the cursor has no such pixel
static uint32_t colorPixel(CCrsrHandle c, int x, int y)
{
	PixMapHandle pm = (*c)->crsrMap;
	Handle data = (*c)->crsrData;
	if (!pm || !*pm || !data || !*data)
		return ((unsigned short) (*c)->crsr1Data[y] & (0x8000u >> x)) ? 0xFF000000u : 0xFFFFFFFFu;

	long rowBytes = (*pm)->rowBytes & 0x3FFF, rows = (*pm)->bounds.bottom - (*pm)->bounds.top;
	int depth = (*pm)->pixelSize;
	if (y >= rows || (long) x * depth / 8 >= rowBytes)
		return 0xFF000000u;
	const unsigned char *row = (const unsigned char *) *data + y * rowBytes;
	switch (depth) {
		case 1: case 2: case 4: case 8: {
			long bit = (long) x * depth;
			unsigned v = (row[bit / 8] >> (8 - depth - bit % 8)) & ((1u << depth) - 1);
			return indexedColor((*pm)->pmTable, v);
		}
		case 16: {
			unsigned v = get16(row + 2 * x);
			unsigned r = (v >> 10) & 31, g = (v >> 5) & 31, bl = v & 31;
			return 0xFF000000u | ((r * 255 / 31) << 16) | ((g * 255 / 31) << 8) | (bl * 255 / 31);
		}
		case 32:
			return 0xFF000000u | (uint32_t) (get32(row + 4 * x) & 0xFFFFFF);
	}
	return 0xFF000000u;
}

// Shows the colour cursor: where the mask is set the pixel of the pixel map; where it is clear, nothing, or for a set bit of
// the black and white data the pixel that QuickDraw inverts, which is drawn black. A cursor that is not a colour cursor is
// shown from its black and white data.
void SetCCursor(CCrsrHandle cCrsr)
{
	if (!cCrsr || !*cCrsr) {
		gQDError = paramErr;
		return;
	}
	bool color = (*cCrsr)->crsrType == kColorCursorType;
	uint32_t pixels[16 * 16];
	for (int y = 0; y < 16; y++) {
		unsigned short data = (unsigned short) (*cCrsr)->crsr1Data[y], mask = (unsigned short) (*cCrsr)->crsrMask[y];
		for (int x = 0; x < 16; x++) {
			unsigned bit = 0x8000u >> x;
			uint32_t px = 0;
			if (mask & bit)
				px = color ? colorPixel(cCrsr, x, y) : ((data & bit) ? 0xFF000000u : 0xFFFFFFFFu);
			else if (data & bit)
				px = 0xFF000000u;
			pixels[y * 16 + x] = px;
		}
	}
	Point hotSpot = (*cCrsr)->crsrHotSpot;
	CGSCursorRef cursor = NULL;
	CGImageRef selected = NULL;

	pthread_mutex_lock(&g_cursorLock);
	if (g_colorCursor && memcmp(g_colorCursorPixels, pixels, sizeof(pixels)) == 0 && g_colorCursorHotSpot.h == hotSpot.h
		&& g_colorCursorHotSpot.v == hotSpot.v)
	{
		cursor = CGSCursorRetain(g_colorCursor);
		selected = CGImageRetain(g_colorCursorImage);
	}
	pthread_mutex_unlock(&g_cursorLock);
	if (!cursor) {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(pixels, 16, 16, 8, 16 * 4, space, kCGBitmapByteOrder32Host | kCGImageAlphaPremultipliedFirst);
		CGColorSpaceRelease(space);
		if (!context)
			return;
		CGImageRef image = CGBitmapContextCreateImage(context);
		CGContextRelease(context);
		if (!image)
			return;
		cursor = CGSCursorCreateWithImage(image, CGSizeMake(16, 16), CGPointMake(hotSpot.h, hotSpot.v));
		if (!cursor) {
			CGImageRelease(image);
			return;
		}
		selected = image;
		pthread_mutex_lock(&g_cursorLock);
		if (g_colorCursor)
			CGSCursorRelease(g_colorCursor);
		g_colorCursor = CGSCursorRetain(cursor);
		if (g_colorCursorImage)
			CGImageRelease(g_colorCursorImage);
		g_colorCursorImage = CGImageRetain(image);
		memcpy(g_colorCursorPixels, pixels, sizeof(pixels));
		g_colorCursorHotSpot = hotSpot;
		pthread_mutex_unlock(&g_cursorLock);
	}
	gQDError = (OSErr) QDSelectCursor(cursor, selected, hotSpot);
	CGImageRelease(selected);
	CGSCursorRelease(cursor);
}

void DisposeCCursor(CCrsrHandle cCrsr)
{
	if (!cCrsr)
		return;
	if (*cCrsr) {
		DisposePixMap((*cCrsr)->crsrMap);
		if ((*cCrsr)->crsrData)
			DisposeHandle((*cCrsr)->crsrData);
		if ((*cCrsr)->crsrXData)
			DisposeHandle((*cCrsr)->crsrXData);
	}
	_RecordDisposeMMHandle((Handle) cCrsr);
}

#endif /* !__LP64__ */
