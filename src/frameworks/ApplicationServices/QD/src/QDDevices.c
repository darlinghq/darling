/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Graphics devices (32-bit only, as on macOS): the screens, as they are in the device list, and the device of an
// offscreen graphics world. A screen has the depth of the display, 32 bits, and for a program of the era of 256 colors
// the depths 1, 2, 4 and 8 (indexed through the color table of the device) and 16, which SetDepth switches to (see HasDepth). A device is a GDevice record behind a handle with a PixMap that describes it. The
// device list has one entry for every active display, the main one first; GetGDevice and SetGDevice keep the current
// device. Reference: Inside Macintosh: Imaging With QuickDraw, "Graphics Devices", and the QuickDraw Reference (Carbon).
// What a device of this system holds was observed black-box on Mac OS X 10.14.4 (i386, tier 2); see
// tests/src/qd_gdevice.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/Gestalt.h>
#include <CoreGraphics/CGDirectDisplay.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The release of the SDK the main program was linked against, packed as 0x00MMmm00 (libdyld; 0 when it has none)
extern uint32_t dyld_get_program_sdk_version(void);

// The framebuffer of the CoreGraphics display, which a program of the era before Mac OS X 10.6 draws into (see
// CGDisplayBaseAddress): QuickDraw tells it the depth of the screen device and the colors of its table.
extern CGError _CGSDisplaySetFramebufferDepth(CGDirectDisplayID display, uint32_t bitsPerPixel);
extern CGError _CGSDisplaySetFramebufferPalette(CGDirectDisplayID display, const uint32_t *rgb, uint32_t count);

enum {
#ifdef __BIG_ENDIAN__
	kQDDisplayPixelFormat = 0x41524742,   // 'ARGB': the pixels of a display of a big-endian processor, 32 bits, alpha first in memory
#else
	kQDDisplayPixelFormat = 0x42475241,   // 'BGRA': the pixels of a display, 32 bits, blue first in memory
#endif
	// The attribute bits of gdFlags (Imaging With QuickDraw, "GDevice Attributes")
	kQDDeviceIsColor = 1 << 0,
	kQDDeviceNoDriver = 1 << 14,
	kQDDeviceIsMainScreen = 1 << 11,
	kQDDeviceIsScreen = 1 << 13,
	kQDDeviceScreenActive = 1 << 15,
	kQDLittle555PixelFormat = 0x4C353535,   // 'L555': 16 bits, the little-endian 1-5-5-5 of the display
#ifdef __BIG_ENDIAN__
	kQDScreen555PixelFormat = 16,           // k16BE555PixelFormat: the 1-5-5-5 of a big-endian processor
#else
	kQDScreen555PixelFormat = kQDLittle555PixelFormat,
#endif
	kQDClutType = 0,        // gdType values (Imaging With QuickDraw, "GDevice"): indexed, fixed colors, direct
	kQDDirectType = 2,
	kQDRowBytesFlag = 0x8000
};

// A device with what its handles point at: GDHandle -> master -> GDevice, gdPMap -> pixMapMaster -> pixMap.
// A device is a record that a program may read through its handle (gdRect, gdPMap, gdFlags), so it is made in the record heap with the
// ports and the regions: the heap that a program of a 24-bit address space can reach.
struct QDDevice {
	GDevice *master;
	GDevice device;
	PixMapPtr pixMapMaster;
	PixMap pixMap;
	CTabPtr tableMaster;
	ColorTable table;
	CGDirectDisplayID display;   // the display of a screen device, 0 for a device of an offscreen world
	CTabHandle clut;             // the table of the screen when it has 8 bits, made when first needed and never freed
	Handle inverseTable;         // gdITable: a handle of the Memory Manager, empty until MakeITable fills it
	unsigned char entryFlags[256];   // kQDEntryProtected and kQDEntryReserved of each entry of the table (ProtectEntry, ReserveEntry)
	short fbWidth, fbHeight, fbDepth;   // what baseAddr was asked for (a program of the era of direct screen access)
	uint32_t hwPalette[256];     // 0x00RRGGBB: the colors an 8-bit screen shows (what a video driver call set, or the device's table)
	Boolean hwPaletteSet;
	unsigned char gamma[3][256]; // the gamma ramp of the video driver, per channel, applied to hwPalette when it is shown
	Boolean gammaSet;
	struct QDDevice *next;
	struct QDDevice *nextWorld;  // the list of the devices that offscreen worlds made (gWorldDevices)
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct QDDevice *gScreens;   // the device list, the main display first
static GDHandle gCurrent;
static GDHandle gMainDeviceOverride, gDeviceListOverride;
static Boolean gMainDeviceSet, gDeviceListSet;
static struct QDDevice *gWorldDevices;   // the devices that makeWorldDevice made and that are not disposed of yet

static GDHandle handleOf(struct QDDevice *d)
{
	return &d->master;
}

static struct QDDevice *recordOf(GDHandle h)
{
	return h ? (struct QDDevice *) ((char *) h - offsetof(struct QDDevice, master)) : NULL;
}

// The record of a device that QuickDraw made (a screen's or an offscreen world's), or NULL for a handle that is not one of those. The
// device that a program makes for itself (a handle to a GDevice it allocated and set up) has none of the fields that follow the
// GDevice, such as the table of the entries that are protected or reserved, so these are not read for it.
static struct QDDevice *ownRecordOf(GDHandle h)
{
	struct QDDevice *found = NULL;

