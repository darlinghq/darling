// Copyright (C) 2026 Lubos Dolezel
//
// A window that becomes the frontmost one puts its palette into the 8-bit screen's color table without a call of ActivatePalette;
// a window without a palette of its own has the application's default one (SetPalette((WindowPtr) -1, ...)). Contract: Inside
// Macintosh: Advanced Color Imaging, "Palette Manager", "How the Palette Manager Allocates Colors for Display" and "Designating a
// Default Palette for Your Application".
// i386 and ppc only; linked against an SDK before 10.6 (see qd_device_depth_old_sdk.c). Needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <sys/time.h>

#ifndef __LP64__
static int failures = 0;

static double now(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

static void pump(double seconds)
{
	double end = now() + seconds;
	while (now() < end) {
		EventRef event;
		if (ReceiveNextEvent(0, NULL, 0.05, true, &event) == noErr) {
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
}

static PaletteHandle paletteOf(unsigned short blue)
{
	PaletteHandle palette = NewPalette(256, NULL, pmTolerant | pmExplicit, 0);
	for (short i = 0; i < 256; i++) {
		RGBColor c = {0x1234, (unsigned short) (i * 200), blue};
		SetEntryColor(palette, i, &c);
	}
	return palette;
}

static void expectBlue(const char* what, unsigned short blue)
{
	pump(0.3);
	ColorTable* screen = *(*(*GetMainDevice())->gdPMap)->pmTable;
	RGBColor c = screen->ctTable[100].rgb;
	if (c.red != 0x1234 || c.green != 100 * 200 || c.blue != blue) {
		printf("FAIL: %s: entry 100 is %04x %04x %04x\n", what, c.red, c.green, c.blue);
		failures++;
	}
}

static WindowRef newWindow(short left)
{
	Rect content = {120, left, 280, (short) (left + 200)};
	WindowRef window = NULL;
	CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &content, &window);
	return window;
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	GDHandle device = GetMainDevice();
	if (HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr) {
		printf("FAIL: the main screen does not take 8 bits\n");
		return 1;
	}
	pump(0.5);
	SetPalette((WindowRef) -1, paletteOf(0x2000), true);

	WindowRef plain = newWindow(100);
	ShowWindow(plain);
	expectBlue("a window without a palette is shown: the default palette", 0x2000);

	WindowRef own = newWindow(400);
	SetPalette(own, paletteOf(0x7000), true);
	ShowWindow(own);
	SelectWindow(own);
	expectBlue("a window with a palette comes to the front", 0x7000);

	SelectWindow(plain);
	expectBlue("the window without a palette comes to the front again", 0x2000);

	SelectWindow(own);
	expectBlue("the window with a palette comes to the front again", 0x7000);

	SetDepth(device, 32, 0, 0);
	DisposeWindow(own);
	DisposeWindow(plain);
	printf(failures ? "FAIL qd_window_palette\n" : "PASS qd_window_palette\n");
	return failures != 0;
#endif
}
