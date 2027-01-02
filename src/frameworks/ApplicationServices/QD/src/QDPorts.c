/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Graphics ports and offscreen pixel maps (32-bit only, as on macOS).
//
// A port is a pixel buffer of real memory with the PixMap that describes it.
// Pixels are 32 bits (depth 32 or 24: ARGB, a big-endian value per pixel, so
// the first byte in memory is the alpha or unused byte; depth 0, the display
// depth: BGRA, the first byte in memory is blue), or 16 bits (big-endian
// 1-5-5-5), or 8 bits (indexed, through a color table), and rows are padded to a multiple of 16 bytes, always by at
// least one byte. The indexed depths below 8 are not supported. QDFlushPortBuffer announces the flushed part of
// a port with a local CFNotificationCenter notification, so a higher layer
// that shows a port on screen (AppKit's NSQuickDrawView) can observe its own
// port without QuickDraw knowing about it.
#ifndef __LP64__

#include <unistd.h>
#include <QD/QD.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread.h>
#include <sys/mman.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum {
	kQDRowBytesFlag = 0x8000,
	kQDRGBDirect = 16,
	kQDBGRAPixelFormat = 0x42475241 // 'BGRA'
};

#include "QDPortPrivate.h"

GrafPtr gCurrentPort;
QDErr gQDError;

// The name of the notification QDFlushPortBuffer posts to the local
// notification center, with the port as the object and, in the user info, the
// flushed rectangle as the CFNumber values "top", "left", "bottom", "right"
// (absent when the whole port was flushed, that is, with no region).
#define kQDFlushNotificationName "com.darlinghq.QD.PortFlushed"

// Whether the windows of the program take the display's memory for their pixels (_QDSetWindowPortsOnScreen, below)
static Boolean gWindowPortsOnScreen;

// Where the pixel at `column` (which is negative for a window that starts to the left of the display) of a row is in the row for a pixel
// size of 1, 2 or 4 bits: the byte before it (rounded down) and the number of pixels that come before it in that byte. At 8 bits and more
// a pixel is a whole number of bytes.
static ptrdiff_t columnByte(ptrdiff_t column, size_t depth) {
	ptrdiff_t bits = column * (ptrdiff_t) depth;

	return depth < 8 ? (bits >= 0 ? bits / 8 : -((-bits + 7) / 8)) : column * (ptrdiff_t) (depth / 8);
}

static size_t columnSkip(ptrdiff_t column, size_t depth) {
	ptrdiff_t bit = (column * (ptrdiff_t) depth) % 8;

	return depth < 8 ? (size_t) (bit < 0 ? bit + 8 : bit) / depth : 0;
}

static Boolean mapScreenLayout(struct QDPort *p, size_t rowBytes, size_t length);

// The pixel image of an offscreen graphics world is a block of the Memory Manager, as NewGWorld describes it (Inside Macintosh: Imaging
// With QuickDraw, "Offscreen Graphics Worlds": the pixel image is a relocatable block in the application heap, or in temporary memory
// with useTempMem). Here it is a handle the Memory Manager knows (_RecordNewMMHandle: in the application zone of a classic program, made
// by the installed record heap, and NewHandleClear otherwise), apart from QuickDraw's own records: a program that writes past the end of
// its image reaches the next block of its heap, not a port or a device. With useTempMem the image is outside the program's partition, as
// temporary memory is on a Mac (Inside Macintosh: Memory, "Memory Management Utilities": temporary memory is the memory the Process
// Manager does not give to any partition): a record, which the partition does not pay for either. The block does not move (Darling's handles never move, and the record heap's handles are pinned), so the
// pixels' address stays valid with the pixels unlocked too; LockPixels keeps the lock state for GetPixelsState.
// When the heap has no room for the image NewGWorld fails (cNoMemErr), as it does on a Mac when the partition is full.
// The pixels of the worlds that are blocks of handles, which QDPixelsDispose gives back as handles
struct worldPixels {
	Ptr pixels;
	Handle handle;
	struct worldPixels *next;
};
static pthread_mutex_t gWorldPixelsLock = PTHREAD_MUTEX_INITIALIZER;
static struct worldPixels *gWorldPixels;

Ptr QDWorldPixelsNew(size_t length) {
	struct worldPixels *entry = malloc(sizeof(*entry));
	Handle h = entry ? _RecordNewMMHandle(length) : NULL;

	if (h == NULL || *h == NULL) {
		if (h)
			_RecordDisposeMMHandle(h);
		free(entry);
		return NULL;
	}
	entry->pixels = *h;
	entry->handle = h;
	pthread_mutex_lock(&gWorldPixelsLock);
	entry->next = gWorldPixels;
	gWorldPixels = entry;
	pthread_mutex_unlock(&gWorldPixelsLock);
	return *h;
}

void QDPixelsDispose(Ptr pixels) {
	struct worldPixels *found = NULL;

	if (pixels == NULL)
		return;
	pthread_mutex_lock(&gWorldPixelsLock);
	for (struct worldPixels **at = &gWorldPixels; *at; at = &(*at)->next)
		if ((*at)->pixels == pixels) {
			found = *at;
			*at = found->next;
			break;
		}
	pthread_mutex_unlock(&gWorldPixelsLock);
	if (found) {
		_RecordDisposeMMHandle(found->handle);
		free(found);
	} else
		_RecordDisposePtr(pixels);
}

// The color table of a world of 1, 2, 4 or 8 bits: a copy of the program's, or without one the standard table of the depth: black and white
// at 1 bit, the 16 colors at 4 bits, 256 at 8; a world of 2 bits has the 4 grays (Imaging With QuickDraw, "Color Tables": the standard
// tables)
static CTabHandle newWorldTable(CTabHandle cTable, short pixelSize) {
	CTabHandle standard = cTable ? NULL : GetCTable(pixelSize == 2 ? 34 : pixelSize);
	CTabHandle table = QDCopyColorTable(cTable ? cTable : standard);

	if (standard)
		DisposeCTable(standard);
	return table;
}

// Sets up the port record `port`, which is zeroed storage, as the offscreen world NewGWorld describes; the pixels are
// allocated here. On failure nothing is left allocated, and the storage stays the caller's.
static QDErr portSetup(struct QDPort *port, short PixelDepth, const Rect *boundsRect, CTabHandle cTable,
		GWorldFlags flags, Boolean window, Boolean systemPixels) {
	// (the record may come from a heap that does not clear it)
	port->flushShadow = NULL;
	port->flushShadowLength = 0;
	port->flushShadowValid = false;
	SetRect(&port->composeArea, 0, 0, 0, 0);
	PixMap display;
	memset(&display, 0, sizeof(display));
	Boolean onDisplay = PixelDepth == 0 && QDDisplayPixelFormat(&display);
	short pixelSize = onDisplay ? display.pixelSize
		: (PixelDepth == 1 || PixelDepth == 2 || PixelDepth == 4 || PixelDepth == 8 ? PixelDepth : (PixelDepth == 16 ? 16 : 32));

	size_t width = (size_t) (boundsRect->right - boundsRect->left);
	size_t height = (size_t) (boundsRect->bottom - boundsRect->top);
	// A row whose size is already a multiple of 16 still grows by 16.
	size_t rowBytes = QDPortRowBytes(width, pixelSize);
	if (rowBytes > 0x7FFFFFFF / height)
		return cNoMemErr;

	port->length = rowBytes * height;
	port->portRect = *boundsRect;
	Rect pixelBounds = *boundsRect;
	port->ownsPixels = true;
	port->screenMapped = false;
	port->screenMappedByMmap = false;
	// The pixels of a window are the screen's (see updateScreenMapping): a window port of the classic launcher has the display's memory
	// laid out for it from the start, whatever its size (the Window Manager of the classic Mac OS gives a window no pixels of its own, and a
	// window larger than the display would otherwise get a buffer larger than anything that can be shown). Its place is not known yet, so
	// the layout is for a window at the display's origin.
	if (window && gWindowPortsOnScreen) {
		size_t screenWidth = CGDisplayPixelsWide(CGMainDisplayID()), screenHeight = CGDisplayPixelsHigh(CGMainDisplayID());
		size_t screenRowBytes = QDScreenRowBytes(screenWidth, pixelSize);

		if (screenWidth > 0 && screenHeight > 0) {
			pixelBounds = (Rect) { boundsRect->top, boundsRect->left, (short) (boundsRect->top + (short) screenHeight),
				(short) (boundsRect->left + (short) screenWidth) };
			if (!mapScreenLayout(port, screenRowBytes, screenRowBytes * screenHeight))
				return cNoMemErr;
			rowBytes = screenRowBytes;
		}
	}
	if (!port->screenMapped) {
		// (a window's pixels, the memory of the screen it is drawn in, are the system's: a record, not a block of the program's heap; so are
		// those of a world the system draws in for itself)
		port->pixels = window || systemPixels ? _RecordNewPtr(port->length) : QDWorldPixelsNew(port->length);
		if (port->pixels == NULL)
			return cNoMemErr;
	}

	PixMap *pm = &port->pixMap;
	pm->baseAddr = port->pixels;
	// The field holds the low bits of the row size; GetPixRowBytes has all of it.
	pm->rowBytes = (short) (kQDRowBytesFlag | (rowBytes & 0x3FFF));
	port->rowBytes = rowBytes;
	pm->bounds = pixelBounds;
	pm->pmVersion = 1;
	pm->packType = 0;
	pm->packSize = 0;
	pm->hRes = 72 << 16;
	pm->vRes = 72 << 16;
	Boolean indexed = pixelSize <= 8;
	pm->pixelType = indexed ? 0 : kQDRGBDirect;
	pm->pixelSize = pixelSize;
	pm->cmpCount = indexed ? 1 : ((PixelDepth == 24 || PixelDepth == 16 || pixelSize == 16) ? 3 : 4);
	pm->cmpSize = indexed ? pixelSize : (pixelSize == 16 ? 5 : 8);
	// By default the pixels are big-endian (the first byte of a 32-bit one is the alpha); kNativeEndianPixMap gives the
	// byte order of the system, which is little-endian: BGRA and 'L555'.
	Boolean native = (flags & kNativeEndianPixMap) != 0;
	(void) native;
	if (onDisplay) {
		pm->pixelFormat = display.pixelFormat;
		pm->pmTable = display.pmTable;
	} else if (indexed) {
		pm->pixelFormat = pixelSize;
		port->ownedTable = newWorldTable(cTable, pixelSize);
		if (port->ownedTable == NULL) {
			QDPortFreePixels(port);
			port->pixels = NULL;
			return cNoMemErr;
		}
		pm->pmTable = port->ownedTable;
#ifdef __BIG_ENDIAN__
	// On a big-endian processor the pixels of the display depth, and the native ones, are the big-endian ones: ARGB,
	// and 1-5-5-5, which is what a program of the processor writes (a 32-bit pixel is the word 0x00RRGGBB)
	} else
		pm->pixelFormat = (OSType) pixelSize;
#else
	} else if (PixelDepth == 0 || (native && pixelSize == 32))
		pm->pixelFormat = kQDBGRAPixelFormat;
	else if (native && pixelSize == 16)
		pm->pixelFormat = k16LE555PixelFormat;
	else
		pm->pixelFormat = (OSType) pixelSize;
