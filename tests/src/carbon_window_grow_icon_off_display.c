// Copyright (C) 2026 Lubos Dolezel
//
// The grow icon of a window of a classic application is drawn only where the window has pixels. Such a window's port has the display's
// memory laid out for it (_QDSetWindowPortsOnScreen, which the classic launcher asks for), so it has pixels only for the part of its
// rectangle that is on the main display: its pixel map is the display's rectangle in the window's local coordinates (Inside Macintosh:
// Imaging With QuickDraw, "The PixMap Record"). DrawGrowIcon writes the icon straight into those pixels, so the part of the icon that
// is right of the display must not become the first pixels of the next row, and the part below the display must not go past the end of
// the display's memory (a heap overrun that shows up as crashes at random places later).
// Checks, for windows whose grow box is below, right of, or right of and below the display: the words of the display's memory that
// the icon would cover if the pixel map extended past the display are the same after DrawGrowIcon.
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t carbon_window_grow_icon_off_display.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

// DrawGrowIcon on a window with a grow box, whose corner is off the display: the words of the display's memory that the icon would
// cover if the window's pixel map extended past the display are the same afterwards
static void checkGrowIcon(const char* name, Rect where)
{
	char what[160];
	WindowPtr window = NewCWindow(NULL, &where, "\pgrow", true, documentProc, (WindowPtr) -1, true, 0);

	if (!window) {
		printf("FAIL: %s: no window\n", name);
		failures++;
		return;
	}
	SetPort((GrafPtr) window);
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) window);
	LockPixels(pm);
	char* base = GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);
	Rect bounds = (*pm)->bounds, portRect;
	GetPortBounds((CGrafPtr) window, &portRect);
	long displayWidth = bounds.right - bounds.left, displayHeight = bounds.bottom - bounds.top;
	Point corner = { portRect.bottom - 15, portRect.right - 15 };
	LocalToGlobal(&corner);
	enum { size = 15 };
	uint32_t before[size][size];
	int watched = 0, unreadable = 0;

	// the words that lie off the display, read where the formula of the pixel map puts them
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			long gy = corner.v + y, gx = corner.h + x;
			if (gx < displayWidth && gy < displayHeight)
				continue;
			const char* at = base + gy * rowBytes + gx * 4;
			unsigned char vec[1];
			if (gy < displayHeight + 8 || mincore((void*) ((uintptr_t) at & ~(uintptr_t) 4095), 4096, (char*) vec) == 0) {
				before[y][x] = *(const uint32_t*) at;
				watched++;
			} else
				unreadable++;
		}
	DrawGrowIcon(window);
	int changed = 0;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			long gy = corner.v + y, gx = corner.h + x;
			if (gx < displayWidth && gy < displayHeight)
				continue;
			const char* at = base + gy * rowBytes + gx * 4;
			unsigned char vec[1];
			if ((gy < displayHeight + 8 || mincore((void*) ((uintptr_t) at & ~(uintptr_t) 4095), 4096, (char*) vec) == 0)
					&& before[y][x] != *(const uint32_t*) at)
				changed++;
		}
	snprintf(what, sizeof what, "%s: the grow icon leaves the memory off the display alone (%d of %d words changed, %d not mapped)", name,
	         changed, watched, unreadable);
	expect(what, changed == 0);
	DisposeWindow(window);
}

int main(void)
{
	void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	Rect display = (*GetMainDevice())->gdRect;
	short width = display.right - display.left, height = display.bottom - display.top;

	if (!request) {
		printf("FAIL: _QDSetWindowPortsOnScreen is not served\n");
		return 1;
	}
	if (width < 500 || height < 400) {
		printf("SKIP: the display is too small\n");
		return 0;
	}
	request(1);
	checkGrowIcon("corner below the display", (Rect) { height - 100, 100, height + 60, 400 });
	checkGrowIcon("corner right of the display", (Rect) { 100, width - 200, 300, width + 60 });
	checkGrowIcon("corner right of and below the display", (Rect) { height - 100, width - 200, height + 60, width + 60 });
	request(0);

	printf("%s\n", failures == 0 ? "PASS carbon_window_grow_icon_off_display" : "FAIL carbon_window_grow_icon_off_display");
	return failures != 0;
}

#else

int main(void)
{
	printf("SKIP: QuickDraw is 32-bit\n");
	return 0;
}

#endif
