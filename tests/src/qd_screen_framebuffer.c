// Copyright (C) 2026 Lubos Dolezel
//
// Drawing straight into the screen, as the games and Carbon programs of the era before Mac OS X 10.6 did: the pixel map of
// the main graphics device and the CoreGraphics display (CGDisplayBaseAddress, CGDisplayBytesPerRow,
// CGDisplayBitsPerPixel) give the address of the pixels of the screen and the length of a row, the program writes pixels
// there, and what it wrote is on the display. A program linked against an SDK before 10.6 gets such memory; a program of
// a later SDK keeps the NULL base address of the main device that Mac OS X 10.14.4 gives (tests/src/qd_device_depth.c).
// Contract: Inside Macintosh: Imaging With QuickDraw, "Graphics Devices" (the pixel map of a screen device, SetDepth, SetEntries)
// and the CoreGraphics reference for the direct display functions (CGDisplayBaseAddress and the other CGDisplay functions
// that describe the framebuffer).
//
// Phases, each announced by a "PHASEn" line, after which the program keeps the display for three seconds so that
// qd_screen_framebuffer.sh photographs it; each shows four bars of 200 x 100 pixels in the middle of the display:
//   PHASE1  32 bits: red, green, blue, yellow
//   PHASE2  SetDepth(8), indices 1 to 4 with SetEntries colors: red, green, blue, yellow
//   PHASE3  the palette changed by SetEntries (what is on the screen is not written again): yellow, blue, green, red
//   PHASE4  SetDepth(16), 1-5-5-5 pixels: red, green, blue, yellow
//   PHASE5  SetDepth(32) again: yellow, red, green, blue
//   PHASE6  a window of the program over the bars (32 bits, red, green, blue, yellow): the framebuffer is behind the windows,
//           so no bar can be seen
//   PHASE7  the display captured (CGDisplayCapture), the window still there: the framebuffer is above it, the bars are seen
// A program of a later SDK prints "NEWSDK" and checks that the main device has no base address.
// i386 and ppc only (the QuickDraw devices are 32-bit). Build for the old SDK:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_screen_framebuffer.c -framework ApplicationServices -framework CoreServices -Wl,-sdk_version,10.5
// Needs a window system.

#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern uint32_t dyld_get_program_sdk_version(void);

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static void pump(double seconds)
{
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
}

static void phase(int n)
{
	printf("PHASE%d\n", n);
	fflush(stdout);
	pump(3.0);
}

enum { BarWidth = 200, BarHeight = 100 };

// Four bars of the given pixel values in the middle of the screen, the rest of the screen black (0)
static void drawBars(GDHandle gd, uint32_t v0, uint32_t v1, uint32_t v2, uint32_t v3)
{
	PixMapPtr pm = *(*gd)->gdPMap;
	char* base = pm->baseAddr;
	long rowBytes = pm->rowBytes & 0x3FFF;
	int depth = pm->pixelSize;
	uint32_t values[4] = {v0, v1, v2, v3};
	long width = pm->bounds.right - pm->bounds.left, height = pm->bounds.bottom - pm->bounds.top;
	long left = (width - 4 * BarWidth) / 2, top = (height - BarHeight) / 2;
	for (long y = 0; y < height; y++) {
		char* row = base + y * rowBytes;
		for (long x = 0; x < width; x++) {
			uint32_t value = (y >= top && y < top + BarHeight && x >= left && x < left + 4 * BarWidth) ? values[(x - left) / BarWidth] : 0;
			if (depth == 32)
				((uint32_t*) row)[x] = value;
			else if (depth == 16)
				((uint16_t*) row)[x] = (uint16_t) value;
			else
				((uint8_t*) row)[x] = (uint8_t) value;
		}
	}
}