#endif
	port->pixMapPtr = pm;

	QDPortInitState(port);
	return noErr;
}

static QDErr worldArguments(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect) {
	if (offscreenGWorld == NULL)
		return paramErr;
	*offscreenGWorld = NULL;
	if (boundsRect == NULL || EmptyRect(boundsRect))
		return paramErr;
	if (PixelDepth != 0 && PixelDepth != 1 && PixelDepth != 2 && PixelDepth != 4 && PixelDepth != 8 && PixelDepth != 16
			&& PixelDepth != 24 && PixelDepth != 32)
		return cDepthErr;
	return noErr;
}

static QDErr newWorld(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect, CTabHandle cTable,
		GDHandle device, GWorldFlags flags, Boolean systemPixels) {
	QDErr err = worldArguments(offscreenGWorld, PixelDepth, boundsRect);
	if (err != noErr)
		return gQDError = err;
	// With noNewDevice the world is one for the device given: it has that device's depth and color table, whatever depth and
	// table are passed, and the device stays the caller's (Imaging With QuickDraw, "Offscreen Graphics Worlds", NewGWorld, the
	// noNewDevice flag; Mac OS X 10.14.4 answers the same). Depth 0 takes the screen's, as without the flag.
	if (!(flags & noNewDevice) || PixelDepth == 0 || !device || !*device || !(*device)->gdPMap || !*(*device)->gdPMap)
		device = NULL;
	else if (device == GetMainDevice()) {
		// (the depth 0 way shares the screen's table, so the changes that SetEntries makes show in the world)
		PixelDepth = 0;
	} else {
		PixelDepth = (*(*device)->gdPMap)->pixelSize;
		cTable = PixelDepth <= 8 ? (*(*device)->gdPMap)->pmTable : NULL;
	}
	struct QDPort *port = _RecordNewPtr(sizeof(struct QDPort));
	if (port == NULL)
		return gQDError = cNoMemErr;
	err = portSetup(port, PixelDepth, boundsRect, cTable, flags, false, systemPixels);
	if (err != noErr) {
		_RecordDisposePtr(port);
		return gQDError = err;
	}
	if (device) {
		port->device = device;
		port->deviceBorrowed = true;
	}
	*offscreenGWorld = (GWorldPtr) port;
	return gQDError = noErr;
}

// On failure *offscreenGWorld is NULL. Depth 0 is the depth of the display,
// 32 bits unless SetDepth changed that; depth 24 is a 32-bit pixel with three components; a depth
// other than 0, 1, 2, 4, 8, 16, 24 and 32 is cDepthErr. A world of depth 1, 2, 4 or 8 has the color table cTable (copied; the standard
// table of the depth, as GetCTable gives it, when cTable is NULL), and the world of depth 0 on a display of 8 bits shares the table
// of the display, so that the changes that SetEntries makes show in it. See newWorld for the noNewDevice flag.
// QUIRK: at depth 0 the world's port rectangle and pixel map start at (0, 0), whatever the top left corner of boundsRect: there
// the rectangle is in global coordinates and only says which screen's depth to take and how large the world is (Imaging With
// QuickDraw, "Offscreen Graphics Worlds"). A program can so pass a window's rectangle converted with LocalToGlobal and copy the
// world to the window with the world's port rectangle for both. At other depths the rectangle is kept. The shift of the origin
// is not in the text; observed black-box on Mac OS X 10.14.4 (i386, tier 2), where UpdateGWorld keeps the rectangle it is
// given at depth 0 too. Test: tests/src/qd_gworld_depth_zero_origin.c
QDErr NewGWorld(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect,
		CTabHandle cTable, GDHandle aGDevice, GWorldFlags flags) {
	Rect local;
	if (PixelDepth == 0 && boundsRect != NULL && !EmptyRect(boundsRect)) {
		SetRect(&local, 0, 0, (short) (boundsRect->right - boundsRect->left), (short) (boundsRect->bottom - boundsRect->top));
		boundsRect = &local;
	}
	return QDNewWorldAt(offscreenGWorld, PixelDepth, boundsRect, cTable, aGDevice, flags);
}

QDErr QDNewWorldAt(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect,
		CTabHandle cTable, GDHandle aGDevice, GWorldFlags flags) {
	return newWorld(offscreenGWorld, PixelDepth, boundsRect, cTable, aGDevice, flags, (flags & useTempMem) != 0);
}

// A world that the system makes for its own drawing, or for a port that has no pixel image on a Mac (OpenPort, OpenCPort, CreateNewPort:
// the port draws into the screen): what NewGWorld makes, except that the pixels are a record, as a window's are, and not a block of the
// program's heap, which they would take room from (not an Apple API, exported on purpose like _QDPortInitInStorage, for the Toolbox).
QDErr _QDNewSystemGWorld(GWorldPtr *offscreenGWorld, short PixelDepth, const Rect *boundsRect) {
	return newWorld(offscreenGWorld, PixelDepth, boundsRect, NULL, NULL, 0, true);
}

// The port of a window of the Window Manager (HIToolbox, MacWindows.c), which a window has as the first bytes of its own
// record, so that the window's address is its port's (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager":
// a WindowRecord starts with the window's CGrafPort). The storage is `size` bytes of zeroed memory at `storage`, held by
// the caller until _QDPortFinishInStorage. The port is a world of the depth of the display like NewGWorld(0, ...) makes
// (not an Apple API, and exported on purpose, like QDPortSetGlobalOrigin).
// Returns noErr, cNoMemErr if the storage is too small (_QDPortStorageSize says how much a port needs) or the pixels do not fit.
QDErr _QDPortInitInStorage(void *storage, size_t size, const Rect *boundsRect, CGrafPtr *port) {
	if (port == NULL)
		return paramErr;
	*port = NULL;
	if (storage == NULL || boundsRect == NULL || EmptyRect(boundsRect))
		return paramErr;
	if (size < sizeof(struct QDPort) || ((uintptr_t) storage & (_Alignof(struct QDPort) - 1)) != 0)
		return cNoMemErr;
	struct QDPort *p = storage;
	QDErr err = portSetup(p, 0, boundsRect, NULL, 0, true, false);
	if (err != noErr)
		return err;
	p->embedded = true;
	*port = (CGrafPtr) p;
	return noErr;
}

size_t _QDPortStorageSize(void) {
	return sizeof(struct QDPort);
}

