// Copyright (C) 2026 Lubos Dolezel
//
// A classic application's window port is the main display's memory: the pixel map of a window describes the whole display (baseAddr
// is the display's first pixel, rowBytes the display's row size, bounds the display's rectangle in the window's local coordinates),
// and the pixel at local (x, y) is at baseAddr + (y - bounds.top) * rowBytes + (x - bounds.left) * bytes per pixel, which is also
// baseAddr + (global y) * rowBytes + (global x) * bytes per pixel. Reference: Inside Macintosh: Imaging With QuickDraw, "The BitMap
// Record", "The PixMap Record" and "Window Manager" (the port bits of a window are the screen's).
// The classic launcher asks for this with the SPI _QDSetWindowPortsOnScreen; the program does the same. Checks, for a window that is
// not at the top left of a display: the layout of the pixel map; a pixel written to the memory by either formula is the pixel
// QuickDraw reads at the local point, and a pixel painted by QuickDraw is where both formulas find it; the content stays with the
// window when it moves; and without the request the pixel map is the window's own (bounds equal to the port rectangle).
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_window_screen_pixels.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static uint32_t read32(const char* base, long rowBytes, int row, int column)
{
	return *(const uint32_t*) (base + (long) row * rowBytes + (long) column * 4);
}

static int rgbIs(const RGBColor* c, unsigned r, unsigned g, unsigned b)
{
	return c->red >> 8 == r && c->green >> 8 == g && c->blue >> 8 == b;
}

int main(void)
{
	void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	Rect display = (*GetMainDevice())->gdRect;
	int width = display.right - display.left, height = display.bottom - display.top;

	if (!request) {
		printf("FAIL: _QDSetWindowPortsOnScreen is not served\n");
		return 1;
	}
	if (width < 500 || height < 400) {
		printf("SKIP: the display is too small\n");
		return 0;
	}

	Rect content = { 120, 160, 120 + 100, 160 + 200 };
	WindowPtr plain = NewCWindow(NULL, &content, "\pplain", true, documentProc, (WindowPtr) -1, true, 0);
	SetPort((GrafPtr) plain);
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) plain);
	Rect bounds = (*pm)->bounds, portRect;
	GetPortBounds((CGrafPtr) plain, &portRect);
	expect("without the request the pixel map is the window's own: bounds are the port rectangle",
	       bounds.top == portRect.top && bounds.left == portRect.left && bounds.bottom == portRect.bottom && bounds.right == portRect.right);
	DisposeWindow(plain);

	request(1);
	WindowPtr window = NewCWindow(NULL, &content, "\pscreen", true, documentProc, (WindowPtr) -1, true, 0);
	SetPort((GrafPtr) window);
	pm = GetGWorldPixMap((GWorldPtr) window);
	LockPixels(pm);
	char* base = GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);
	bounds = (*pm)->bounds;
	GetPortBounds((CGrafPtr) window, &portRect);
	Point origin = { portRect.top, portRect.left };
	LocalToGlobal(&origin);
	expect("the pixel map is 32 bits deep", (*pm)->pixelSize == 32);
	expect("bounds is the display's rectangle in local coordinates",
	       bounds.left == -origin.h && bounds.top == -origin.v && bounds.right - bounds.left == width && bounds.bottom - bounds.top == height);
	expect("rowBytes is the main device's, one row of the display", rowBytes == ((*(*GetMainDevice())->gdPMap)->rowBytes & 0x3FFF)
	       && rowBytes == (long) width * 4);

	// 1. QuickDraw paints, the memory shows it where both formulas look
	RGBColor red = { 0xFFFF, 0, 0 }, green = { 0, 0xFFFF, 0 };
	RGBForeColor(&red);
	Rect box = { 10, 20, 30, 60 };
	PaintRect(&box);
	uint32_t painted = read32(base, rowBytes, 15 - bounds.top, 25 - bounds.left);
	expect("a pixel painted by QuickDraw is at base + (y - bounds.top) * rowBytes + (x - bounds.left) * 4 (red)", (painted & 0x00FFFFFF) == 0x00FF0000);
	Point p = { 15, 25 };
	LocalToGlobal(&p);
	expect("the same pixel is at the global position", read32(base, rowBytes, p.v, p.h) == painted);

	// 2. the program writes, QuickDraw reads
	*(uint32_t*) (base + (long) (40 - bounds.top) * rowBytes + (long) (30 - bounds.left) * 4) = 0xFF00FF00;
	Point q = { 41, 31 };
	LocalToGlobal(&q);
	*(uint32_t*) (base + (long) q.v * rowBytes + (long) q.h * 4) = 0xFF00FF00;
	RGBColor c;
	GetCPixel(30, 40, &c);
	expect("a pixel written by the formula of the bounds is read by QuickDraw (green)", rgbIs(&c, 0, 255, 0));
	GetCPixel(31, 41, &c);
	expect("a pixel written by the formula of the global position is read by QuickDraw (green)", rgbIs(&c, 0, 255, 0));
	(void) green;

	// 3. the window moves: the pixel map follows and the content stays with the window
	MoveWindow(window, 300, 200, false);
	pm = GetGWorldPixMap((GWorldPtr) window);
	LockPixels(pm);
	base = GetPixBaseAddr(pm);
	rowBytes = GetPixRowBytes(pm);
	bounds = (*pm)->bounds;
	origin = (Point) { portRect.top, portRect.left };
	LocalToGlobal(&origin);
	// (a window system that places the windows itself, Wayland, may leave the window where it put it: the position is whatever
	// LocalToGlobal says, and the pixel map has to follow that)
	expect("bounds follow the window", bounds.left == -origin.h && bounds.top == -origin.v);
	GetCPixel(25, 15, &c);
	expect("the painted pixel is still where it was in the window (red)", rgbIs(&c, 255, 0, 0));
	expect("and the formula finds it at the new position",
	       (read32(base, rowBytes, 15 - bounds.top, 25 - bounds.left) & 0x00FFFFFF) == 0x00FF0000);

	// 4. writes over the whole window by the formula stay in the memory of the pixel map (no overflow)
	for (int y = 0; y < 100; y++)
		for (int x = 0; x < 200; x++)
			*(uint32_t*) (base + (long) (y - bounds.top) * rowBytes + (long) (x - bounds.left) * 4) = 0xFF0000FF;
	GetCPixel(199, 99, &c);
	expect("the last pixel of the window written by the formula is read by QuickDraw (blue)", rgbIs(&c, 0, 0, 255));
	DisposeWindow(window);

	// 5. the screen at 256 colors (a program linked against an SDK before 10.6): a window made then has the device's row size as well
	SetDepth(GetMainDevice(), 8, 0, 0);
	if ((*(*GetMainDevice())->gdPMap)->pixelSize == 8) {
		window = NewCWindow(NULL, &content, "\pindexed", true, documentProc, (WindowPtr) -1, true, 0);
		pm = GetGWorldPixMap((GWorldPtr) window);
		expect("at 8 bits the window's rowBytes is the main device's",
		       ((*pm)->rowBytes & 0x3FFF) == ((*(*GetMainDevice())->gdPMap)->rowBytes & 0x3FFF)
		       && ((*pm)->rowBytes & 0x3FFF) == width);
		DisposeWindow(window);
		SetDepth(GetMainDevice(), 32, 0, 0);
	}
	request(0);

	printf("%s\n", failures == 0 ? "PASS qd_window_screen_pixels" : "FAIL qd_window_screen_pixels");
	return failures != 0;
}

#else

int main(void)
{
	printf("SKIP: QuickDraw is 32-bit\n");
	return 0;
}

#endif
