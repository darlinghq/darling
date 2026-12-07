/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Graphics devices (32-bit only, as on macOS): the screens, as they are in the device list, and the device of an
// offscreen graphics world. A device is a GDevice record behind a handle with a PixMap that describes it. The
// device list has one entry for every active display, the main one first; GetGDevice and SetGDevice keep the current
// device. Reference: Inside Macintosh: Imaging With QuickDraw, "Graphics Devices", and the QuickDraw Reference (Carbon).
// What a device of this system holds was observed black-box on Mac OS X 10.14.4 (i386, tier 2); see
// tests/src/qd_gdevice.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CoreGraphics/CGDirectDisplay.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum {
	kQDDisplayPixelFormat = 0x42475241,   // 'BGRA': the pixels of a display, 32 bits, blue first in memory
	// The attribute bits of gdFlags (Imaging With QuickDraw, "GDevice Attributes")
	kQDDeviceIsColor = 1 << 0,
	kQDDeviceNoDriver = 1 << 14,
	kQDDeviceIsMainScreen = 1 << 11,
	kQDDeviceIsScreen = 1 << 13,
	kQDDeviceScreenActive = 1 << 15,
	kQDClutType = 0,        // gdType values (Imaging With QuickDraw, "GDevice"): indexed, fixed colors, direct
	kQDDirectType = 2,
	kQDRowBytesFlag = 0x8000
};

// A device with what its handles point at: GDHandle -> master -> GDevice, gdPMap -> pixMapMaster -> pixMap.
struct QDDevice {
	GDevice *master;
	GDevice device;
	PixMapPtr pixMapMaster;
	PixMap pixMap;
	CTabPtr tableMaster;
	ColorTable table;
	CGDirectDisplayID display;   // the display of a screen device, 0 for a device of an offscreen world
	struct QDDevice *next;
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct QDDevice *gScreens;   // the device list, the main display first
static GDHandle gCurrent;

static GDHandle handleOf(struct QDDevice *d)
{
	return &d->master;
}

static struct QDDevice *recordOf(GDHandle h)
{
	return h ? (struct QDDevice *) ((char *) h - offsetof(struct QDDevice, master)) : NULL;
}

static void describeScreen(struct QDDevice *d)
{
	CGRect r = CGDisplayBounds(d->display);
	Rect rect = {(short) r.origin.y, (short) r.origin.x, (short) (r.origin.y + r.size.height), (short) (r.origin.x + r.size.width)};
	d->device.gdRect = rect;
	d->pixMap.bounds = rect;
	size_t rowBytes = (size_t) (rect.right - rect.left) * 4;
	d->pixMap.rowBytes = (short) (kQDRowBytesFlag | (rowBytes & 0x3FFF));
}

static struct QDDevice *newScreen(CGDirectDisplayID display, Boolean main)
{
	struct QDDevice *d = calloc(1, sizeof(*d));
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
	return d ? handleOf(d) : NULL;
}

GDHandle GetDeviceList(void)
{
	return GetMainDevice();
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

CGDirectDisplayID QDGetCGDirectDisplayID(GDHandle gdh)
{
	struct QDDevice *d = recordOf(gdh);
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

// Whether the screen device can be set to the depth: the depth is the one it has, and a screen here has only that
// one. Returns the depth when it can and 0 when it cannot (that is the result of HasDepth); the flags that ask for color or
// grays are not looked at (observed black-box on Mac OS X 10.14.4 (i386, tier 2): a request for a gray device on the
// color screen is answered as the one for a color device is). A device that is not a screen cannot change depth. Test:
// tests/src/qd_device_depth.c
short HasDepth(GDHandle aDevice, short depth, short whichFlags, short flags)
{
	if (!aDevice || !*aDevice || !TestDeviceAttribute(aDevice, 13) || !(*aDevice)->gdPMap || !*(*aDevice)->gdPMap)
		return 0;
	return (*(*aDevice)->gdPMap)->pixelSize == depth ? depth : 0;
}

// Changes nothing, as a screen here has one depth, and reports no error for a screen.
// QUIRK: SetDepth gives noErr on a screen whatever depth is asked for, also one that HasDepth says the screen cannot
// take, and leaves the screen as it was. A device that is not a screen gives kDMNotFoundErr. Observed black-box on
// Mac OS X 10.14.4 (i386, tier 2) for the main screen with depths 7 and 32, and for the devices of offscreen worlds.
// Test: tests/src/qd_device_depth.c (quirk_set_depth_on_a_screen_succeeds_and_changes_nothing)
OSErr SetDepth(GDHandle aDevice, short depth, short whichFlags, short flags)
{
	if (!aDevice || !*aDevice || !TestDeviceAttribute(aDevice, 13))
		return kDMNotFoundErr;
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
	struct QDDevice *d = calloc(1, sizeof(*d));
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
	d->pixMap = port->pixMap;
	d->pixMap.pmVersion = 2;
	d->pixMap.pmTable = &d->tableMaster;
	d->table.ctFlags = 0;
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
	if (port->device && !port->deviceBorrowed)
		free(recordOf(port->device));
	port->device = NULL;
}

// Makes the device of the world the current one when it is current (and the device of a window's port otherwise given).
void SetGWorld(CGrafPtr port, GDHandle gdh)
{
	SetPort(port);
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p) && !p->isWindowPort)
		SetGDevice(GetGWorldDevice(port));
	else if (gdh)
		SetGDevice(gdh);
	else
		SetGDevice(GetMainDevice());
}

void GetGWorld(CGrafPtr *port, GDHandle *gdh)
{
	if (port)
		*port = gCurrentPort;
	if (gdh)
		*gdh = GetGDevice();
}

#endif /* !__LP64__ */