// A port over memory of the caller, which stays the caller's: the pixels are never freed, and nothing is cleared.
// The formats are 32-bit ARGB (the alpha first in memory), 32-bit BGRA, 16-bit 1-5-5-5 big-endian, 8-bit
// gray, in which 0 is white, and 1, 2, 4 and 8-bit indices into the color table cTable (copied; the standard table of the depth when it is
// NULL). As NewGWorld does with depth 24, k24RGBPixelFormat gives 32-bit pixels with three components (the results for the indexed formats
// and this one: black-box observation on Mac OS X 10.14.4 i386, tier 2; test: tests/src/qd_gworld_from_ptr_indexed.c). Rows have the length rowBytes, which can be any length that holds a row; the buffer
// has to hold the rows of the bounds. Other formats are cDepthErr. Drawing into an 8-bit gray port converts the
// colors to luminance (QuickDraw drawing only: there is no Quartz context for such a port, see QDBeginCGContext).
// Reference: QuickDraw's offscreen graphics worlds (QDOffscreen.h).
QDErr NewGWorldFromPtr(GWorldPtr *offscreenGWorld, UInt32 PixelFormat, const Rect *boundsRect,
		CTabHandle cTable, GDHandle aGDevice, GWorldFlags flags, Ptr newBuffer, SInt32 rowBytes) {
	if (offscreenGWorld == NULL)
		return gQDError = paramErr;
	*offscreenGWorld = NULL;
	if (boundsRect == NULL || EmptyRect(boundsRect) || newBuffer == NULL || rowBytes <= 0)
		return gQDError = paramErr;
	short pixelSize;
	switch (PixelFormat) {
		case k32ARGBPixelFormat: case k32BGRAPixelFormat: pixelSize = 32; break;
		case k16BE555PixelFormat: case k16LE555PixelFormat: pixelSize = 16; break;
		case k8IndexedGrayPixelFormat: pixelSize = 8; break;
		case 24: pixelSize = 32; break;
		case 1: case 2: case 4: case 8: pixelSize = (short) PixelFormat; break;
		default: return gQDError = cDepthErr;
	}
	size_t width = (size_t) (boundsRect->right - boundsRect->left);
	size_t height = (size_t) (boundsRect->bottom - boundsRect->top);
	if ((size_t) rowBytes < (width * pixelSize + 7) / 8)
		return gQDError = paramErr;

	struct QDPort *port = _RecordNewPtr(sizeof(struct QDPort));
	if (port == NULL)
		return gQDError = cNoMemErr;
	if (PixelFormat <= 8) {
		port->ownedTable = newWorldTable(cTable, pixelSize);
		if (port->ownedTable == NULL) {
			_RecordDisposePtr(port);
			return gQDError = cNoMemErr;
		}
		port->pixMap.pmTable = port->ownedTable;
	}
	port->length = (size_t) rowBytes * height;
	port->pixels = newBuffer;
	port->ownsPixels = false;
	port->portRect = *boundsRect;

	PixMap *pm = &port->pixMap;
	pm->baseAddr = port->pixels;
	pm->rowBytes = (short) (kQDRowBytesFlag | ((size_t) rowBytes & 0x3FFF));
	port->rowBytes = (size_t) rowBytes;
	pm->bounds = *boundsRect;
	pm->pmVersion = 1;
	pm->hRes = 72 << 16;
	pm->vRes = 72 << 16;
	pm->pixelType = pixelSize <= 8 ? 0 : kQDRGBDirect;
	pm->pixelSize = pixelSize;
	pm->cmpCount = pixelSize <= 8 ? 1 : (pixelSize == 16 || PixelFormat == 24 ? 3 : 4);
	pm->cmpSize = pixelSize <= 8 ? pixelSize : (pixelSize == 16 ? 5 : 8);
	pm->pixelFormat = PixelFormat == 24 ? k32ARGBPixelFormat : PixelFormat;
	port->pixMapPtr = pm;

	QDPortInitState(port);
	*offscreenGWorld = (GWorldPtr) port;
	return gQDError = noErr;
}

// Takes down what the port holds. The port record itself stays.
static void portRelease(struct QDPort *port) {
	if (gCurrentPort == (GrafPtr) port)
		gCurrentPort = NULL;
	QDPortRestoreOwnBits(port);
	QDPortDisposeState(port);
	QDPortFreePixels(port);
	if (port->ownedTable)
		DisposeCTable(port->ownedTable);
	QDPixelsDispose(port->heldPixels);
}

// A port that is in the Window Manager's storage (_QDPortInitInStorage) is taken down with its window, not by the program:
// DisposeGWorld of such a port, which the program does not own, does nothing.
void DisposeGWorld(GWorldPtr offscreenGWorld) {
	struct QDPort *port = PORT_FROM(offscreenGWorld);
	if (port == NULL || port->embedded)
		return;
	QDCallerPortsForgetPort(port);
	portRelease(port);
	_RecordDisposePtr(port);
}

// NewScreenBuffer (Inside Macintosh: Imaging With QuickDraw, "Offscreen Graphics Worlds"): a pixel map with pixels for the
// rectangle in global coordinates, at the depth of the screen, and the screen device with the largest part of it. The pixel map
// is that of a graphics world of its own, so that LockPixels, GetPixBaseAddr and the copying calls work on it, and
// DisposeScreenBuffer disposes of the world.
QDErr NewScreenBuffer(const Rect *globalRect, Boolean purgeable, GDHandle *gdh, PixMapHandle *offscreenPixMap) {
	(void) purgeable; // the pixels are never purged
	if (!globalRect || !offscreenPixMap)
		return gQDError = paramErr;
	*offscreenPixMap = NULL;
	if (gdh)
		*gdh = NULL;
	GWorldPtr world = NULL;
	QDErr err = NewGWorld(&world, 0, globalRect, NULL, NULL, 0);
	if (err != noErr)
		return err;
	*offscreenPixMap = GetPortPixMap((CGrafPtr) world);
	if (gdh)
		*gdh = GetMaxDevice(globalRect);
	return gQDError = noErr;
}

// There is no temporary memory apart from the program's own here.
QDErr NewTempScreenBuffer(const Rect *globalRect, Boolean purgeable, GDHandle *gdh, PixMapHandle *offscreenPixMap) {
	return NewScreenBuffer(globalRect, purgeable, gdh, offscreenPixMap);
}

void DisposeScreenBuffer(PixMapHandle offscreenPixMap) {
	struct QDPort *port = offscreenPixMap ? QDPortFromPixMapHandle(offscreenPixMap) : NULL;
	if (port && !port->isWindowPort)
		DisposeGWorld((GWorldPtr) port);
}

// Takes down the port of _QDPortInitInStorage; the storage stays the caller's.
void _QDPortFinishInStorage(CGrafPtr port) {
	struct QDPort *p = PORT_FROM(port);
	if (p == NULL || !p->embedded)
		return;
	portRelease(p);
	memset(p, 0, sizeof(*p));
}

// The pixel map of a port without counting as the program having it, for the Window Manager's own use of a window's pixels
// (what GetPortPixMap does for the program is to say that it may write them directly, see QDFlushDirtyPorts).
// While the port draws into a BitMap of the program (_QDPortSetBitMap) this is still the pixel map of the window's own pixels, which is what
// the Window Manager shows.
PixMapHandle _QDPortPixMap(CGrafPtr port) {
	if (port == NULL)
		return NULL;
	struct QDPort *p = PORT_FROM(port);
	if (p->bitsRedirected)
		return &p->ownPixMapPtr;
	return p->pixMapOverride ? p->pixMapOverride : &p->pixMapPtr;
}

PixMapHandle GetPortPixMap(CGrafPtr port) {
	if (port == NULL)
		return NULL;
	struct QDPort *p = PORT_FROM(port);
	p->exposed = true;
	return p->pixMapOverride ? p->pixMapOverride : &p->pixMapPtr;
}

// The port's own pixels are kept aside while it draws into memory of the program (QDPortRestoreOwnBits brings them back).
static void setAsideOwnBits(struct QDPort *p) {
	if (p->bitsRedirected)
		return;
	p->ownBits.pixels = p->pixels;
	p->ownBits.pixMap = p->pixMap;
	p->ownBits.length = p->length;
	p->ownBits.rowBytes = p->rowBytes;
	p->ownBits.ownsPixels = p->ownsPixels;
	p->ownBits.screenMapped = p->screenMapped;
	p->ownBits.screenMappedByMmap = p->screenMappedByMmap;
	p->ownPixMapPtr = &p->ownBits.pixMap;
	p->bitsRedirected = true;
}