static void setColors(const uint16_t rgb[4][3])
{
	ColorSpec entries[4];
	for (int i = 0; i < 4; i++) {
		entries[i].value = (short) (i + 1);
		entries[i].rgb.red = rgb[i][0];
		entries[i].rgb.green = rgb[i][1];
		entries[i].rgb.blue = rgb[i][2];
	}
	SetEntries(-1, 3, entries);
	expect("SetEntries has no error", QDError() == noErr);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw devices are 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	GDHandle main = GetMainDevice();
	CGDirectDisplayID display = CGMainDisplayID();
	PixMapHandle pm = (*main)->gdPMap;
	long width = (*pm)->bounds.right - (*pm)->bounds.left;

	if (dyld_get_program_sdk_version() >= 0x000A0600) {
		printf("NEWSDK\n");
		expect("the main device of a program of a later SDK has no base address", (*pm)->baseAddr == NULL);
		expect("its pixel map still needs 32-bit addressing", PixMap32Bit(pm));
		expect("SetDepth(8) changes nothing", SetDepth(main, 8, 0, 0) == noErr && (*(*main)->gdPMap)->pixelSize == 32);
		printf(failures ? "FAIL qd_screen_framebuffer\n" : "PASS qd_screen_framebuffer\n");
		return failures != 0;
	}

	printf("OLDSDK\n");
	void* base = (*pm)->baseAddr;
	expect("the main device has a base address", base != NULL);
	expect("it is the base address of the CoreGraphics display", base == CGDisplayBaseAddress(display));
	expect("it is stable", (*(*main)->gdPMap)->baseAddr == base && GetMainDevice() == main);
	expect("the rows are as long as the display is wide", ((*pm)->rowBytes & 0x3FFF) >= width * 4);
	expect("CGDisplayBytesPerRow is the row size of the pixel map", CGDisplayBytesPerRow(display) == (size_t) ((*pm)->rowBytes & 0x3FFF));
	expect("CGDisplayBitsPerPixel is 32", CGDisplayBitsPerPixel(display) == 32);
	expect("the screen pixel map is of 32-bit addresses", PixMap32Bit(pm) && (*pm)->pmVersion == 4);
	expect("CGDisplayAddressForPosition follows the rows",
		(char*) CGDisplayAddressForPosition(display, 3, 2) == (char*) base + 2 * CGDisplayBytesPerRow(display) + 12);

	drawBars(main, 0x00FF0000, 0x0000FF00, 0x000000FF, 0x00FFFF00);
	phase(1);

	expect("SetDepth 8", SetDepth(main, 8, 0, 0) == noErr);
	pm = (*main)->gdPMap;
	expect("the pixel map is 8 bits", (*pm)->pixelSize == 8 && (*pm)->baseAddr != NULL);
	expect("CGDisplayBitsPerPixel is 8 and the rows are one byte per pixel",
		CGDisplayBitsPerPixel(display) == 8 && CGDisplayBytesPerRow(display) == (size_t) ((*pm)->rowBytes & 0x3FFF) && ((*pm)->rowBytes & 0x3FFF) >= width);
	void* base8 = (*pm)->baseAddr;
	expect("the address is stable at the same depth", base8 == CGDisplayBaseAddress(display) && (*pm)->baseAddr == base8);
	SetGDevice(main);
	static const uint16_t first[4][3] = {{0xFFFF, 0, 0}, {0, 0xFFFF, 0}, {0, 0, 0xFFFF}, {0xFFFF, 0xFFFF, 0}};
	setColors(first);
	drawBars(main, 1, 2, 3, 4);
	phase(2);

	static const uint16_t second[4][3] = {{0xFFFF, 0xFFFF, 0}, {0, 0, 0xFFFF}, {0, 0xFFFF, 0}, {0xFFFF, 0, 0}};
	setColors(second);
	phase(3);

	expect("SetDepth 16", SetDepth(main, 16, 0, 0) == noErr);
	pm = (*main)->gdPMap;
	expect("the pixel map is 16 bits", (*pm)->pixelSize == 16 && (*pm)->baseAddr != NULL && CGDisplayBitsPerPixel(display) == 16);
	expect("the rows are two bytes per pixel", ((*pm)->rowBytes & 0x3FFF) >= width * 2 && CGDisplayBytesPerRow(display) == (size_t) ((*pm)->rowBytes & 0x3FFF));
	drawBars(main, 0x7C00, 0x03E0, 0x001F, 0x7FE0);
	phase(4);

	expect("SetDepth 32", SetDepth(main, 32, 0, 0) == noErr);
	pm = (*main)->gdPMap;
	expect("the pixel map is 32 bits again", (*pm)->pixelSize == 32 && (*pm)->baseAddr != NULL && CGDisplayBitsPerPixel(display) == 32);
	drawBars(main, 0x00FFFF00, 0x00FF0000, 0x0000FF00, 0x000000FF);
	phase(5);

	// A window over the bars, then the display captured
	drawBars(main, 0x00FF0000, 0x0000FF00, 0x000000FF, 0x00FFFF00);
	long left = (width - 4 * BarWidth) / 2, top = (((*pm)->bounds.bottom - (*pm)->bounds.top) - BarHeight) / 2;
	Rect bounds = {(short) (top - 100), (short) (left - 100), (short) (top + BarHeight + 100), (short) (left + 4 * BarWidth + 100)};
	WindowRef window = NULL;
	expect("a window", CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window) == noErr && window);
	if (window) {
		ShowWindow(window);
		pump(0.5);
	}
	phase(6);
	expect("CGDisplayCapture", CGDisplayCapture(display) == kCGErrorSuccess);
	phase(7);
	CGDisplayRelease(display);
	if (window)
		DisposeWindow(window);

	printf(failures ? "FAIL qd_screen_framebuffer\n" : "PASS qd_screen_framebuffer\n");
	return failures != 0;
#endif
}