	if (!h)
		return NULL;
	pthread_mutex_lock(&gLock);
	for (struct QDDevice *d = gScreens; d && !found; d = d->next)
		if (handleOf(d) == h)
			found = d;
	for (struct QDDevice *d = gWorldDevices; d && !found; d = d->nextWorld)
		if (handleOf(d) == h)
			found = d;
	pthread_mutex_unlock(&gLock);
	return found;
}

// Whether the programs of this process draw into the screen: see screensTakeOtherDepths.
static Boolean screensTakeOtherDepths(void);

QD_HIDDEN Boolean QDDeviceOwnsPixMap(PixMapHandle pm)
{
	Boolean owns = false;

	pthread_mutex_lock(&gLock);
	for (struct QDDevice *d = gScreens; d && !owns; d = d->next)
		owns = pm == &d->pixMapMaster;
	for (struct QDDevice *d = gWorldDevices; d && !owns; d = d->nextWorld)
		owns = pm == &d->pixMapMaster;
	pthread_mutex_unlock(&gLock);
	return owns;
}

// The base address of the pixels of a screen: those of the framebuffer of the CoreGraphics display for a program that was
// linked against an SDK before 10.6 (what it draws there is shown, see CGDisplayBaseAddress), NULL otherwise (see
// PixMap32Bit for the quirk). The pixel maps of window ports are not part of it: a window keeps its own pixels, which
// the window system composites with the windows of the program (the framebuffer is shown behind them); on the Macs of
// that time a window's pixel map pointed into the screen, with the window's bounds as the offset. Making the windows of
// such a program draw into the framebuffer is not done here.
static void describeFramebuffer(struct QDDevice *d, short width, short height)
{
	if (!screensTakeOtherDepths()) {
		d->pixMap.baseAddr = NULL;
		return;
	}
	if (d->pixMap.baseAddr != NULL && d->fbWidth == width && d->fbHeight == height && d->fbDepth == d->pixMap.pixelSize)
		return;
	d->pixMap.baseAddr = (Ptr) CGDisplayBaseAddress(d->display);
	d->fbWidth = width;
	d->fbHeight = height;
	d->fbDepth = d->pixMap.pixelSize;
	// The pixels are in memory at 32 bits of address: the pixel map of such a screen is of version 4.
	d->pixMap.pmVersion = d->pixMap.baseAddr != NULL ? 4 : 0;
}

static void describeScreen(struct QDDevice *d)
{
	CGRect r = CGDisplayBounds(d->display);
	Rect rect = {(short) r.origin.y, (short) r.origin.x, (short) (r.origin.y + r.size.height), (short) (r.origin.x + r.size.width)};
	d->device.gdRect = rect;
	d->pixMap.bounds = rect;
	size_t pixels = (size_t) (rect.right - rect.left);
	size_t depth = (size_t) d->pixMap.pixelSize;
	size_t rowBytes = QDScreenRowBytes(pixels, (int) depth);
	d->pixMap.rowBytes = (short) (kQDRowBytesFlag | (rowBytes & 0x3FFF));
	describeFramebuffer(d, (short) (rect.right - rect.left), (short) (rect.bottom - rect.top));
}

// Every device has an inverse table and a preferred resolution for it (Inside Macintosh: Imaging With QuickDraw, "GDevice"),
// so that MakeITable and Color2Index can work on the current device's whichever device that is.
static void giveInverseTable(struct QDDevice *d)
{
	d->inverseTable = _RecordNewMMHandle(0);
	d->device.gdITable = d->inverseTable;
	d->device.gdResPref = 4;
}

static struct QDDevice *newScreen(CGDirectDisplayID display, Boolean main)
{
	struct QDDevice *d = _RecordNewPtr(sizeof(*d));
	if (!d)
		return NULL;
	d->master = &d->device;
	d->pixMapMaster = &d->pixMap;
	d->tableMaster = &d->table;
	d->display = display;
	d->device.gdRefNum = 129;
	d->device.gdType = kQDDirectType;   // the screen is 32 bit direct
	d->device.gdFlags = (short) (kQDDeviceScreenActive | kQDDeviceIsScreen | kQDDeviceIsColor | (main ? kQDDeviceIsMainScreen : 0));
	d->device.gdPMap = &d->pixMapMaster;
	giveInverseTable(d);
	d->pixMap.pmVersion = 0;
	d->pixMap.packType = 1;
	d->pixMap.hRes = d->pixMap.vRes = 72 << 16;
	d->pixMap.pixelType = 16;
	d->pixMap.pixelSize = 32;
	d->pixMap.cmpCount = 3;
	d->pixMap.cmpSize = 8;
	d->pixMap.pixelFormat = kQDDisplayPixelFormat;
	d->pixMap.pmTable = &d->tableMaster;
	d->table.ctFlags = 0;
	describeScreen(d);
	return d;
}

static void buildScreens(void)
{
	CGDirectDisplayID ids[16];
	uint32_t count = 0;
	CGGetActiveDisplayList(16, ids, &count);
	CGDirectDisplayID mainDisplay = CGMainDisplayID();
	struct QDDevice *head = newScreen(mainDisplay, true), *tail = head;
	for (uint32_t i = 0; head && i < count; i++) {
		if (ids[i] == mainDisplay)
			continue;
		struct QDDevice *d = newScreen(ids[i], false);
		if (!d)
			break;
		tail->next = d;
		tail->device.gdNextGD = handleOf(d);
		tail = d;
	}
	gScreens = head;
}

// The list of screens is made on first use and kept; the rectangles follow the displays at every call.
static struct QDDevice *screens(void)
{
	pthread_mutex_lock(&gLock);
	if (!gScreens)
		buildScreens();
	for (struct QDDevice *d = gScreens; d; d = d->next)
		describeScreen(d);
	struct QDDevice *head = gScreens;
	pthread_mutex_unlock(&gLock);
	return head;
}

GDHandle GetMainDevice(void)
{
	struct QDDevice *d = screens();
	pthread_mutex_lock(&gLock);
	GDHandle main = gMainDeviceSet ? gMainDeviceOverride : (d ? handleOf(d) : NULL);
	pthread_mutex_unlock(&gLock);
	return main;
}

GDHandle GetDeviceList(void)
{
	struct QDDevice *d = screens();
	pthread_mutex_lock(&gLock);
	GDHandle head = gDeviceListSet ? gDeviceListOverride : (d ? handleOf(d) : NULL);
	pthread_mutex_unlock(&gLock);
	return head;
}

void LMSetMainDevice(GDHandle value)
{
	pthread_mutex_lock(&gLock);
	gMainDeviceSet = true;
	gMainDeviceOverride = value;
	pthread_mutex_unlock(&gLock);
}

void LMSetDeviceList(GDHandle value)
{
	pthread_mutex_lock(&gLock);
	gDeviceListSet = true;
	gDeviceListOverride = value;
	pthread_mutex_unlock(&gLock);
}

void ScreenRes(short *scrnHRes, short *scrnVRes)
{
	GDHandle main = GetMainDevice();
	PixMapPtr map = main && (*main)->gdPMap ? *(*main)->gdPMap : NULL;
	if (scrnHRes)
		*scrnHRes = map ? (short) (map->hRes >> 16) : 0;
	if (scrnVRes)
		*scrnVRes = map ? (short) (map->vRes >> 16) : 0;
}

GDHandle GetNextDevice(GDHandle curDevice)
{
	return curDevice ? (*curDevice)->gdNextGD : NULL;
}

// The device of the list that has the largest part of the rectangle, in global coordinates.
// QUIRK: a rectangle that none of the screens intersects still gives a device (not NULL as the documentation says).
// Observed black-box on Mac OS X 10.14.4 (i386, tier 2): GetMaxDevice of a rectangle far off the one screen returns a
// non-NULL handle; which device it is was not observed, the main one is returned here. Test:
// tests/src/qd_gdevice.c (quirk_max_device_of_a_far_rectangle)
GDHandle GetMaxDevice(const Rect *globalRect)
{
	struct QDDevice *best = screens();
	if (!best || !globalRect)
		return best ? handleOf(best) : NULL;
	long bestArea = -1;
	struct QDDevice *found = best;
	for (struct QDDevice *d = best; d; d = d->next) {
		Rect section;
		long area = 0;
		if (SectRect(globalRect, &d->device.gdRect, &section))
			area = (long) (section.right - section.left) * (section.bottom - section.top);
		if (area > bestArea) {
			bestArea = area;
			found = d;
		}
	}
	return handleOf(found);
}

DeviceLoopDrawingUPP NewDeviceLoopDrawingUPP(DeviceLoopDrawingProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeDeviceLoopDrawingUPP(DeviceLoopDrawingUPP userUPP)
{
	(void) userUPP;
}

void InvokeDeviceLoopDrawingUPP(short depth, short deviceFlags, GDHandle targetDevice, long userData, DeviceLoopDrawingUPP userUPP)
{
	if (userUPP)
		userUPP(depth, deviceFlags, targetDevice, userData);
}

// DeviceLoop (Inside Macintosh: Imaging With QuickDraw, "Drawing in Multiple Devices"): the region is in the local coordinates of the
// current port. For each screen device that it touches, the current device is the device, the clip region is the region's part on
// the device, and the drawing procedure is called with the device's depth, its attribute flags (the bits TestDeviceAttribute asks
// for) and the device. The port's clip region and the current device are what they were before when it returns. Every device gets
// its own call, which is within what the book allows for a program that does not give singleDevices.
// GUESS: the flags passed to the procedure are the gdFlags of the device; the book names the color bit (bit 0) only.
void DeviceLoop(RgnHandle drawingRgn, DeviceLoopDrawingUPP drawingProc, long userData, DeviceLoopFlags flags)
{
	GrafPtr port;
	GDHandle saved = GetGDevice();
	RgnHandle savedClip = NULL, clip, part;
	Point origin = { 0, 0 };

	GetPort(&port);
	if (!drawingRgn || !drawingProc)
		return;
	clip = NewRgn();
	part = NewRgn();
	// a program that has no port yet (before it opens a window) gets the procedure called without a clip to cut
	if (port) {
		savedClip = NewRgn();
		GetClip(savedClip);
		LocalToGlobal(&origin);
	}
	for (GDHandle gd = GetDeviceList(); gd; gd = GetNextDevice(gd)) {
		Rect local = (*gd)->gdRect;

		// the device rectangle is global; the region and the clip are local to the port
		OffsetRect(&local, (short) -origin.h, (short) -origin.v);
		RectRgn(part, &local);
		SectRgn(drawingRgn, part, clip);
		if (EmptyRgn(clip) && !(flags & allDevices))
			continue;
		if (port) {
			SectRgn(clip, savedClip, clip);
			SetClip(clip);
		}
		SetGDevice(gd);
		InvokeDeviceLoopDrawingUPP((*(*gd)->gdPMap)->pixelSize, (*gd)->gdFlags, gd, userData, drawingProc);
		if (port)
			SetClip(savedClip);
	}
	SetGDevice(saved);
	if (port) {
		SetClip(savedClip);
		DisposeRgn(savedClip);
	}
	DisposeRgn(part);
	DisposeRgn(clip);
}

CGDirectDisplayID QDGetCGDirectDisplayID(GDHandle gdh)
{
	struct QDDevice *d = ownRecordOf(gdh);
	return d ? d->display : 0;
}

GDHandle DMGetFirstScreenDevice(Boolean activeOnly)
{
	return GetDeviceList();
}

GDHandle DMGetNextScreenDevice(GDHandle theDevice, Boolean activeOnly)
{
	return GetNextDevice(theDevice);
}

// Whether the attribute bit of the device is set (the attributes are the bits of gdFlags).
Boolean TestDeviceAttribute(GDHandle gdh, short attribute)
{
	if (!gdh || !*gdh || attribute < 0 || attribute > 15)
		return false;
	return ((*gdh)->gdFlags >> attribute) & 1;
}

// ---------------------------------------------------------------- depth

// Whether the screens of this process take the depths of the screens of the older releases (1, 2, 4, 8, 16 and
// 32 bits), or the 32 of the later ones. Mac OS X 10.14.4 (i386) and macOS 26.7.3 have one mode of 32 bits and nothing
// else on the one display that was observed (tier 2), whichever SDK the program was linked against (10.5, 10.6, 10.9 and
// 10.13 were tried on 10.14.4), so the programs linked against an SDK from 10.6 on keep seeing that. A program linked
// against an earlier SDK (or one that records none) comes from the time when 256 colors and thousands of colors were
// modes that games and many Carbon programs asked for, and gets those modes here (the documented behavior of HasDepth
// and SetDepth for a screen that has them). The cut-off at 10.6 is a guess: it is the SDK that the tools of this project
// record when none is asked for, and the first one that the programs of that time were not written for.
// Test: tests/src/qd_device_depth_old_sdk.c
static Boolean screensTakeOtherDepths(void)
{
	return dyld_get_program_sdk_version() < 0x000A0600;
}

static Boolean otherDepth(short depth)
{
	return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 || depth == 32;
}

// The depths whose pixels are indexes into a color table that the hardware palette of the screen also has (the 1-bit screen is
// white and black).
static Boolean paletteDepth(short depth)
{
	return depth == 2 || depth == 4 || depth == 8;
}

// Whether the screen device can be set to the depth. Returns the depth when it can and 0 when it cannot (that is the
// result of HasDepth); the flags that ask for color or grays are not looked at (observed black-box on Mac OS X 10.14.4
// (i386, tier 2): a request for a gray device on the color screen is answered as the one for a color device is). A device
// that is not a screen cannot change depth. Reference: Inside Macintosh: Imaging With QuickDraw, "Graphics Devices".
// Test: tests/src/qd_device_depth.c, and for the programs that see more depths tests/src/qd_device_depth_old_sdk.c
short HasDepth(GDHandle aDevice, short depth, short whichFlags, short flags)
{
	if (!aDevice || !*aDevice || !TestDeviceAttribute(aDevice, 13) || !(*aDevice)->gdPMap || !*(*aDevice)->gdPMap)
		return 0;
	if ((*(*aDevice)->gdPMap)->pixelSize == depth)
		return depth;
	return screensTakeOtherDepths() && otherDepth(depth) ? depth : 0;
}

static void pushScreenPalette(struct QDDevice *d);

// The pixel value of black or white in a map with this color table. The standard tables have white at 0 and black at the last entry (Imaging
// With QuickDraw, "Color Tables"), and that is the answer while the table has them there, or has them nowhere (a program that fades the
// screen changes all entries for a moment). A table that has the exact color at another entry gives that one.
unsigned QDTableInkValue(CTabHandle table, short depth, Boolean black)
{
	unsigned count = 1u << depth, standard = black ? count - 1 : 0, found = standard;
	unsigned short level = black ? 0 : 0xFFFF;

	if (!table || !*table)
		return standard;
	const ColorTable *ct = *table;
	for (int i = ct->ctSize; i >= 0; i--) {
		const ColorSpec *entry = &ct->ctTable[i];
		unsigned value = ct->ctFlags & 0x8000 ? (unsigned) i : (unsigned) (unsigned short) entry->value;

		if (value >= count || entry->rgb.red != level || entry->rgb.green != level || entry->rgb.blue != level)
			continue;
		if (value == standard)
			return standard;
		found = value;
	}
	return found;
}

// For the Window Manager (not an Apple API, exported on purpose like _QDPortOriginPixels): the same for the main screen, which paints the
// parts of the classic screen that are not windows' pixels with it
unsigned _QDScreenInkValue(short depth, Boolean black)
{
	GDHandle device = GetMainDevice();

	return QDTableInkValue(device && *device && (*device)->gdPMap && *(*device)->gdPMap ? (*(*device)->gdPMap)->pmTable : NULL, depth, black);
}

// The pixel description of a screen device for a depth: indexed (1, 2, 4 or 8 bits, the standard table of GetCTable), 1-5-5-5 (16)
// or the 32-bit BGRA of the display.
static void describeDepth(struct QDDevice *d, short depth)
{
	PixMap *pm = &d->pixMap;
	pm->pixelSize = depth;
	if (screensTakeOtherDepths())
		_CGSDisplaySetFramebufferDepth(d->display, (uint32_t) depth);
	if (depth == 8 || depth == 4 || depth == 2 || depth == 1) {
		// the system's standard table of the depth (white and black at 1 bit), not a 'clut' resource of the program, which GetCTable
		// would find first: the screen's table is the system's, a program changes it with SetEntries or the Palette Manager (Inside
		// Macintosh: Imaging With QuickDraw, "Graphics Devices"; Advanced Color Imaging, "Color Manager"). The handle is kept for the
		// life of the device. A program reads it through the pixel map (pmTable), so it is a record of the record heap like the device,
		// not a handle of the Memory Manager: that one is out of reach of a 24-bit program.
		CTabHandle fresh = QDStandardColorTable(depth);
		if (fresh) {
			size_t size = (size_t) GetHandleSize((Handle) fresh);
			if (d->clut == NULL)
				d->clut = (CTabHandle) _RecordNewMMHandle(size);
			else
				_RecordSetMMHandleSize((Handle) d->clut, size);
			if (d->clut && *d->clut)
				memcpy(*d->clut, *fresh, size);
			DisposeCTable(fresh);
		}
		if (d->clut)
			CTabChanged(d->clut);
		d->device.gdType = kQDClutType;
		pm->pixelType = 0;
		pm->cmpCount = 1;
		pm->cmpSize = (short) depth;
		pm->pixelFormat = depth;
		pm->pmTable = d->clut;
	} else {
		d->device.gdType = kQDDirectType;
		pm->pixelType = 16;
		pm->cmpCount = 3;
		pm->cmpSize = depth == 16 ? 5 : 8;
		pm->pixelFormat = depth == 16 ? kQDScreen555PixelFormat : kQDDisplayPixelFormat;
		pm->pmTable = &d->tableMaster;
	}
	describeScreen(d);
	pushScreenPalette(d);
}

// What a port of the display depth has for pixels, when the main screen is not at its 32 bits (see NewGWorld).
Boolean QDDisplayPixelFormat(PixMap *pm)
{
	Boolean other = false;
	pthread_mutex_lock(&gLock);
	if (gScreens && gScreens->pixMap.pixelSize != 32) {
		const PixMap *d = &gScreens->pixMap;
		pm->pixelType = d->pixelType;
		pm->pixelSize = d->pixelSize;
		pm->cmpCount = d->cmpCount;
		pm->cmpSize = d->cmpSize;
		pm->pixelFormat = d->pixelFormat;
		pm->pmTable = d->pmTable;
		other = true;
	}
	pthread_mutex_unlock(&gLock);
	return other;
}

// Shows the colors of the hardware palette of the screen, through the gamma ramp of the video driver when one is set.
static void showHardwarePalette(struct QDDevice *d)
{
	if (!screensTakeOtherDepths() || !paletteDepth(d->pixMap.pixelSize) || !d->hwPaletteSet)
		return;
	uint32_t rgb[256];
	unsigned entries = 1u << d->pixMap.pixelSize;
	for (unsigned i = 0; i < entries; i++) {
		uint32_t c = d->hwPalette[i];
		if (d->gammaSet)
			c = ((uint32_t) d->gamma[0][(c >> 16) & 0xFF] << 16) | ((uint32_t) d->gamma[1][(c >> 8) & 0xFF] << 8) |
				(uint32_t) d->gamma[2][c & 0xFF];
		rgb[i] = c;
	}
	_CGSDisplaySetFramebufferPalette(d->display, rgb, entries);
}

// The colors of the table of an 8-bit screen, for the framebuffer of the display (see _CGSDisplaySetFramebufferPalette): the
// entry of a table indexed by position is at its index, the others at the value they hold. They replace the colors that a
// video driver call set (the table is what QuickDraw sets on the hardware).
static void pushScreenPalette(struct QDDevice *d)
{
	if (!screensTakeOtherDepths() || !paletteDepth(d->pixMap.pixelSize) || !d->clut || !*d->clut)
		return;
	memset(d->hwPalette, 0, sizeof(d->hwPalette));
	const ColorTable *ct = *d->clut;
	unsigned n = (unsigned) ct->ctSize + 1, entries = 1u << d->pixMap.pixelSize;
	if (n > entries)
		n = entries;
	for (unsigned i = 0; i < n; i++) {
		unsigned index = (ct->ctFlags & 0x8000) ? i : (unsigned) (uint8_t) ct->ctTable[i].value;
		if (index >= entries)
			continue;
		d->hwPalette[index] = ((uint32_t) (ct->ctTable[i].rgb.red >> 8) << 16) | ((uint32_t) (ct->ctTable[i].rgb.green >> 8) << 8)
			| (uint32_t) (ct->ctTable[i].rgb.blue >> 8);
	}
	d->hwPaletteSet = true;
	showHardwarePalette(d);
}

// The palette of a screen changed: the windows show it again with the new colors, and so does the framebuffer.
void QDDeviceTableChanged(GDHandle gd)
{
	QDColorTablesChanged();
	pthread_mutex_lock(&gLock);
	Boolean shown = gScreens && gd == handleOf(gScreens) && paletteDepth(gScreens->pixMap.pixelSize);
	for (struct QDDevice *s = gScreens; s; s = s->next)
		if (handleOf(s) == gd)
			pushScreenPalette(s);
	pthread_mutex_unlock(&gLock);
	if (shown)
		QDWindowPortsFlush();
}

// The routine that is told when the depth of the main screen changed (not an Apple API, exported on purpose like _QDVideoSetMode), or NULL.
// Every way to change it goes through switchScreenDepth: SetDepth, which the Palette Manager's dispatcher, the Display Manager
// (DMSetDisplayMode) and the video driver's call (_QDVideoSetMode) use too. The classic launcher keeps the depth a program asked for with it.
static void (*gScreenDepthNotify)(short depth);

void _QDSetScreenDepthNotify(void (*notify)(short depth))
{
	gScreenDepthNotify = notify;
}

// Switches the screen to the depth: the device describes the new depth (and, at 8 bits, has the standard table again),
// and the windows of the main screen, which are its ports, take the new format with their pixels kept as well as it
// allows, and are shown again. The screen of this process only: nothing of the host display changes.
static void switchScreenDepth(struct QDDevice *d, short depth)
{
	pthread_mutex_lock(&gLock);
	Boolean changed = d->pixMap.pixelSize != depth;
	Boolean main = d == gScreens;
	if (changed)
		describeDepth(d, depth);
	PixMap format = d->pixMap;
	pthread_mutex_unlock(&gLock);
	if (changed && main) {
		void (*notify)(short) = gScreenDepthNotify;

		QDWindowPortsConvert(&format);
		QDWindowPortsFlush();
		if (notify)
			notify(depth);
	}
}

// Sets the screen to the depth, as the documentation of SetDepth has it, when the program sees the depths of the screens
// of the older releases (1, 2, 4, 8, 16 and 32, see screensTakeOtherDepths).
// QUIRK: otherwise, and for a depth that is none of those (1, 2, 4, 8, 16, 32), SetDepth gives noErr on a screen whatever depth is asked for,
// also one that HasDepth says the screen cannot take, and leaves the screen as it was. A device that is not a screen gives
// kDMNotFoundErr. Not documented. Observed black-box on Mac OS X 10.14.4 (i386, tier 2) for the main screen with depths 7
// and 32, and for the devices of offscreen worlds.
// Test: tests/src/qd_device_depth.c (quirk_set_depth_on_a_screen_succeeds_and_changes_nothing)
OSErr SetDepth(GDHandle aDevice, short depth, short whichFlags, short flags)
{
	if (!aDevice || !*aDevice || !TestDeviceAttribute(aDevice, 13))
		return kDMNotFoundErr;
	if (!screensTakeOtherDepths() || !otherDepth(depth))
		return noErr;
	struct QDDevice *d = NULL;
	pthread_mutex_lock(&gLock);
	for (struct QDDevice *s = gScreens; s && !d; s = s->next)
		if (handleOf(s) == aDevice)
			d = s;
	pthread_mutex_unlock(&gLock);
	if (d)
		switchScreenDepth(d, depth);
	return noErr;
}

// Whether the pixels need 32-bit addressing. The version field of a pixel map is 4 for those that do. Pixel maps of
// graphics worlds (version 2) and of the offscreen kind in general are not.
// QUIRK: a pixel map of version 0 whose base address is NULL (that of a screen device, which has no pixels in memory)
// is reported as needing 32-bit addressing. Observed black-box on Mac OS X 10.14.4 (i386, tier 2): the main device's
// pixel map gives true, the pixel maps of graphics worlds false, and a pixel map made by hand answers true for version 4,
// and for version 0 with a NULL base address only. Test: tests/src/qd_device_depth.c (quirk_screen_pixel_map_is_32_bit)
Boolean PixMap32Bit(PixMapHandle pmHandle)
{
	if (!pmHandle || !*pmHandle)
		return false;
	PixMapPtr pm = *pmHandle;
	if (pm->pmVersion == 4)
		return true;
	return pm->pmVersion == 0 && pm->baseAddr == NULL;
}

// ---------------------------------------------------------------- the current device

GDHandle GetGDevice(void)
{
	pthread_mutex_lock(&gLock);
	GDHandle h = gCurrent;
	pthread_mutex_unlock(&gLock);
	return h ? h : GetMainDevice();
}

// The TheGDevice low-memory global (Carbon's LowMem.h spelling): the current device, which GetGDevice() answers
GDHandle LMGetTheGDevice(void)
{
	return GetGDevice();
}

void SetGDevice(GDHandle gd)
{
	pthread_mutex_lock(&gLock);
	gCurrent = gd;
	pthread_mutex_unlock(&gLock);
}

// ---------------------------------------------------------------- the device of an offscreen world

// The device that NewGWorld makes for a world that has none of its own (the noNewDevice flag): it describes the
// world's pixels and has no driver.
static GDHandle makeWorldDevice(struct QDPort *port)
{
	struct QDDevice *d = _RecordNewPtr(sizeof(*d));
	if (!d)
		return NULL;
	d->master = &d->device;
	d->pixMapMaster = &d->pixMap;
	d->tableMaster = &d->table;
	d->device.gdType = port->pixMap.pixelType == 0 ? kQDClutType : kQDDirectType;
	d->device.gdFlags = (short) (kQDDeviceNoDriver | kQDDeviceIsColor);
	d->device.gdRect = port->portRect;
	d->device.gdMode = -1;
	d->device.gdPMap = &d->pixMapMaster;
	giveInverseTable(d);
	d->pixMap = port->pixMap;
	d->pixMap.pmVersion = 2;
	d->pixMap.pmTable = &d->tableMaster;
	d->table.ctFlags = 0;
	// The color table of an indexed world is the one of the device (SetEntries, Index2Color and Color2Index on the device
	// work on the colors that the world's pixels have): the device describes the pixels of the world.
	if (port->pixMap.pixelType == 0 && port->pixMap.pmTable)
		d->pixMap.pmTable = port->pixMap.pmTable;
	pthread_mutex_lock(&gLock);
	d->nextWorld = gWorldDevices;
	gWorldDevices = d;
	pthread_mutex_unlock(&gLock);
	return handleOf(d);
}

GDHandle GetGWorldDevice(GWorldPtr offscreenGWorld)
{
	struct QDPort *p = PORT_FROM(offscreenGWorld);
	if (p == NULL || !QDPortIsLive(p))
		return GetGDevice();
	if (p->isWindowPort)
		return GetMainDevice();
	if (!p->device)
		p->device = makeWorldDevice(p);
	return p->device;
}

// The world's own device is freed with it.
void QDDeviceDispose(struct QDPort *port)
{
	if (port->device && !port->deviceBorrowed) {
		struct QDDevice *d = recordOf(port->device);

		pthread_mutex_lock(&gLock);
		for (struct QDDevice **link = &gWorldDevices; *link; link = &(*link)->nextWorld)
			if (*link == d) {
				*link = d->nextWorld;
				break;
			}
		pthread_mutex_unlock(&gLock);
		if (d->inverseTable)
			_RecordDisposeMMHandle(d->inverseTable);
		_RecordDisposePtr(d);
	}
	port->device = NULL;
}

// Makes the device of the world the current one when it is current (and the device of a window's port otherwise given).
void SetGWorld(CGrafPtr port, GDHandle gdh)
{
	SetPort(port);
	struct QDPort *p = PORT_FROM(port);
	// only an offscreen graphics world has a device of its own that SetGWorld takes over the one given (Imaging With QuickDraw,
	// "Offscreen Graphics Worlds", SetGWorld); a port of OpenPort or OpenCPort draws into the screen and takes gdh, as a window does
	if (p && QDPortIsLive(p) && !p->isWindowPort && !p->openedPort)
		SetGDevice(GetGWorldDevice(port));
	else if (gdh)
		SetGDevice(gdh);
	else
		SetGDevice(GetMainDevice());
}

void GetGWorld(CGrafPtr *port, GDHandle *gdh)
{
	if (port)
		*port = QDPortAddress((struct QDPort *) gCurrentPort);
	if (gdh)
		*gdh = GetGDevice();
}

// The Color Manager's marks on the entries of the color table of the current device (Inside Macintosh: Advanced Color Imaging, "Color
// Manager"): a protected entry is not changed by SetEntries or by a palette, and a reserved one is never given by Color2Index, so that
// the colors of a program that has claimed them stay as they are.
// GUESS: the book's text for these two calls was read as these two effects and no more; Mac OS X 10.14.4 could not be asked (no 32-bit
// compiler is at hand). Test: tests/m68k-classic/centry1.
static void markEntry(short index, Boolean on, unsigned char mark)
{
	struct QDDevice *d = ownRecordOf(GetGDevice());
	if (!d || index < 0 || index > 255)
		return;
	if (on)
		d->entryFlags[index] |= mark;
	else
		d->entryFlags[index] &= (unsigned char) ~mark;
	QDColorTablesChanged();
}

Boolean _QDDeviceHoldAnimatedEntry(GDHandle gd, long index, Boolean hold)
{
	struct QDDevice *d = ownRecordOf(gd);
	if (!d || index < 0 || index > 255 || ((d->entryFlags[index] & kQDEntryAnimated) != 0) == (hold != false))
		return false;
	d->entryFlags[index] ^= kQDEntryAnimated;
	QDColorTablesChanged();
	return true;
}

const unsigned char *_QDMainTableMarks(CTabHandle table)
{
	// The color searches ask this for every color they have not met. It must not go through GetMainDevice, which also asks
	// Quartz for the geometry of every display, and the marks do not depend on that.
	pthread_mutex_lock(&gLock);
	if (!gScreens)
		buildScreens();
	GDHandle main = gMainDeviceSet ? gMainDeviceOverride : (gScreens ? handleOf(gScreens) : NULL);
	pthread_mutex_unlock(&gLock);
	if (!main || !*main || !(*main)->gdPMap || !*(*main)->gdPMap || (*(*main)->gdPMap)->pmTable != table)
		return NULL;
	struct QDDevice *d = ownRecordOf(main);
	return d ? d->entryFlags : NULL;
}

void ProtectEntry(short index, Boolean protect)
{
	markEntry(index, protect, kQDEntryProtected);
}

void ReserveEntry(short index, Boolean reserve)
{
	markEntry(index, reserve, kQDEntryReserved);
}

Boolean _QDScreenPixMapOfBitMap(const BitMap *bits, PixMap *screen)
{
	GDHandle main = GetMainDevice();

	if (!bits || !main || !*main || !(*main)->gdPMap || !*(*main)->gdPMap)
		return false;
	const PixMap *pm = *(*main)->gdPMap;
	if (pm->pixelSize <= 1 || pm->baseAddr == NULL || bits->baseAddr != pm->baseAddr || (bits->rowBytes & 0x3FFF) != (pm->rowBytes & 0x3FFF))
		return false;
	*screen = *pm;
	// The coordinates are the BitMap's: its bounds give the local coordinates of the first pixel at baseAddr (Imaging With QuickDraw,
	// "The BitMap Record"). The portBits of a window's GrafPort is such a BitMap, with the screen's memory and bounds that put the
	// local origin at the window's place. The size stays the screen's, so nothing is read or written past its memory.
	short width = pm->bounds.right - pm->bounds.left, height = pm->bounds.bottom - pm->bounds.top;
	screen->bounds.left = bits->bounds.left;
	screen->bounds.top = bits->bounds.top;
	screen->bounds.right = (short) (bits->bounds.left + (bits->bounds.right - bits->bounds.left < width ? bits->bounds.right - bits->bounds.left : width));
	screen->bounds.bottom = (short) (bits->bounds.top + (bits->bounds.bottom - bits->bounds.top < height ? bits->bounds.bottom - bits->bounds.top : height));
	return true;
}

Boolean _QDDeviceEntryMarked(GDHandle gd, long index, unsigned char mark)
{
	struct QDDevice *d = ownRecordOf(gd);
	return d && index >= 0 && index <= 255 && (d->entryFlags[index] & mark) != 0;
}

// ---------------------------------------------------------------- the video driver of a screen

// The Device Manager's view of a screen: the driver that the device's gdRefNum names answers the control and status calls of
// the video drivers (Designing Cards and Drivers for the Macintosh Family, "Video Drivers"). The classic layer's PBControl and
// PBStatus call these; the colors go to the hardware palette of the screen, which is not the color table of the device (a
// program that sets the hardware leaves the table of QuickDraw as it was, as on the Macs of that time).
enum { kQDControlErr = -17, kQDStatusErr = -18 };

static struct QDDevice *screenOfDriver(short refNum)
{
	pthread_mutex_lock(&gLock);
	if (!gScreens)
		buildScreens();
	struct QDDevice *found = NULL;
	for (struct QDDevice *d = gScreens; d && !found; d = d->next)
		if (d->device.gdRefNum == refNum)
			found = d;
	pthread_mutex_unlock(&gLock);
	return found;
}

// Whether refNum is the driver of a screen.
Boolean _QDVideoDriverExists(short refNum)
{
	return screenOfDriver(refNum) != NULL;
}

// The colors that a video driver call sets: count + 1 entries of aTable, from entry start of the hardware palette, or, with a
// start of -1, each at the index in its value field.
OSErr _QDVideoSetEntries(short refNum, short start, short count, const ColorSpec *table)
{
	struct QDDevice *d = screenOfDriver(refNum);
	if (!d || !table)
		return kQDControlErr;
	pthread_mutex_lock(&gLock);
	OSErr err = kQDControlErr;
	int last = paletteDepth(d->pixMap.pixelSize) ? (1 << d->pixMap.pixelSize) - 1 : -1;
	if (last >= 0 && count >= 0 && (start == -1 || (start >= 0 && start + count <= last))) {
		if (!d->hwPaletteSet) {
			pthread_mutex_unlock(&gLock);
			pushScreenPalette(d);
			pthread_mutex_lock(&gLock);
		}
		for (int i = 0; i <= count; i++) {
			int index = start == -1 ? table[i].value : start + i;
			if (index < 0 || index > last)
				continue;
			d->hwPalette[index] = ((uint32_t) (table[i].rgb.red >> 8) << 16) | ((uint32_t) (table[i].rgb.green >> 8) << 8) |
				(uint32_t) (table[i].rgb.blue >> 8);
		}
		d->hwPaletteSet = true;
		showHardwarePalette(d);
		err = noErr;
	}
	Boolean isMain = d == gScreens;
	pthread_mutex_unlock(&gLock);
	// the windows show the pixels of their ports through the hardware palette too (_QDScreenShownColors)
	if (err == noErr && isMain)
		QDWindowPortsFlush();
	return err;
}

// Gives count + 1 entries of the hardware palette: from start, or with a start of -1 those whose indexes the value fields name.
OSErr _QDVideoGetEntries(short refNum, short start, short count, ColorSpec *table)
{
	struct QDDevice *d = screenOfDriver(refNum);
	if (!d || !table)
		return kQDStatusErr;
	int last = paletteDepth(d->pixMap.pixelSize) ? (1 << d->pixMap.pixelSize) - 1 : -1;
	if (last < 0 || count < 0 || !(start == -1 || (start >= 0 && start + count <= last)))
		return kQDStatusErr;
	if (!d->hwPaletteSet)
		pushScreenPalette(d);
	pthread_mutex_lock(&gLock);
	for (int i = 0; i <= count; i++) {
		int index = start == -1 ? table[i].value : start + i;
		if (index < 0 || index > last)
			continue;
		uint32_t c = d->hwPalette[index];
		table[i].value = (short) index;
		table[i].rgb.red = (unsigned short) (((c >> 16) & 0xFF) * 0x0101);
		table[i].rgb.green = (unsigned short) (((c >> 8) & 0xFF) * 0x0101);
		table[i].rgb.blue = (unsigned short) ((c & 0xFF) * 0x0101);
	}
	pthread_mutex_unlock(&gLock);
	return noErr;
}

// The colors that the main screen shows for the pixel values of its depth, for the Window Manager to show the pixels of a window port
// that is on the screen: the hardware palette through the gamma ramp, which is what the CLUT of a Mac shows for every pixel in the
// screen's memory, windows included, and which differs from the device's table once a program set it through the video driver.
// False when the screen is not at that depth or has no hardware palette (a program of the SDKs that get a screen of the display's
// depth only); the caller then uses the table of the pixel map. rgb has room for 256 entries, 0x00RRGGBB.
Boolean _QDScreenShownColors(short pixelSize, uint32_t *rgb)
{
	Boolean shown = false;
	pthread_mutex_lock(&gLock);
	struct QDDevice *d = gScreens;
	if (d && d->pixMap.pixelSize == pixelSize && paletteDepth(pixelSize) && d->hwPaletteSet) {
		for (unsigned i = 0; i < (1u << pixelSize); i++) {
			uint32_t c = d->hwPalette[i];
			if (d->gammaSet)
				c = ((uint32_t) d->gamma[0][(c >> 16) & 0xFF] << 16) | ((uint32_t) d->gamma[1][(c >> 8) & 0xFF] << 8) |
					(uint32_t) d->gamma[2][c & 0xFF];
			rgb[i] = c;
		}
		shown = true;
	}
	pthread_mutex_unlock(&gLock);
	return shown;
}

// The depth (bits per pixel) and base address of the screen.
OSErr _QDVideoGetMode(short refNum, short *depth, void **baseAddr)
{
	struct QDDevice *d = screenOfDriver(refNum);
	if (!d)
		return kQDStatusErr;
	pthread_mutex_lock(&gLock);
	*depth = d->pixMap.pixelSize;
	*baseAddr = d->pixMap.baseAddr;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

// Sets the depth of the screen (the depths that HasDepth gives).
OSErr _QDVideoSetMode(short refNum, short depth)
{
	struct QDDevice *d = screenOfDriver(refNum);
	if (!d || HasDepth(handleOf(d), depth, 0, 0) != depth)
		return kQDControlErr;
	return SetDepth(handleOf(d), depth, 0, 0) == noErr ? noErr : kQDControlErr;
}

// Sets the gamma ramp of the screen (a table of three channels of 256 bytes, in the order red, green, blue), or takes it away
// with NULL: the colors of the 8-bit screen are shown through it.
OSErr _QDVideoSetGamma(short refNum, const unsigned char *ramp)
{
	struct QDDevice *d = screenOfDriver(refNum);
	if (!d)
		return kQDControlErr;
	pthread_mutex_lock(&gLock);
	if (ramp) {
		memcpy(d->gamma, ramp, sizeof(d->gamma));
		d->gammaSet = true;
	} else {
		d->gammaSet = false;
	}
	showHardwarePalette(d);
	Boolean isMain = d == gScreens;
	pthread_mutex_unlock(&gLock);
	if (isMain)
		QDWindowPortsFlush();
	return noErr;
}

// ---------------------------------------------------------------- the devices that a program makes

// What NewGDevice made for a device, for DisposeGDevice to free. A program may put other things into the record (the pixel map
// of one of its ports, its own color table), which stay its own.
struct QDMadeDevice {
	GDHandle device;
	PixMapHandle pixMap;
	CTabHandle table;
	Handle inverseTable;
	struct QDMadeDevice *next;
};
static struct QDMadeDevice *gMadeDevices;

// NewGDevice (Inside Macintosh: Imaging With QuickDraw, "Graphics Devices"): a GDevice record with a pixel map of 1 bit, not in
// the device list and with no attribute set; with a mode other than -1 it is initialized from the driver (InitGDevice). The
// record, its pixel map and its tables are handles of the Memory Manager, so that a program can set them up, replace them and
// dispose of them itself.
// GUESS: the pixel map is that of NewPixMap (white and black, no pixels) and gdITable is an empty handle.
GDHandle NewGDevice(short refNum, long mode)
{
	GDHandle gd = (GDHandle) _RecordNewMMHandle(sizeof(GDevice));
	PixMapHandle pm = (PixMapHandle) _RecordNewMMHandle(sizeof(PixMap) + 1);   // one byte for GetPixelsState
	CTabHandle table = (CTabHandle) _RecordNewMMHandle(offsetof(ColorTable, ctTable) + 2 * sizeof(ColorSpec));
	Handle inverse = _RecordNewMMHandle(0);
	struct QDMadeDevice *made = malloc(sizeof(*made));
	if (!gd || !pm || !table || !inverse || !made) {
		if (gd) _RecordDisposeMMHandle((Handle) gd);
		if (pm) _RecordDisposeMMHandle((Handle) pm);
		if (table) _RecordDisposeMMHandle((Handle) table);
		if (inverse) _RecordDisposeMMHandle(inverse);
		free(made);
		gQDError = cNoMemErr;
		return NULL;
	}
	(*table)->ctSeed = GetCTSeed();
	(*table)->ctSize = 1;
	(*table)->ctTable[0].rgb = (RGBColor) {0xFFFF, 0xFFFF, 0xFFFF};
	(*table)->ctTable[1].value = 1;
	(*pm)->rowBytes = (short) kQDRowBytesFlag;
	(*pm)->hRes = (*pm)->vRes = 72 << 16;
	(*pm)->pixelSize = 1;
	(*pm)->cmpCount = 1;
	(*pm)->cmpSize = 1;
	(*pm)->pmTable = table;
	(*gd)->gdRefNum = refNum;
	(*gd)->gdType = kQDClutType;
	(*gd)->gdITable = inverse;
	(*gd)->gdResPref = 4;
	(*gd)->gdPMap = pm;
	(*gd)->gdMode = -1;
	*made = (struct QDMadeDevice) {gd, pm, table, inverse, NULL};
	pthread_mutex_lock(&gLock);
	// a program that disposed of a device's handle itself leaves its record here; the address may be in use again
	for (struct QDMadeDevice **link = &gMadeDevices; *link; link = &(*link)->next)
		if ((*link)->device == gd) {
			struct QDMadeDevice *stale = *link;
			*link = stale->next;
			free(stale);
			break;
		}
	made->next = gMadeDevices;
	gMadeDevices = made;
	pthread_mutex_unlock(&gLock);
	if (mode != -1)
		InitGDevice(refNum, mode, gd);
	return gd;
}

// Describes in the device what the video driver of a screen shows: its type, rectangle and pixels, and the colors of its table.
// Only the screens have a driver here; for another refNum the device is left as it was and QDError says paramErr. The devices
// that QuickDraw made itself are set up already.
// GUESS: the mode is kept in gdMode and does not choose the depth.
void InitGDevice(short gdRefNum, long mode, GDHandle gdh)
{
	if (!gdh || !*gdh || ownRecordOf(gdh))
		return;
	struct QDDevice *screen = screenOfDriver(gdRefNum);
	PixMapHandle pm = (*gdh)->gdPMap;
	if (!screen || !pm || !*pm) {
		gQDError = paramErr;
		return;
	}
	CTabHandle table = (*pm)->pmTable;
	PixMap source = screen->pixMap;
	**pm = source;
	(*pm)->pmTable = table;
	if (table && source.pmTable && *source.pmTable && source.pixelType == 0) {
		long size = (long) (offsetof(ColorTable, ctTable) + (size_t) ((*source.pmTable)->ctSize + 1) * sizeof(ColorSpec));
		if (_RecordSetMMHandleSize((Handle) table, (size_t) size) == 0)
			memcpy(*table, *source.pmTable, (size_t) size);
	}
	(*gdh)->gdRefNum = gdRefNum;
	(*gdh)->gdType = screen->device.gdType;
	(*gdh)->gdRect = screen->device.gdRect;
	(*gdh)->gdMode = (SInt32) mode;
	gQDError = noErr;
	QDColorTablesChanged();
}

// Disposes of a device that the program made. Those of the screens and of graphics worlds are QuickDraw's.
void DisposeGDevice(GDHandle gdh)
{
	if (!gdh || !*gdh || ownRecordOf(gdh))
		return;
	struct QDMadeDevice *made = NULL;
	pthread_mutex_lock(&gLock);
	for (struct QDMadeDevice **link = &gMadeDevices; *link; link = &(*link)->next)
		if ((*link)->device == gdh) {
			made = *link;
			*link = made->next;
			break;
		}
	if (gCurrent == gdh)
		gCurrent = NULL;
	pthread_mutex_unlock(&gLock);
	for (Handle h = (*gdh)->gdSearchProc, next; h && *h; h = next) {
		next = ((SProcPtr) *h)->nxtSrch;
		_RecordDisposeMMHandle(h);
	}
	for (Handle h = (*gdh)->gdCompProc, next; h && *h; h = next) {
		next = ((CProcPtr) *h)->nxtComp;
		_RecordDisposeMMHandle(h);
	}
	if (made) {
		if ((*gdh)->gdPMap == made->pixMap) {
			if (*made->pixMap && (*made->pixMap)->pmTable == made->table)
				_RecordDisposeMMHandle((Handle) made->table);
			_RecordDisposeMMHandle((Handle) made->pixMap);
		}
		if ((*gdh)->gdITable == made->inverseTable)
			_RecordDisposeMMHandle(made->inverseTable);
		free(made);
	}
	_RecordDisposeMMHandle((Handle) gdh);
	QDColorTablesChanged();
}

// The program changed a device's record: what was matched against its colors is matched again, and a screen shows its table.
void GDeviceChanged(GDHandle gdh)
{
	if (gdh && *gdh)
		QDDeviceTableChanged(gdh);
}

// Drawing is done when a drawing call returns, so none is ever pending, for one port or (NULL) for all of them.
Boolean QDDone(GrafPtr port)
{
	(void) port;
	return true;
}

// GUESS: the version of the offscreen graphics worlds is the QuickDraw version that Gestalt reports.
long OffscreenVersion(void)
{
	SInt32 version = 0;
	Gestalt(gestaltQuickdrawVersion, &version);
	return version;
}

#endif /* !__LP64__ */
