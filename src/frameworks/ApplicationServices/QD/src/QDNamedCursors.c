/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "QDPortPrivate.h"
#include <CoreGraphics/CGSServerSPI.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

extern CGError CGSSetCursorScale(CGSConnectionID connection, float scale);
extern CGError CGSGetCursorScale(CGSConnectionID connection, float *scale);

static const char systemNames[][128] = {
	"com.apple.cursor.arrow", "com.apple.cursor.ibeam", "com.apple.cursor.ibeam-xor",
	"com.apple.cursor.alias", "com.apple.cursor.copy", "com.apple.cursor.move"
};

struct NamedCursor {
	struct NamedCursor *next;
	CGSCursorRef cursor;
	CGImageRef image;
	Point hotSpot;
	char name[128];
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct NamedCursor *gNames;
static CGSCursorRef gSelection;
static CGImageRef gImage;
static Point gHotSpot;
static Boolean gWaiting;
static int gCursorSeed;

static int systemCursor(const char *name)
{
	for (int i = 0; i < kQDXNumberOfSystemCursors; i++)
		if (strcmp(name, systemNames[i]) == 0)
			return i;
	return -1;
}

const char *QDGetCursorNameForSystemCursor(QDXSystemCursorID cursorID)
{
	// GUESS: callers use the returned name as a key; these keys are reserved for the corresponding pointers.
	return cursorID < kQDXNumberOfSystemCursors ? systemNames[cursorID] : NULL;
}

static struct NamedCursor **findCursor(const char *name)
{
	struct NamedCursor **link = &gNames;
	while (*link && strcmp((*link)->name, name) != 0)
		link = &(*link)->next;
	return link;
}

static Boolean validName(const char *name)
{
	return name && *name && strnlen(name, 128) < 128;
}

static OSStatus selectCursor(CGSCursorRef cursor, CGImageRef image, Point hotSpot)
{
	OSStatus status = gWaiting ? noErr : CGSCursorSetCurrent(cursor);
	if (status != noErr)
		return status;
	if (cursor)
		CGSCursorRetain(cursor);
	if (image)
		CGImageRetain(image);
	if (gSelection)
		CGSCursorRelease(gSelection);
	if (gImage)
		CGImageRelease(gImage);
	gSelection = cursor;
	gImage = image;
	gHotSpot = hotSpot;
	gCursorSeed = CGSCurrentCursorSeed();
	return noErr;
}

OSStatus QDSelectCursor(CGSCursorRef cursor, CGImageRef image, Point hotSpot)
{
	pthread_mutex_lock(&gLock);
	OSStatus status = selectCursor(cursor, image, hotSpot);
	pthread_mutex_unlock(&gLock);
	return status;
}

Boolean QDIsNamedPixMapCursorRegistered(const char name[128])
{
	if (!validName(name))
		return false;
	if (systemCursor(name) >= 0)
		return true;
	pthread_mutex_lock(&gLock);
	Boolean found = *findCursor(name) != NULL;
	pthread_mutex_unlock(&gLock);
	return found;
}

static Boolean validMap(const PixMap *map, int width, int height)
{
	if (!map || !map->baseAddr || width != map->bounds.right - map->bounds.left ||
			height != map->bounds.bottom - map->bounds.top)
		return false;
	short depth = map->pixelSize;
	if (!(depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 || depth == 32))
		return false;
	return (map->rowBytes & 0x3FFF) >= (width * depth + 7) / 8;
}

OSStatus QDRegisterNamedPixMapCursor(PixMapHandle crsrData, PixMapHandle crsrMask, Point hotSpot, const char name[128])
{
	if (!validName(name) || systemCursor(name) >= 0 || !crsrData || !*crsrData)
		return paramErr;
	const PixMap *data = *crsrData, *mask = crsrMask ? *crsrMask : NULL;
	int width = data->bounds.right - data->bounds.left, height = data->bounds.bottom - data->bounds.top;
	if (width <= 0 || height <= 0 || width > 1024 || height > 1024 || !validMap(data, width, height) ||
			(crsrMask && !validMap(mask, width, height)) || hotSpot.h < 0 || hotSpot.h >= width ||
			hotSpot.v < 0 || hotSpot.v >= height)
		return paramErr;

	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = space ? CGBitmapContextCreate(NULL, width, height, 8, (size_t) width * 4, space,
		kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedFirst) : NULL;
	if (space)
		CGColorSpaceRelease(space);
	if (!context)
		return memFullErr;

	uint8_t *pixels = CGBitmapContextGetData(context);
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++, pixels += 4) {
			RGBColor color = QDReadPixMapColor(data, x, y);
			unsigned alpha = mask ? 255 - (QDReadPixMapColor(mask, x, y).red >> 8) : 255;
			pixels[0] = (uint8_t) alpha;
			pixels[1] = (uint8_t) ((color.red >> 8) * alpha / 255);
			pixels[2] = (uint8_t) ((color.green >> 8) * alpha / 255);
			pixels[3] = (uint8_t) ((color.blue >> 8) * alpha / 255);
		}
	}
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	if (!image)
		return memFullErr;

	struct NamedCursor *entry = calloc(1, sizeof(*entry));
	if (!entry) {
		CGImageRelease(image);
		return memFullErr;
	}
	entry->cursor = CGSCursorCreateWithImage(image, CGSizeMake(width, height), CGPointMake(hotSpot.h, hotSpot.v));
	if (!entry->cursor) {
		free(entry);
		CGImageRelease(image);
		return paramErr;
	}
	entry->image = image;
	entry->hotSpot = hotSpot;
	strlcpy(entry->name, name, sizeof(entry->name));

	pthread_mutex_lock(&gLock);
	struct NamedCursor **link = findCursor(name);
	struct NamedCursor *previous = *link;
	entry->next = previous ? previous->next : NULL;
	*link = entry;
	pthread_mutex_unlock(&gLock);
	if (previous) {
		CGSCursorRelease(previous->cursor);
		CGImageRelease(previous->image);
		free(previous);
	}
	return noErr;
}