// The port draws into the pixel map from now on: its pixels, depth and color table. The handle stays the caller's, and
// GetPortPixMap returns it; the port's rectangle does not change. The fields of the pixel map are read now, so a
// later change to them takes effect with another call. Pixels the port owned are kept until the port is disposed of.
//
// QUIRK: the port keeps the pixel map handle it was given as its port pixel map (GetPortPixMap returns the same
// handle) and its port rectangle does not follow the bounds of the new pixel map. Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2, mac-probes/rl1206-host6/qd1.c). Test: qd_copymask_portpix.
static void usePixMapOn(struct QDPort *p, PixMapHandle pm) {
	if (p == NULL || !QDPortIsLive(p) || pm == NULL || *pm == NULL || (*pm)->baseAddr == NULL) {
		gQDError = paramErr;
		return;
	}
	// The handle of the port's own map, after another one: the port draws into its own pixels again
	if (pm == &p->pixMapPtr && p->bitsRedirected) {
		QDPortRestoreOwnBits(p);
		p->pixMapOverride = NULL;
		if (!p->grafPortLayout)
			p->portPixMap = pm;
		gQDError = noErr;
		return;
	}
	PixMap local = **pm; // a copy: the port's own map is the one that a program edits in place, and setting the pixels up changes it
	local.baseAddr = _QDStripBaseAddress(local.baseAddr);
	const PixMap *src = &local;
	switch (src->pixelSize) {
		case 1: case 2: case 4: case 8: case 16: case 32: break;
		default: gQDError = cDepthErr; return;
	}
	if (pm != &p->pixMapPtr) {
		// the port's own pixels stay as they are, for when the program gives the port its own map again
		setAsideOwnBits(p);
	} else {
		// the program's changes to the port's own map: its new pixels replace the port's
		QDPortUnmapScreen(p);
		if (p->ownsPixels) {
			QDPixelsDispose(p->heldPixels);
			p->heldPixels = p->pixels;
		}
	}
	p->ownsPixels = false;
	p->screenMapped = false;
	p->screenMappedByMmap = false;
	p->pixMap = local;
	p->pixels = src->baseAddr;
	p->rowBytes = (size_t) (src->rowBytes & 0x3FFF);
	p->length = p->rowBytes * (size_t) (src->bounds.bottom - src->bounds.top);
	p->pixMapOverride = pm;
	if (!p->grafPortLayout)
		p->portPixMap = pm; // (a GrafPort layout has the port's BitMap in that place of the record)
	p->pixMapPtr = &p->pixMap;
	QDPortSyncBitMapView(p);
	gQDError = noErr;
}

void SetPortPix(PixMapHandle pm) {
	usePixMapOn(PORT_FROM(gCurrentPort), pm);
}

static uint32_t gAddressMask;
static Boolean (*gProgramOwns)(const void *);

void _QDSetClassicAddressMask(uint32_t mask, Boolean (*programOwns)(const void *)) {
	gAddressMask = mask;
	gProgramOwns = programOwns;
}

// A write to a pipe fails where the source cannot be read, instead of faulting
Boolean _QDReadable(const void *p, size_t n) {
	int fds[2];
	if (p == NULL || n == 0 || pipe(fds) != 0)
		return false;
	Boolean ok = write(fds[1], p, 1) == 1 && write(fds[1], (const char *) p + n - 1, 1) == 1;
	close(fds[0]);
	close(fds[1]);
	return ok;
}

// A 24-bit program's master pointers keep flag bytes in their high byte, and it may copy one into a baseAddr. The bits that
// count are used when they lead into the program's own memory; pixels of Darling's own may lie above the 24 bits, and an
// address inside pixels QuickDraw handed out stays as it is.
Ptr _QDStripBaseAddress(Ptr base) {
	Ptr stripped = (Ptr) ((uintptr_t) base & gAddressMask);
	if (gAddressMask != 0 && stripped != base && gProgramOwns != NULL && gProgramOwns(stripped) && !_QDIsPortPixels(base))
		return stripped;
	return base;
}

// For the ports in the program's own storage (QDCallerPorts.c): a program that puts a pixel map of its own into the portPixMap field of its
// CGrafPort record gets what SetPortPix gives, except that the current port is not the one named and the error is not recorded.
void _QDPortAdoptPixMap(struct QDPort *p, PixMapHandle pm) {
	QDErr saved = gQDError;

	usePixMapOn(p, pm);
	gQDError = saved;
}

// For the Window Manager (not an Apple API, exported on purpose like _QDPortOriginPixels): the pixels of the port that exist (the part of its
// rectangle that its pixel map covers: all of it for a port with pixels of its own, the part on the display for one that has the display's
// memory laid out for it) are made white: all ones at 16 and 32 bits, below that the index of white in the color table (QDTableInkValue).
// _QDPortClearRectToWhite does it for the part `part` of the port's rectangle (in the port's coordinates; NULL for all of it).
void _QDPortClearRectToWhite(CGrafPtr port, const Rect *part) {
	struct QDPort *p = PORT_FROM(port);
	Rect area;

	if (p == NULL || !QDPortIsLive(p) || p->pixels == NULL || !SectRect(&p->portRect, &p->pixMap.bounds, &area))
		return;
	if (part != NULL && !SectRect(&area, part, &area))
		return;
	size_t depth = (size_t) p->pixMap.pixelSize, bytes = depth / 8;
	unsigned char *origin = (unsigned char *) QDPortOriginPixels(p);
	size_t skip = QDPortOriginSkip(p), x0 = (size_t) (area.left - p->portRect.left), x1 = (size_t) (area.right - p->portRect.left);

	unsigned white = depth <= 8 ? QDTableInkValue(p->pixMap.pmTable, (short) depth, false) : 0xFF;

	for (size_t y = (size_t) (area.top - p->portRect.top); y < (size_t) (area.bottom - p->portRect.top); y++) {
		if (depth >= 8) {
			memset(origin + y * p->rowBytes + x0 * bytes, (int) white, (x1 - x0) * bytes);
		} else {
			unsigned mask = (1u << depth) - 1;

			for (size_t x = x0; x < x1; x++) {
				size_t bit = (skip + x) * depth, shift = 8 - depth - bit % 8;
				unsigned char *at = &origin[y * p->rowBytes + bit / 8];

				*at = (unsigned char) ((*at & ~(mask << shift)) | (white << shift));
			}
		}
	}
	p->changed = true;
}

void _QDPortClearToWhite(CGrafPtr port) {
	_QDPortClearRectToWhite(port, NULL);
}

// For the Window Manager (not an Apple API, exported on purpose like _QDPortOriginPixels): the port draws into the pixel map's memory and
// has its format (the pixels of the screen, for the Window Manager port of the classic screen), as SetPortPix does, except that the port
// keeps its own pixel map record: GetPortPixMap still gives the handle inside the port, which a program of the classic launcher can
// read, where the handle of a pixel map that another owner made may be out of its reach.
void _QDPortUsePixels(CGrafPtr port, PixMapHandle pm) {
	struct QDPort *p = PORT_FROM(port);
	if (p == NULL || !QDPortIsLive(p) || p->pixMapOverride || pm == NULL || *pm == NULL || (*pm)->baseAddr == NULL)
		return;
	const PixMap *src = *pm;
	switch (src->pixelSize) {
		case 1: case 2: case 4: case 8: case 16: case 32: break;
		default: return;
	}
	if (p->ownsPixels) {
		QDPixelsDispose(p->heldPixels);
		p->heldPixels = p->pixels;
		p->ownsPixels = false;
	}
	p->pixMap = *src;
	p->pixels = src->baseAddr;
	p->rowBytes = (size_t) (src->rowBytes & 0x3FFF);
	p->length = p->rowBytes * (size_t) (src->bounds.bottom - src->bounds.top);
	QDPortSyncBitMapView(p);
	// the color fields of the record are pixel values of these pixels
	QDPortUpdateColorIndex(p, true);
	QDPortUpdateColorIndex(p, false);
}

PixMapHandle GetGWorldPixMap(GWorldPtr offscreenGWorld) {
	return GetPortPixMap(offscreenGWorld);
}

// The port that a pixel map handle belongs to (the handle is the address of a field of the port), or NULL for the handle
// of any other pixel map.
struct QDPort *QDPortFromPixMapHandle(PixMapHandle pm) {
	if (pm == NULL)
		return NULL;
	struct QDPort *port = (struct QDPort *) ((char *) pm - offsetof(struct QDPort, pixMapPtr));
	if (!QDPortIsLive(port))
		return NULL;
	QDPortTakeRowBytes(port);
	return port;
}

// The rowBytes field of the pixel map is what QuickDraw goes by (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record"), and a
// program may store another row length there for the pixels of its own world, the one it then writes them with. It is taken when its rows
// hold the width and fit the block the world was made with. (The field has the low 14 bits only: a longer row is Darling's to keep.)
void QDPortTakeRowBytes(struct QDPort *p) {
	if (p == NULL || !QDPortIsLive(p) || !p->ownsPixels || p->screenMapped || p->rowBytes > 0x3FFF)
		return;

	size_t rowBytes = (size_t) (p->pixMap.rowBytes & 0x3FFF);
	if (rowBytes == p->rowBytes)
		return;

	size_t width = (size_t) (p->pixMap.bounds.right - p->pixMap.bounds.left);
	size_t height = (size_t) (p->pixMap.bounds.bottom - p->pixMap.bounds.top);
	// (length is the size of the block, which stays)
	if (rowBytes * 8 < width * (size_t) p->pixMap.pixelSize || rowBytes * height > p->length)
		return;
	p->rowBytes = rowBytes;
	QDPortSyncBitMapView(p);
}

