// Copyright (C) 2026 Lubos Dolezel
//
// The Quartz context of a classic application's window port stays inside the display's memory that the window's pixel map describes.
// A window whose port has the display's memory laid out for it (_QDSetWindowPortsOnScreen, which the classic launcher asks for) has pixels
// only for the part of its rectangle that is on the main display: its pixel map is the display's rectangle in the window's local
// coordinates (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record"), and QuickDraw clips to it. A window that reaches past
// the display's right or bottom edge, or one that is partly above or left of it, must give QDBeginCGContext a context that addresses
// only those pixels: a context of the whole port rectangle writes past the memory of the display (a heap overrun that shows up as
// crashes at random places later), and one that starts above the first row writes before it.
// Checks, for windows that are larger than the display and ones that hang over each edge: the bitmap of the context lies inside the pixel
// map's memory, its rows are the pixel map's, and what Quartz draws at a point of the port's coordinates is the pixel QuickDraw reads
// at that local point.
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_window_oversize_context.c -framework Carbon -Wl,-sdk_version,10.5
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

static int rgbIs(const RGBColor* c, unsigned r, unsigned g, unsigned b)
{
	return c->red >> 8 == r && c->green >> 8 == g && c->blue >> 8 == b;
}

// One window at the global rectangle `where`: its Quartz context lies in the pixel map, and drawing in the port's coordinates lands at the
// matching local point of QuickDraw
static void checkWindow(const char* name, Rect where)
{
	char what[160];
	WindowPtr window = NewCWindow(NULL, &where, "\pbig", true, plainDBox, (WindowPtr) -1, true, 0);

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
	long memory = rowBytes * (long) (bounds.bottom - bounds.top);

	CGContextRef context = NULL;
	OSStatus err = QDBeginCGContext((CGrafPtr) window, &context);

	snprintf(what, sizeof what, "%s: QDBeginCGContext gives a context", name);
	expect(what, err == noErr && context != NULL);
	if (err != noErr || context == NULL) {
		DisposeWindow(window);
		return;
	}
	char* data = CGBitmapContextGetData(context);
	size_t bytesPerRow = CGBitmapContextGetBytesPerRow(context), width = CGBitmapContextGetWidth(context),
	       height = CGBitmapContextGetHeight(context);

	snprintf(what, sizeof what, "%s: the bitmap starts inside the display's memory", name);
	expect(what, data >= base && data < base + memory);
	snprintf(what, sizeof what, "%s: the bitmap ends inside the display's memory", name);
	expect(what, data + (height - 1) * bytesPerRow + width * 4 <= base + memory);
	snprintf(what, sizeof what, "%s: the rows of the bitmap are the pixel map's", name);
	expect(what, bytesPerRow == (size_t) rowBytes);
	snprintf(what, sizeof what, "%s: a row of the bitmap fits in a row of the pixel map", name);
	expect(what, width * 4 <= bytesPerRow);

	// A point of the port that is on the display: the first local row and column that the pixel map holds, inset a little
	short top = portRect.top > bounds.top ? portRect.top : bounds.top, left = portRect.left > bounds.left ? portRect.left : bounds.left;
	short y = top + 5, x = left + 7;
	// Quartz's y runs up from the port's bottom edge; the local row y is the strip from y to y + 1
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(x - portRect.left, portRect.bottom - y - 1, 1, 1));
	CGContextSetRGBFillColor(context, 0, 0, 1, 1);
	CGContextFillRect(context, CGRectMake(x - portRect.left + 2, portRect.bottom - y - 1, 1, 1));
	QDEndCGContext((CGrafPtr) window, &context);

	RGBColor c;
	GetCPixel(x, y, &c);
	snprintf(what, sizeof what, "%s: a point drawn by Quartz is the pixel QuickDraw reads at that local point (red)", name);
	expect(what, rgbIs(&c, 255, 0, 0));
	GetCPixel(x + 2, y, &c);
	snprintf(what, sizeof what, "%s: a second point two columns on (blue)", name);
	expect(what, rgbIs(&c, 0, 0, 255));
	GetCPixel(x + 1, y, &c);
	snprintf(what, sizeof what, "%s: the point between them is not painted", name);
	expect(what, !rgbIs(&c, 255, 0, 0) && !rgbIs(&c, 0, 0, 255));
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
	// larger than the display in both directions
	checkWindow("larger than the display", (Rect) { 60, 40, 60 + height + 200, 40 + width + 300 });
	// reaching past the bottom edge, and past the right edge
	checkWindow("past the bottom edge", (Rect) { height - 80, 100, height + 120, 300 });
	checkWindow("past the right edge", (Rect) { 100, width - 90, 300, width + 110 });
	// partly above and left of the display, where the window system allows it
	checkWindow("above and left of the display", (Rect) { -50, -70, 250, 330 });
	request(0);

	printf("%s\n", failures == 0 ? "PASS qd_window_oversize_context" : "FAIL qd_window_oversize_context");
	return failures != 0;
}

#else

int main(void)
{
	printf("SKIP: QuickDraw is 32-bit\n");
	return 0;
}

#endif