OSStatus QDUnregisterNamedPixMapCursor(const char name[128])
{
	if (!validName(name))
		return paramErr;
	pthread_mutex_lock(&gLock);
	struct NamedCursor **link = findCursor(name);
	struct NamedCursor *entry = *link;
	if (entry)
		*link = entry->next;
	pthread_mutex_unlock(&gLock);
	if (!entry)
		return paramErr;
	CGSCursorRelease(entry->cursor);
	CGImageRelease(entry->image);
	free(entry);
	return noErr;
}

OSStatus QDUnregisterNamedPixMapCursur(const char name[128])
{
	return QDUnregisterNamedPixMapCursor(name);
}

OSStatus QDSetNamedPixMapCursor(const char name[128])
{
	if (!validName(name))
		return paramErr;
	int system = systemCursor(name);
	if (system >= 0) {
		// The compositor's theme supplies the shapes. It has no separate XOR I-beam.
		static const CGSCursorShape shapes[] = {
			kCGSCursorShapeArrow, kCGSCursorShapeIBeam, kCGSCursorShapeIBeam,
			kCGSCursorShapePointingHand, kCGSCursorShapeOpenHand, kCGSCursorShapeClosedHand
		};
		CGSCursorRef cursor = CGSCursorCreateWithShape(shapes[system]);
		OSStatus status = QDSelectCursor(cursor, NULL, (Point) {0, 0});
		CGSCursorRelease(cursor);
		return status;
	}

	pthread_mutex_lock(&gLock);
	struct NamedCursor *entry = *findCursor(name);
	OSStatus status = entry ? selectCursor(entry->cursor, entry->image, entry->hotSpot) : paramErr;
	pthread_mutex_unlock(&gLock);
	return status;
}

void QDDisplayWaitCursor(Boolean forceWaitCursor)
{
	pthread_mutex_lock(&gLock);
	if (gWaiting != forceWaitCursor) {
		// CoreGraphics appends the busy shape after the installed theme shapes.
		CGSCursorRef busy = forceWaitCursor ? CGSCursorCreateWithShape(kCGSCursorShapeCount) : NULL;
		gQDError = (OSErr) CGSCursorSetCurrent(busy ? busy : gSelection);
		if (busy)
			CGSCursorRelease(busy);
		if (gQDError == noErr)
			gWaiting = forceWaitCursor;
		gCursorSeed = CGSCurrentCursorSeed();
	}
	pthread_mutex_unlock(&gLock);
}

OSStatus QDSetCursorScale(float scale)
{
	return CGSSetCursorScale(CGSMainConnectionID(), scale);
}

OSStatus QDGetCursorScale(float *outScale)
{
	if (!outScale)
		return paramErr;
	return CGSGetCursorScale(CGSMainConnectionID(), outScale);
}

OSStatus QDGetCursorData(Boolean contextCursor, PixMapHandle *crsrData, Point *hotSpot)
{
	if (!crsrData)
		return paramErr;
	*crsrData = NULL;

	pthread_mutex_lock(&gLock);
	Boolean external = !contextCursor && (gWaiting || (gCursorSeed && gCursorSeed != CGSCurrentCursorSeed()));
	CGImageRef image = !external && gImage ? CGImageRetain(gImage) : NULL;
	Point point = gHotSpot;
	Boolean useArrow = !external && !gSelection;
	pthread_mutex_unlock(&gLock);
	if (useArrow) {
		Cursor arrow;
		GetQDGlobalsArrow(&arrow);
		image = QDCreateCursorImage(&arrow);
		point = arrow.hotSpot;
	}
	if (!image)
		return unimpErr; // Theme cursors belong to the window system and have no pixmap in this process.

	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	PixMapHandle map = (PixMapHandle) _RecordNewMMHandle(sizeof(PixMap) + width * height * 4);
	CGColorSpaceRef space = map ? CGColorSpaceCreateDeviceRGB() : NULL;
	CGContextRef context = space ? CGBitmapContextCreate((uint8_t *) *map + sizeof(PixMap), width, height,
		8, width * 4, space, kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedFirst) : NULL;
	if (space)
		CGColorSpaceRelease(space);
	if (!context) {
		_RecordDisposeMMHandle((Handle) map);
		CGImageRelease(image);
		return memFullErr;
	}
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	CGContextRelease(context);
	CGImageRelease(image);
	**map = (PixMap) {
		.baseAddr = (Ptr) ((uint8_t *) *map + sizeof(PixMap)), .rowBytes = (short) (0x8000 | width * 4),
		.bounds = { 0, 0, (short) height, (short) width }, .hRes = 72 << 16, .vRes = 72 << 16,
		.pixelType = 16, .pixelSize = 32, .cmpCount = 4, .cmpSize = 8, .pixelFormat = 'ARGB'
	};
	*crsrData = map;
	if (hotSpot)
		*hotSpot = point;
	return noErr;
}
#endif