// The pixels never move or get purged (QDWorldPixelsNew), so locking always succeeds; the lock state is kept for GetPixelsState.
// QUIRK: in the pixel map of a program (one that is neither a port's nor a device's), bit 1 of pmVersion says that baseAddr
// holds a handle to the pixels and not their address. GetPixBaseAddr gives the address in the handle's block, and
// LockPixels of a map of version 2 locks the handle, stores that address in baseAddr and makes the version 1. Not
// documented. Observed black-box on Mac OS X 10.14.4 (i386, tier 2) for the versions 0 to 10; games build such maps for
// patterns. Test: tests/src/qd_pixmap_handle.c.
static Handle handleOfPixels(PixMapHandle pm) {
	if (pm == NULL || *pm == NULL || !((*pm)->pmVersion & 2) || (*pm)->baseAddr == NULL || QDPortFromPixMapHandle(pm)
			|| QDDeviceOwnsPixMap(pm))
		return NULL;
	return (Handle) (*pm)->baseAddr;
}

Boolean LockPixels(PixMapHandle pm) {
	struct QDPort *port = QDPortFromPixMapHandle(pm);
	if (port) {
		port->pixelsState = (SInt8) (port->pixelsState | 0x80);
		port->exposed = true;
	}
	Handle pixels = handleOfPixels(pm);
	if (pixels && (*pm)->pmVersion == 2) {
		HLock(pixels);
		(*pm)->baseAddr = *pixels;
		(*pm)->pmVersion = 1;
	}
	return pm != NULL;
}

void UnlockPixels(PixMapHandle pm) {
	struct QDPort *port = QDPortFromPixMapHandle(pm);
	if (port)
		port->pixelsState = (SInt8) (port->pixelsState & ~0x80);
}

Ptr GetPixBaseAddr(PixMapHandle pm) {
	if (pm == NULL || *pm == NULL)
		return NULL;
	Handle pixels = handleOfPixels(pm);
	return pixels ? *pixels : (*pm)->baseAddr;
}

// A port's pixel map carries the full row size; any other pixel map has the 14 bits of its rowBytes.
long GetPixRowBytes(PixMapHandle pm) {
	if (pm == NULL || *pm == NULL)
		return 0;
	struct QDPort *port = QDPortFromPixMapHandle(pm);
	return port ? (long) port->rowBytes : (long) ((*pm)->rowBytes & 0x3FFF);
}

short GetPixDepth(PixMapHandle pm) {
	if (pm == NULL || *pm == NULL)
		return 0;
	return (*pm)->pixelSize;
}

void GetPixBounds(PixMapHandle pixMap, Rect *bounds) {
	if (pixMap == NULL || *pixMap == NULL)
		SetRect(bounds, 0, 0, 0, 0);
	else
		*bounds = (*pixMap)->bounds;
}

Rect *GetPortBounds(CGrafPtr port, Rect *rect) {
	if (port == NULL)
		SetRect(rect, 0, 0, 0, 0);
	else
		*rect = PORT_FROM(port)->portRect;
	return rect;
}

void SetPort(GrafPtr port) {
	QDCallerPortsPublish();
	gCurrentPort = (GrafPtr) PORT_FROM(port);
}

void GetPort(GrafPtr *port) {
	if (port != NULL) {
		QDCallerPortsPublish();
		*port = QDPortAddress((struct QDPort *) gCurrentPort);
	}
}

Boolean QDSwapPort(CGrafPtr inNewPort, CGrafPtr *outOldPort)
{
	GrafPtr oldPort;
	GetPort(&oldPort);
	if (outOldPort)
		*outOldPort = oldPort;
	if (oldPort == inNewPort)
		return false;
	SetPort(inNewPort);
	return true;
}

// The current port, as the QuickDraw global thePort holds it
GrafPtr GetQDGlobalsThePort(void) {
	QDCallerPortsPublish();
	return QDPortAddress((struct QDPort *) gCurrentPort);
}

// A port of the depth and bounds of the main screen, what OpenCPort makes of a port record (Inside Macintosh: Imaging With
// QuickDraw, "Color QuickDraw", and the Carbon porting notes: CreateNewPort replaces OpenCPort). NULL when there is no
// memory for it.
CGrafPtr CreateNewPort(void) {
	Rect bounds = { 0, 0, 480, 640 };
	GDHandle main = GetMainDevice();
	if (main != NULL && *main != NULL && !EmptyRect(&(*main)->gdRect))
		bounds = (*main)->gdRect;
	GWorldPtr world = NULL;
	if (_QDNewSystemGWorld(&world, 0, &bounds) != noErr)
		return NULL;
	((struct QDPort *) world)->openedPort = true;
	return (CGrafPtr) world;
}

extern CGDirectDisplayID QDGetCGDirectDisplayID(GDHandle gdh);
extern GDHandle DMGetFirstScreenDevice(Boolean activeOnly);
extern GDHandle DMGetNextScreenDevice(GDHandle theDevice, Boolean activeOnly);

// A port covering the display identified by inCGDisplayID (falls back to CGDisplayBounds when the display is not yet in
// QuickDraw's device list). GUESS: like CreateNewPort's, the port is offscreen: what is drawn into it does not reach the
// display. Its bounds are the display's in global coordinates. Returns NULL for an invalid display ID, empty/out-of-range bounds, or allocation failure.
CGrafPtr CreateNewPortForCGDisplayID(UInt32 inCGDisplayID) {
	if (inCGDisplayID == 0)
		return NULL;
	Rect bounds = { 0, 0, 0, 0 };
	GDHandle d = DMGetFirstScreenDevice(false);
	while (d != NULL) {
		if (QDGetCGDirectDisplayID(d) == (CGDirectDisplayID) inCGDisplayID) {
			if (*d != NULL)
				bounds = (*d)->gdRect;
			break;
		}
		d = DMGetNextScreenDevice(d, false);
	}
	if (EmptyRect(&bounds)) {
		CGRect cg = CGDisplayBounds((CGDirectDisplayID) inCGDisplayID);
		double right = cg.origin.x + cg.size.width;
		double bottom = cg.origin.y + cg.size.height;
		if (!(cg.size.width > 0 && cg.size.height > 0)
			|| !(cg.origin.x >= -32768.0 && right <= 32767.0 && cg.origin.y >= -32768.0 && bottom <= 32767.0))
			return NULL;
		bounds.left = (short) cg.origin.x;
		bounds.top = (short) cg.origin.y;
		bounds.right = (short) right;
		bounds.bottom = (short) bottom;
	}
	if (EmptyRect(&bounds))
		return NULL;
	GWorldPtr world = NULL;
	if (_QDNewSystemGWorld(&world, 0, &bounds) != noErr)
		return NULL;
	((struct QDPort *) world)->openedPort = true;
	return (CGrafPtr) world;
}

// Disposes of a port of CreateNewPort; NULL does nothing
void DisposePort(CGrafPtr port) {
	if (port != NULL)
		DisposeGWorld((GWorldPtr) port);
}

QDErr LockPortBits(GrafPtr port) {
	if (port == NULL)
		return gQDError = paramErr;
	PORT_FROM(port)->lockCount++;
	PORT_FROM(port)->exposed = true;
	return gQDError = noErr;
}

QDErr UnlockPortBits(GrafPtr port) {
	if (port == NULL)
		return gQDError = paramErr;
	// The documentation has code that modifies the port bits directly hold the lock, so the unlock is when they changed.
	PORT_FROM(port)->changed = true;
	if (PORT_FROM(port)->lockCount > 0)
		PORT_FROM(port)->lockCount--;
	return gQDError = noErr;
}

void QDFlushPortBuffer(CGrafPtr port, RgnHandle region) {
	if (port == NULL)
		return;
	if (QDPortIsLive(PORT_FROM(port)) && PORT_FROM(port)->bitsRedirected)
		return; // the port draws into a BitMap of the program, which is not what the window shows
	CFDictionaryRef info = NULL;
	Rect bounds;
	// A region without area has nothing to flush.
	if (region != NULL && EmptyRgn(region))
		return;
	if (region != NULL) {
		GetRegionBounds(region, &bounds);
		const CFStringRef keys[4] = {CFSTR("top"), CFSTR("left"), CFSTR("bottom"), CFSTR("right")};
		const short values[4] = {bounds.top, bounds.left, bounds.bottom, bounds.right};
		CFNumberRef numbers[4];
		for (int i = 0; i < 4; i++)
			numbers[i] = CFNumberCreate(kCFAllocatorDefault, kCFNumberShortType, &values[i]);
		info = CFDictionaryCreate(kCFAllocatorDefault, (const void **) keys, (const void **) numbers, 4,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		for (int i = 0; i < 4; i++)
			CFRelease(numbers[i]);
	}
	// What was flushed is no longer waiting to be.
	struct QDPort *p = PORT_FROM(port);
	if (QDPortIsLive(p)) {
		if (p->dirtyRgn) {
			if (region)
				DiffRgn(p->dirtyRgn, region, p->dirtyRgn);
			else
				SetEmptyRgn(p->dirtyRgn);
		}
		if (region == NULL)
			p->changed = false;
		p->lastFlush = QDNow();
		p->flushShadowValid = false;
	}
	CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
			CFSTR(kQDFlushNotificationName), port, info, true);
	if (info != NULL)
		CFRelease(info);
}

