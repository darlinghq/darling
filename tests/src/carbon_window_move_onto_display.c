// Copyright (C) 2026 Lubos Dolezel
//
// A window of a classic application that is moved from beyond the edge of the main display onto it: the part of its content that comes
// onto the display is erased and goes into the window's update region. Such a window's port has the display's memory laid out for it
// (_QDSetWindowPortsOnScreen, which the classic launcher asks for), so it has pixels only for the part of its rectangle that is on the
// display, and the Window Manager of the classic Mac OS gives a window no pixels of its own: what comes onto the screen when a window
// moves is erased in the window's content color and drawn by the application on the update event that follows (Inside Macintosh:
// Macintosh Toolbox Essentials, Window Manager, "MoveWindow" and "How a Window Is Drawn"). A dialog whose rectangle reaches past the
// display and that is then centred (an alert position) must be drawn in full, not only in the part that was on the display at first.
// Checks, for a window made right of and below the display and moved onto it: the pixels of the part that came onto the display are
// white (the content color of a new window), the pixels that were on the display keep what was drawn there, and the update region holds
// the part that came onto the display.
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t carbon_window_move_onto_display.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system (X11 or Wayland).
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

// Whether the window's port has a pixel at the local point (h, v); *pixel is its value
static int pixelAt(WindowPtr window, short h, short v, uint32_t* pixel)
{
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) window);
	Rect bounds = (*pm)->bounds;
	short depth = (*pm)->pixelSize;
	const unsigned char* base = (const unsigned char*) GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);

	if (h < bounds.left || h >= bounds.right || v < bounds.top || v >= bounds.bottom || !base)
		return 0;
	const unsigned char* row = base + (long) (v - bounds.top) * rowBytes;
	long x = h - bounds.left;
	switch (depth) {
		case 32: *pixel = *(const uint32_t*) (row + x * 4); break;
		case 16: *pixel = *(const uint16_t*) (row + x * 2); break;
		case 8: *pixel = row[x]; break;
		default: *pixel = (row[x * depth / 8] >> (8 - depth - (x * depth) % 8)) & ((1u << depth) - 1); break;
	}
	return 1;
}

// Whether a pixel of the port is white in its depth: all bits set in the direct depths, index 0 in the indexed ones
static int isWhite(WindowPtr window, uint32_t pixel)
{
	short depth = (*GetGWorldPixMap((GWorldPtr) window))->pixelSize;

	if (depth == 32)
		return (pixel & 0x00FFFFFF) == 0x00FFFFFF || (pixel & 0xFFFFFF00) == 0xFFFFFF00;
	if (depth == 16)
		return (pixel & 0x7FFF) == 0x7FFF;
	return pixel == 0;
}

int main(void)
{
	void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	Rect display = (*GetMainDevice())->gdRect;
	short width = display.right - display.left, height = display.bottom - display.top;
	char what[200];

	if (!request) {
		printf("FAIL: _QDSetWindowPortsOnScreen is not served\n");
		return 1;
	}
	if (width < 640 || height < 480) {
		printf("SKIP: the display is too small\n");
		return 0;
	}
	request(1);

	// 300 by 200, of which the left 150 by the top 100 are on the display
	Rect where = { height - 100, width - 150, height + 100, width + 150 };
	static const unsigned char title[] = { 4, 'm', 'o', 'v', 'e' };
	WindowPtr window = NewCWindow(NULL, &where, title, false, plainDBox, (WindowPtr) -1, false, 0);

	if (!window) {
		printf("FAIL: no window\n");
		return 1;
	}
	SetPortWindowPort(window);

	// what is on the display is painted black, as a program draws its window
	Rect onDisplay = { 0, 0, 100, 150 };
	PaintRect(&onDisplay);
	uint32_t pixel = 0;
	expect("before the move, the window has no pixels right of the display", !pixelAt(window, 200, 50, &pixel));
	expect("before the move, the part on the display is drawn", pixelAt(window, 50, 50, &pixel) && !isWhite(window, pixel));

	// an update region left from the window's creation is not the move's
	RgnHandle none = NewRgn();
	RectRgn(none, &(Rect) { -1000, -1000, 1000, 1000 });
	ValidWindowRgn(window, none);
	DisposeRgn(none);

	MoveWindow(window, 100, 100, false);

	Rect content;
	GetWindowBounds(window, kWindowContentRgn, &content);
	snprintf(what, sizeof what, "the window is at (100, 100) after the move (it is at (%d, %d))", content.left, content.top);
	expect(what, content.left == 100 && content.top == 100);

	struct { short h, v; int drawn; } points[] = {
		{ 50, 50, 1 },     // on the display before and after: what was drawn stays
		{ 200, 50, 0 },    // came onto the display from the right
		{ 50, 150, 0 },    // came onto the display from below
		{ 250, 180, 0 },   // from right of and below the display
	};
	RgnHandle update = NewRgn();
	GetWindowRegion(window, kWindowUpdateRgn, update);
	for (size_t i = 0; i < sizeof points / sizeof points[0]; i++) {
		int has = pixelAt(window, points[i].h, points[i].v, &pixel);
		Point global = { content.top + points[i].v, content.left + points[i].h };

		if (points[i].drawn) {
			snprintf(what, sizeof what, "(%d, %d) keeps what was drawn (0x%x)", points[i].h, points[i].v, (unsigned) pixel);
			expect(what, has && !isWhite(window, pixel));
			snprintf(what, sizeof what, "(%d, %d), which was on the display, is not in the update region", points[i].h, points[i].v);
			expect(what, !PtInRgn(global, update));
		} else {
			snprintf(what, sizeof what, "(%d, %d), which came onto the display, is white (0x%x)", points[i].h, points[i].v, (unsigned) pixel);
			expect(what, has && isWhite(window, pixel));
			snprintf(what, sizeof what, "(%d, %d), which came onto the display, is in the update region", points[i].h, points[i].v);
			expect(what, PtInRgn(global, update));
		}
	}
	DisposeRgn(update);
	DisposeWindow(window);
	request(0);

	printf("%s\n", failures == 0 ? "PASS carbon_window_move_onto_display" : "FAIL carbon_window_move_onto_display");
	return failures != 0;
}

#else

int main(void)
{
	printf("SKIP: QuickDraw is 32-bit\n");
	return 0;
}

#endif
