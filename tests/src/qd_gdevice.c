/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Graphics devices: the main device and the device list, the attributes, the device of an offscreen graphics world and
// the current device. i386 only. The values were observed black-box on Mac OS X 10.14.4 (i386); sizes and positions of
// screens are those of the display that the test runs on.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures = 0;

struct loop_seen {
	int calls;
	short depth;
	GDHandle device, current;
	Rect clip;
};

static void loop_proc(short depth, short deviceFlags, GDHandle targetDevice, long userData)
{
	struct loop_seen *seen = (struct loop_seen *) userData;
	RgnHandle clip = NewRgn();

	(void) deviceFlags;
	seen->calls++;
	seen->depth = depth;
	seen->device = targetDevice;
	seen->current = GetGDevice();
	GetClip(clip);
	seen->clip = (*clip)->rgnBBox;
	DisposeRgn(clip);
}

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw devices are 32-bit only)\n");
	return 0;
#else
	GDHandle main = GetMainDevice();
	expect("GetMainDevice", main != NULL && *main != NULL);
	if (!main)
		return 1;
	GDPtr g = *main;
	PixMapPtr pm = *g->gdPMap;
	expect("the device list starts with the main device", GetDeviceList() == main);
	int count = 0;
	for (GDHandle d = GetDeviceList(); d && count < 100; d = GetNextDevice(d))
		count++;
	expect("there is at least one device in the list", count >= 1);
	expect("the main device's pixels are the screen's", pm->bounds.top == g->gdRect.top && pm->bounds.right == g->gdRect.right
			&& pm->pixelSize == 32 && pm->pixelType == 16 && pm->pixelFormat == 0x42475241);
	expect("rowBytes is the width of the screen in bytes, with the pixel map flag",
			(unsigned short) pm->rowBytes == (0x8000 | ((g->gdRect.right - g->gdRect.left) * 4 & 0x3FFF)));
	expect("a screen has a resolution of 72 dpi", pm->hRes == 72 << 16 && pm->vRes == 72 << 16);

	// The attributes are the bits of the flags: color, main screen, screen device, active
	for (short a = 0; a < 16; a++) {
		int want = a == 0 || a == 11 || a == 13 || a == 15;
		if (TestDeviceAttribute(main, a) != want) {
			printf("FAIL: attribute %d of the main device\n", a);
			failures++;
		}
	}
	expect("no device has no attributes", !TestDeviceAttribute(NULL, 0));

	// Which device a rectangle is on
	Rect inside = {g->gdRect.top, g->gdRect.left, (short) (g->gdRect.top + 10), (short) (g->gdRect.left + 10)};
	expect("GetMaxDevice of a rectangle on the main screen", GetMaxDevice(&inside) == main);
	Rect far = {20000, 20000, 20100, 20100};
	expect("quirk_max_device_of_a_far_rectangle", GetMaxDevice(&far) != NULL);

	// The current device
	expect("the current device starts as the main one", GetGDevice() == main);

	// The device of a graphics world
	GWorldPtr gw = NULL, gw16 = NULL;
	Rect b = {0, 0, 50, 50};
	NewGWorld(&gw, 32, &b, NULL, NULL, 0);
	NewGWorld(&gw16, 16, &b, NULL, NULL, 0);
	GDHandle wd = GetGWorldDevice(gw);
	expect("a graphics world has a device of its own", wd != NULL && wd != main && GetGWorldDevice(gw) == wd);
	if (wd) {
		GDPtr w = *wd;
		PixMapPtr wp = *w->gdPMap;
		expect("a world's device has no driver, is color and direct", (unsigned short) w->gdFlags == 0x4001 && w->gdType == 2 && w->gdMode == -1);
		expect("a world's device covers the world", w->gdRect.top == 0 && w->gdRect.left == 0 && w->gdRect.bottom == 50 && w->gdRect.right == 50);
		expect("a world's device describes its pixels", wp->pixelSize == 32 && wp->pixelFormat == 0x20 && wp->bounds.bottom == 50 && wp->pmVersion == 2);
		expect("a 16-bit world's device", (*(*GetGWorldDevice(gw16))->gdPMap)->pixelSize == 16 && (*(*GetGWorldDevice(gw16))->gdPMap)->pixelFormat == 0x10);
	}
	GDHandle cur;
	CGrafPtr port;
	GetGWorld(&port, &cur);
	expect("GetGWorld gives the current device", cur == main);
	SetGWorld(gw, NULL);
	GetGWorld(&port, &cur);
	expect("SetGWorld makes the world's device current", port == gw && cur == wd && GetGDevice() == wd);
	SetGWorld(gw, main);
	GetGWorld(&port, &cur);
	expect("SetGWorld ignores the device for a world", cur == wd);
	SetGDevice(main);
	expect("SetGDevice", GetGDevice() == main);

	{
		// a port of OpenCPort is no offscreen world: SetGWorld takes the device it is given, as for a window's port
		static long storage[64];
		CGrafPtr opened = (CGrafPtr) storage;

		OpenCPort(opened);
		SetGWorld(gw, NULL);
		SetGWorld(opened, main);
		GetGWorld(&port, &cur);
		expect("SetGWorld of an opened port takes the device given", port == opened && cur == main);
		SetGWorld(opened, wd);
		expect("SetGWorld of an opened port takes another device too", GetGDevice() == wd);
		SetGWorld(gw, NULL);
		SetGWorld(opened, NULL);
		expect("SetGWorld of an opened port without a device takes the main one", GetGDevice() == main);
		CloseCPort(opened);
	}

	{
		// DeviceLoop: one call for the screen that the region lies on, with that screen current and the clip cut to the region
		struct loop_seen seen = { 0 };
		Rect part = { 10, 20, 30, 50 }, outside = { -400, -400, -300, -300 };
		RgnHandle rgn = NewRgn(), saved = NewRgn(), after = NewRgn();

		SetGWorld(gw, main);
		RectRgn(rgn, &part);
		GetClip(saved);
		DeviceLoop(rgn, loop_proc, (long) &seen, 0);
		GetClip(after);
		expect("DeviceLoop calls the procedure once for the screen", seen.calls == 1 && seen.device == main && seen.current == main);
		expect("DeviceLoop passes the depth of the screen", seen.depth == (*(*main)->gdPMap)->pixelSize);
		expect("DeviceLoop cuts the clip to the region", seen.clip.top == 10 && seen.clip.left == 20 && seen.clip.bottom == 30 && seen.clip.right == 50);
		expect("DeviceLoop restores the clip and the device", EqualRgn(saved, after) && GetGDevice() == wd);
		seen.calls = 0;
		RectRgn(rgn, &outside);
		DeviceLoop(rgn, loop_proc, (long) &seen, 0);
		expect("DeviceLoop does not call for a region off every screen", seen.calls == 0);
		DeviceLoop(rgn, loop_proc, (long) &seen, allDevices);
		expect("DeviceLoop with allDevices calls for a screen the region misses", seen.calls == 1 && seen.device == main);
		DeviceLoop(NULL, loop_proc, (long) &seen, 0);
		DeviceLoop(rgn, NULL, (long) &seen, 0);
		DisposeRgn(rgn);
		DisposeRgn(saved);
		DisposeRgn(after);
	}

	DisposeGWorld(gw16);
	DisposeGWorld(gw);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