// ---------------------------------------------------------------- the window ports as the display's memory

// In Mac OS up to 9 (and in the Classic environment) a window's port draws into the screen's own memory. Its pixel map describes
// the whole main display: baseAddr is the first pixel of the display, rowBytes the display's row size, and bounds the display's
// rectangle in the window's local coordinates (the top left of the display is at minus the global position of the window's top
// left), so that the pixel at local (x, y) is at baseAddr + (y - bounds.top) * rowBytes + (x - bounds.left) * bytes per pixel.
// A program of that era that writes pixels directly computes the address that way, or from the global position of the point
// (LocalToGlobal), and both end at the same byte. Reference: Inside Macintosh: Imaging With QuickDraw, "The BitMap Record" and
// "The PixMap Record".
// A program written for Mac OS X takes a window's pixels as its own, the first pixel being the origin of its local coordinates,
// so only the applications of the classic launcher (_QDSetWindowPortsOnScreen, which sets gWindowPortsOnScreen) get the display's memory.

// What a program of that era wrote straight into the screen's memory (CGDisplayBaseAddress) shows over its windows: on a Mac the
// windows' pixels were in that memory, so a pixel written there replaced the window's own at that position until the window drew there
// again (an update, or QuickDraw drawing into the window). The windows here keep their pixels in buffers of their own, so the pixels
// written to the screen's memory are copied into the buffer of each window port they fall in, which draws them with the rest of
// the window's pixels from the next flush. CoreGraphics tells which part of the display changed, with the screen's memory as it was
// before, so that only the pixels that changed are copied (the window's own drawing between them stays); the ports that do not have
// the pixel size of the display are left as they are.
extern CGError _CGSDisplaySetFramebufferDamageHandler(CGDirectDisplayID display,
		void (*handler)(CGDirectDisplayID display, CGRect damage, const void *before, size_t beforeRowBytes));
extern CGError _CGSDisplayCollectFramebufferDamage(CGDirectDisplayID display, CGRect area);

// Whether what the program wrote is applied to the window ports (the handler is installed)
static Boolean gScreenWritesTaken;

// Whether the portBits of a window port is the screen's memory (_QDSetPortBitsAreScreen, below)
static Boolean gPortBitsAreScreen;

static void screenWritesDamage(CGDirectDisplayID display, CGRect damage, const void *before, size_t beforeRowBytes) {
	const char *screen = CGDisplayBaseAddress(display);
	size_t screenRowBytes = CGDisplayBytesPerRow(display), depth = CGDisplayBitsPerPixel(display);

	if (screen == NULL || screenRowBytes == 0 || depth == 0 || !gWindowPortsOnScreen)
		return;
	QDWindowPortsTakeScreenWrites(screen, before, screenRowBytes, depth, (int) damage.origin.x, (int) damage.origin.y,
		(int) (damage.origin.x + damage.size.width), (int) (damage.origin.y + damage.size.height));
}

// Whether the program is one of the classic launcher, which asked for the display's memory as its windows' pixels: its calls follow
// Inside Macintosh where Mac OS X differs.
Boolean _QDIsClassicEnvironment(void) {
	return gWindowPortsOnScreen;
}

void _QDSetWindowPortsOnScreen(Boolean on) {
	gWindowPortsOnScreen = on;
	if (on)
		gScreenWritesTaken = _CGSDisplaySetFramebufferDamageHandler(CGMainDisplayID(), screenWritesDamage) == kCGErrorSuccess;
}

// What the program wrote into the screen's memory before this moment is applied to the window ports now, in the part of the port
// that is about to be drawn into or read (`local`, in the port's coordinates; NULL: the whole port), instead of when the display next
// shows it: the order of the writes and the drawing in time decides what is there, so a QuickDraw call that follows a write
// replaces it and a write that follows the call replaces the drawing. Only the window ports that are on the screen have anything
// to take; the cost follows the size of the part, and is nothing for a program that does not write to the screen's memory.
void QDPortTakeScreenWrites(struct QDPort *p, const Rect *local) {
	if (!gScreenWritesTaken || !gWindowPortsOnScreen || !p->isWindowPort || p->pixMapOverride || p->bitsRedirected)
		return;
	Rect area = local != NULL ? *local : p->portRect;
	int dh = p->globalOrigin.h - p->portRect.left, dv = p->globalOrigin.v - p->portRect.top;
	if (area.right <= area.left || area.bottom <= area.top)
		return;
	// what is drawn there goes into the screen's memory too once the call is over (QDWindowPortsComposeOnScreen)
	Rect drawn;

	if (SectRect(&area, &p->portRect, &drawn)) {
		if (EmptyRect(&p->composeArea))
			p->composeArea = drawn;
		else
			UnionRect(&p->composeArea, &drawn, &p->composeArea);
	}
	_CGSDisplayCollectFramebufferDamage(CGMainDisplayID(), CGRectMake(area.left + dh, area.top + dv, area.right - area.left, area.bottom - area.top));
}

// A program of Mac OS before Color QuickDraw, or one that makes its windows with NewWindow rather than NewCWindow, reads the port of
// such a window as a GrafPort: the BitMap that is portBits (baseAddr at offset 2, rowBytes at 6, bounds at 8) says where the window's
// pixels are, and the program writes to them. A window port of the classic launcher that NewWindow made has that BitMap in the first
// 16 bytes of its record, where a CGrafPort has the handle of its pixel map and the version 0xC000, and the BitMap follows the port's
// pixel map (the pixels in the display's memory, below 16 MiB for a program of 24-bit addressing, and their bounds). Reference:
// Inside Macintosh: Imaging With QuickDraw, "GrafPort" and "CGrafPort"; Macintosh Toolbox Essentials, "NewWindow" and "NewCWindow".
//
// A window port that has the display's memory laid out for it (updateScreenMapping) keeps those pixels in a buffer of its own, which the
// Window Manager composes into the display's memory. What the program is told in portBits for such a port is the display's memory itself
// (qd.screenBits): a program of that era draws into portBits.baseAddr and reads and writes the screen through qd.screenBits, and the two
// are one memory on a Mac (Inside Macintosh: Imaging With QuickDraw, "GrafPort": the portBits of a window is the screen's BitMap).
// Only for a display of the depth of the window's pixels, whose rows the BitMap can describe.

// Called by the Window Manager when the classic screen starts (_HIClassicScreenBegin) and by the launcher of 68k programs: the portBits of
// a window port describe the display's memory. With windows of the window system (each composed from a buffer of its own) what the program
// writes there is copied into the windows it falls in (screenWritesDamage), and what QuickDraw draws in the windows is composed into that
// memory after each call of the program (QDWindowPortsComposeOnScreen), so that the memory holds what the windows show.
void _QDSetPortBitsAreScreen(Boolean on) {
	gPortBitsAreScreen = on;
}

// Called by the Window Manager when the classic screen starts (_HIClassicScreenBegin): the display's memory is composed by it from all the
// windows and is all there is to see.
static Boolean gClassicScreen;
static Boolean displayView(Boolean screenMapped, short pixelSize, Ptr *base, short *rowBytes);
static Boolean displayMemory(short pixelSize, Ptr *base, short *rowBytes);

void _QDSetClassicScreen(Boolean on) {
	gClassicScreen = on;
}

// The bit map of a window's port is the screen's, so a transfer into it that is not one into the current port (which is clipped to the port's
// visible region) reaches the screen also outside the window's rectangle and, on the classic screen, where other windows cover the window
// (Inside Macintosh: Imaging With QuickDraw, "CopyBits"). If that is so for `local` (a rectangle of the port's coordinates), gives the pixel
// map of the screen's memory in the port's coordinates to draw into: the pixels written there are taken into the windows that show there.
// With windows that the host's window system stacks, only a rectangle wholly outside the window goes to the screen's memory; where the
// window is visible, and in the rest, the port's own pixels are the place.
Boolean QDPortCoveredScreenPixMap(struct QDPort *p, const Rect *local, PixMap *screen) {
	Ptr base;
	short rowBytes;
	Rect inside;

	if (!p->isWindowPort || p->bitsRedirected || p->pixMapOverride || p->visRgn == NULL || EmptyRect(local))
		return false;
	if (!gClassicScreen) {
		if (SectRect(local, &p->portRect, &inside) || !QDWindowPortsAreScreenMemory() || !p->screenMapped
				|| !displayMemory(p->pixMap.pixelSize, &base, &rowBytes))
			return false;
	} else {
		if (!displayView(p->screenMapped, p->pixMap.pixelSize, &base, &rowBytes))
			return false;
		RgnHandle covered = NewRgn();
		if (covered == NULL)
			return false;
		RectRgn(covered, local);
		DiffRgn(covered, p->visRgn, covered);
		Boolean any = !EmptyRgn(covered);
		DisposeRgn(covered);
		if (!any)
			return false;
	}
	*screen = p->pixMap;
	screen->baseAddr = base;
	screen->rowBytes = (short) (rowBytes | 0x8000);
	return true;
}

Boolean QDPortBitsAreScreenMemory(void) {
	return gPortBitsAreScreen && QDWindowPortsAreScreenMemory();
}

Boolean QDWindowPortsAreScreenMemory(void) {
	return gWindowPortsOnScreen && gScreenWritesTaken;
}

// The window ports of a classic program are the screen's memory, so what QuickDraw draws in a window replaces what the program wrote into
// the screen's memory there, and a value the program writes there afterwards replaces QuickDraw's pixel, also the value it had written
// before QuickDraw drew. The writes are found by comparing the memory with what it held before (screenWritesDamage), so the memory must
// hold what QuickDraw drew before the program writes again: what a call drew is composed into it when the call is over. The 68k launcher
// does that after each call of the program (classic_screen_after, for the program whose portBits is the screen); a PowerPC program calls
// QuickDraw directly, so the drawing calls of QuickDraw compose when the outermost of them ends (a call nested in another does not).
static unsigned gScreenDrawingDepth;

void QDScreenDrawingBegin(void) {
	__atomic_add_fetch(&gScreenDrawingDepth, 1, __ATOMIC_RELAXED);
}

void QDScreenDrawingEnd(void) {
	if (__atomic_sub_fetch(&gScreenDrawingDepth, 1, __ATOMIC_RELAXED) == 0 && !gPortBitsAreScreen && QDWindowPortsAreScreenMemory())
		_QDWindowPortsComposeOnScreen();
}

static Boolean displayMemory(short pixelSize, Ptr *base, short *rowBytes) {
	CGDirectDisplayID display = CGMainDisplayID();
	void *address = CGDisplayBaseAddress(display);
	size_t bytes = CGDisplayBytesPerRow(display);

	if (address == NULL || bytes == 0 || bytes > 0x3FFF || (size_t) pixelSize != CGDisplayBitsPerPixel(display))
		return false;
	*base = (Ptr) address;
	*rowBytes = (short) bytes;
	return true;
}

static Boolean displayView(Boolean screenMapped, short pixelSize, Ptr *base, short *rowBytes) {
	return gPortBitsAreScreen && screenMapped && displayMemory(pixelSize, base, rowBytes);
}

void QDPortSyncBitMapView(struct QDPort *p) {
	if (!p->grafPortLayout)
		return;
	unsigned char *bits = (unsigned char *) p + 2;
	Ptr base = p->pixMap.baseAddr;
	short rowBytes = (short) (p->pixMap.rowBytes & 0x3FFF);

	if (!p->bitsRedirected && !p->pixMapOverride)
		displayView(p->screenMapped, p->pixMap.pixelSize, &base, &rowBytes);
	memcpy(bits, &base, sizeof base);
	memcpy(bits + 4, &rowBytes, sizeof rowBytes);
	memcpy(bits + 6, &p->pixMap.bounds, sizeof p->pixMap.bounds);
}

// The port draws into its own pixels again, the ones that SetPortBits set aside (the same memory as before, which the program may hold
// the address of through its copy of portBits).
void QDPortRestoreOwnBits(struct QDPort *p) {
	if (!p->bitsRedirected)
		return;
	p->bitsRedirected = false;
	p->pixels = p->ownBits.pixels;
	p->pixMap = p->ownBits.pixMap;
	p->length = p->ownBits.length;
	p->rowBytes = p->ownBits.rowBytes;
	p->ownsPixels = p->ownBits.ownsPixels;
	p->screenMapped = p->ownBits.screenMapped;
	p->screenMappedByMmap = p->ownBits.screenMappedByMmap;
	QDPortSyncBitMapView(p);
}

// SetPortBits of classic QuickDraw for a window port that has the BitMap in its record (_QDPortUseGrafPortLayout): the port draws into
// the BitMap of the program (1 bit a pixel: baseAddr, rowBytes, bounds, which stay the program's), or into its own pixels again when the
// BitMap is the one the window had (its saved portBits). A BitMap is one bit a pixel whatever the depth of the window's own pixels (a
// GrafPort on a screen of 8 bits draws at that depth only into the screen's memory): the port draws at 1 bit a pixel, 0 white and 1
// black, until it gets its own pixels back. Reference: Inside Macintosh: Imaging With QuickDraw, "SetPortBits" and "BitMap".
// Returns false when the port did not take it (not a GrafPort layout, a BitMap that does not hold its rows).
Boolean _QDPortSetBitMap(CGrafPtr port, Ptr baseAddr, short rowBytes, const Rect *bounds) {
	struct QDPort *p = PORT_FROM(port);

	if (p == NULL || !QDPortIsLive(p) || !p->grafPortLayout || baseAddr == NULL || bounds == NULL)
		return false;
	// the BitMap the window had is the one its record showed: its own pixels, or the display's memory for a window port that has it
	Ptr shown = p->bitsRedirected ? p->ownBits.pixels : p->pixels;
	short displayRowBytes = 0;
	Boolean ownMapped = p->bitsRedirected ? p->ownBits.screenMapped : p->screenMapped;
	short ownDepth = p->bitsRedirected ? p->ownBits.pixMap.pixelSize : p->pixMap.pixelSize;

	if (!p->pixMapOverride)
		displayView(ownMapped, ownDepth, &shown, &displayRowBytes);
	if (p->bitsRedirected && (baseAddr == p->ownBits.pixels || baseAddr == shown)) {
		QDPortRestoreOwnBits(p);
		return true;
	}
	if (!p->bitsRedirected && (baseAddr == p->pixels || baseAddr == shown))
		return true;
	if (rowBytes <= 0 || (rowBytes & 0xC000) != 0 || bounds->right <= bounds->left || bounds->bottom <= bounds->top
		|| (bounds->right - bounds->left + 7) / 8 > rowBytes)
		return false;
	setAsideOwnBits(p);
	p->pixels = baseAddr;
	p->rowBytes = (size_t) rowBytes;
	p->length = (size_t) rowBytes * (size_t) (bounds->bottom - bounds->top);
	p->ownsPixels = false;
	p->screenMapped = false;
	p->screenMappedByMmap = false;
	p->pixMap.baseAddr = baseAddr;
	p->pixMap.rowBytes = (short) (kQDRowBytesFlag | (rowBytes & 0x3FFF));
	p->pixMap.bounds = *bounds;
	p->pixMap.pixelType = 0;
	p->pixMap.pixelSize = 1;
	p->pixMap.cmpCount = 1;
	p->pixMap.cmpSize = 1;
	p->pixMap.pixelFormat = 1; // k1MonochromePixelFormat
	p->pixMap.pmTable = NULL; // the 1-bit ramp: 0 is white, 1 is black (store and load in QDDrawing.c)
	QDPortSyncBitMapView(p);
	return true;
}

// SPI for the classic launcher, whose GrafPorts are ports of one bit a pixel here: the record keeps color numbers
void _QDPortUseColorNumbers(CGrafPtr port) {
	struct QDPort *p = PORT_FROM(port);

	if (p == NULL || !QDPortIsLive(p))
		return;
	p->colorNumbers = true;
	QDPortUpdateColorIndex(p, true);
	QDPortUpdateColorIndex(p, false);
}

// For the Window Manager (not an Apple API, exported on purpose like _QDPortOriginPixels): the window port of a classic program that
// NewWindow or GetNewWindow made gets the record of a GrafPort (whether the window shows the display's memory or has pixels of its own).
// Nothing happens for a port that is not live or is not a window port.
void _QDPortUseGrafPortLayout(CGrafPtr port) {
	struct QDPort *p = PORT_FROM(port);

	if (p == NULL || !QDPortIsLive(p) || !p->isWindowPort || p->grafPortLayout)
		return;
	p->chExtraState = p->chExtra;
	p->fracHPenState = p->fracHPen;
	p->grafPortLayout = true;
	p->exposed = true; // the program holds the address of the pixels in the record
	QDPortUpdateColorIndex(p, true);
	QDPortUpdateColorIndex(p, false);
	QDPortSyncBitMapView(p);
}

// Whether the origin pixel is where pixMap.bounds put the port rectangle: always in the display's memory, and in pixels of the port's own
// when the whole rectangle is inside them (SetPortBounds) and it is no window port. Else, and while redirected (SetOrigin leaves the set-aside bounds), it is the first.
static Boolean originFollowsBounds(const struct QDPort *port) {
	if (port->bitsRedirected)
		return port->ownBits.screenMapped;
	if (port->screenMapped)
		return true;
	if (port->isWindowPort)
		return false;
	const Rect *r = &port->portRect, *b = &port->pixMap.bounds;

	return r->left < r->right && r->top < r->bottom && r->left >= b->left && r->top >= b->top && r->right <= b->right
		&& r->bottom <= b->bottom && (size_t) (r->bottom - b->top) * port->rowBytes <= port->length
		&& (size_t) (r->right - b->left) * (size_t) port->pixMap.pixelSize <= port->rowBytes * 8;
}

// The pixel at the top left of the port rectangle, in the port's pixels or the display's memory (see originFollowsBounds).
// For 1, 2 and 4 bits a pixel it is the byte that holds that pixel, which the pixels before it in that byte (QDPortOriginSkip) precede.
Ptr QDPortOriginPixels(const struct QDPort *port) {
	// the window's own pixels, also while the port draws into a BitMap of the program
	Ptr pixels = port->bitsRedirected ? port->ownBits.pixels : port->pixels;
	const PixMap *map = port->bitsRedirected ? &port->ownBits.pixMap : &port->pixMap;
	size_t rowBytes = port->bitsRedirected ? port->ownBits.rowBytes : port->rowBytes;

	if (!originFollowsBounds(port))
		return pixels;
	size_t depth = (size_t) map->pixelSize;
	ptrdiff_t column = port->portRect.left - map->bounds.left;

	return pixels + (ptrdiff_t) (port->portRect.top - map->bounds.top) * (ptrdiff_t) rowBytes + columnByte(column, depth);
}

// The number of pixels of a row of 1, 2 or 4 bits a pixel that come before the origin pixel in its byte (0 for the other depths and for
// a port whose origin pixel is the first one)
size_t QDPortOriginSkip(const struct QDPort *port) {
	const PixMap *map = port->bitsRedirected ? &port->ownBits.pixMap : &port->pixMap;
	size_t depth = (size_t) map->pixelSize;

	if (depth >= 8 || !originFollowsBounds(port))
		return 0;
	return columnSkip(port->portRect.left - map->bounds.left, depth);
}

// The same for the Window Manager (not an Apple API, and exported on purpose, like QDPortSetGlobalOrigin).
Ptr _QDPortOriginPixels(CGrafPtr port) {
	return port != NULL ? QDPortOriginPixels(PORT_FROM(port)) : NULL;
}

// Gives the port's pixels back to the system, whichever way they came: the display's memory is a mapping of its own.
void QDPortFreePixels(struct QDPort *port) {
	free(port->flushShadow);
	port->flushShadow = NULL;
	port->flushShadowLength = 0;
	port->flushShadowValid = false;
	if (port->ownsPixels) {
		if (port->screenMapped && port->screenMappedByMmap)
			munmap(port->pixels, port->length);
		else
			QDPixelsDispose(port->pixels);
	}
	port->screenMapped = false;
	port->screenMappedByMmap = false;
	port->ownsPixels = false;
}

// Moves the content of a window port into a buffer laid out as `rowBytes` and `bounds` say (the display's memory or the window's
// own pixels) and takes the old pixels down.
static void portAdopt(struct QDPort *p, Ptr pixels, size_t length, size_t rowBytes, const Rect *bounds, Boolean mapped) {
	size_t depth = (size_t) p->pixMap.pixelSize, bytes = depth / 8;
	const char *from = QDPortOriginPixels(p);
	size_t fromRowBytes = p->rowBytes, fromSkip = QDPortOriginSkip(p);
	char *to = pixels;
	size_t toSkip = 0;

	// What both layouts have pixels for (a layout of the display's memory has them for the part of the window that is on the display)
	Rect have = p->portRect, will = p->portRect, both;

	if (p->screenMapped)
		SectRect(&p->portRect, &p->pixMap.bounds, &have);
	if (mapped)
		SectRect(&p->portRect, bounds, &will);
	if (!SectRect(&have, &will, &both))
		both = (Rect) { 0, 0, 0, 0 };
	if (mapped) {
		ptrdiff_t column = p->portRect.left - bounds->left;

		to += (ptrdiff_t) (p->portRect.top - bounds->top) * (ptrdiff_t) rowBytes + columnByte(column, depth);
		toSkip = columnSkip(column, depth);
	}
	size_t x0 = (size_t) (both.left - p->portRect.left), x1 = (size_t) (both.right - p->portRect.left);
	size_t y0 = (size_t) (both.top - p->portRect.top), y1 = (size_t) (both.bottom - p->portRect.top);

	if (depth >= 8) {
		for (size_t y = y0; y < y1; y++)
			memcpy(to + y * rowBytes + x0 * bytes, from + y * fromRowBytes + x0 * bytes, (x1 - x0) * bytes);
	} else {
		// 1, 2 and 4 bits: the pixels are packed, the leftmost in the high bits of a byte, and the rows do not start at the same bit
		unsigned mask = (1u << depth) - 1;

		for (size_t y = y0; y < y1; y++)
			for (size_t x = x0; x < x1; x++) {
				size_t fromBit = (fromSkip + x) * depth, toBit = (toSkip + x) * depth;
				unsigned value = ((unsigned char) from[y * fromRowBytes + fromBit / 8] >> (8 - depth - fromBit % 8)) & mask;
				unsigned shift = (unsigned) (8 - depth - toBit % 8);
				unsigned char *byte = (unsigned char *) &to[y * rowBytes + toBit / 8];

				*byte = (unsigned char) ((*byte & ~(mask << shift)) | (value << shift));
			}
	}
	QDPortFreePixels(p);
	p->pixels = pixels;
	p->ownsPixels = true;
	p->screenMapped = mapped;
	p->length = length;
	p->rowBytes = rowBytes;
	p->pixMap.baseAddr = pixels;
	p->pixMap.rowBytes = (short) (kQDRowBytesFlag | (rowBytes & 0x3FFF));
	p->pixMap.bounds = *bounds;
}

// The memory for a layout of the display of `length` bytes: in the record heap when it fits there (it is within the reach of a program that
// addresses 24 bits, and the screen of a classic program of that kind is placed there too) and in a mapping of its own otherwise (a
// screen too large for the heap). NULL when there is no memory; *byMmap tells which kind it is.
static void *screenLayoutMemory(size_t length, Boolean *byMmap) {
	void *region = _RecordNewPtr(length);

	*byMmap = false;
	if (region != NULL) {
		memset(region, 0, length);
		return region;
	}
	region = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (region == MAP_FAILED)
		return NULL;
	*byMmap = true;
	return region;
}

// A window port of the classic launcher has the display's memory as its pixels, laid out as the comment above says, from the moment it is
// made (portSetup) and wherever it is later. A program of another kind has pixels of its own, the size of the port's rectangle. Called
// whenever the position, the size or the format of the port changes.
static void updateScreenMapping(struct QDPort *p) {
	if (!p->isWindowPort || p->pixMapOverride || p->bitsRedirected)
		return;
	CGDirectDisplayID display = CGMainDisplayID();
	size_t screenWidth = CGDisplayPixelsWide(display), screenHeight = CGDisplayPixelsHigh(display);
	// The pixels of a window are the screen's: whatever its size or place (also one that is partly or wholly off the display, or larger
	// than it), the display's memory is laid out for the window, and its pixels are the part of it that is on the display.
	if (gWindowPortsOnScreen && screenWidth > 0 && screenHeight > 0) {
		size_t rowBytes = QDScreenRowBytes(screenWidth, p->pixMap.pixelSize), length = rowBytes * screenHeight;
		Rect bounds;

		bounds.left = (short) (p->portRect.left - p->globalOrigin.h);
		bounds.top = (short) (p->portRect.top - p->globalOrigin.v);
		bounds.right = (short) (bounds.left + (short) screenWidth);
		bounds.bottom = (short) (bounds.top + (short) screenHeight);
		if (p->screenMapped && p->rowBytes == rowBytes && p->length == length
			&& memcmp(&bounds, &p->pixMap.bounds, sizeof bounds) == 0)
			return;
		Boolean byMmap;
		void *region = screenLayoutMemory(length, &byMmap);

		if (region == NULL)
			return; // the window keeps the pixels it has
		portAdopt(p, region, length, rowBytes, &bounds, true);
		p->screenMappedByMmap = byMmap;
		_QDWindowPortsShownChanged();
	} else if (p->screenMapped) {
		QDPortUnmapScreen(p);
	}
}

void QDPortUpdateScreenMapping(struct QDPort *p) {
	updateScreenMapping(p);
	QDPortSyncBitMapView(p);
}

// The display's memory for a port that is being set up: a layout of `length` bytes with rows of `rowBytes` bytes (see
// updateScreenMapping). False when there is no memory.
static Boolean mapScreenLayout(struct QDPort *p, size_t rowBytes, size_t length) {
	Boolean byMmap;
	void *region = screenLayoutMemory(length, &byMmap);

	if (region == NULL)
		return false;
	p->pixels = region;
	p->length = length;
	p->rowBytes = rowBytes;
	p->ownsPixels = true;
	p->screenMapped = true;
	p->screenMappedByMmap = byMmap;
	return true;
}

// The window port has pixels of its own again (SetPortPix and the change of the pixel format work on those).
void QDPortUnmapScreen(struct QDPort *p) {
	if (!p->screenMapped)
		return;
	size_t width = (size_t) (p->portRect.right - p->portRect.left), height = (size_t) (p->portRect.bottom - p->portRect.top);
	size_t rowBytes = QDPortRowBytes(width, p->pixMap.pixelSize), length = rowBytes * height;
	Ptr own = _RecordNewPtr(length);

	if (own != NULL)
		portAdopt(p, own, length, rowBytes, &p->portRect, false);
}

QDErr QDError(void) {
	return gQDError;
}

#endif /* !__LP64__ */
