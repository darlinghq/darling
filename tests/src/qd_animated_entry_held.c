// Copyright (C) 2026 Lubos Dolezel
//
// The entry of an animated palette color is the palette's alone: what is drawn in another color, however near, takes another
// entry, so that AnimatePalette changes only what was drawn with PmForeColor. Contract: Inside Macintosh: Advanced Color
// Imaging, "Palette Manager", animated colors (their entries are reserved; Color2Index does not give a reserved entry).
// i386 and ppc only. Needs a window system.

#include <Carbon/Carbon.h>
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
// The pixel value that a filled rectangle of the current colors leaves in the window
static int painted(WindowRef window)
{
	Rect r = { 10, 10, 20, 20 };
	PaintRect(&r);
	PixMapHandle pixels = GetPortPixMap(GetWindowPort(window));
	Rect bounds = (*pixels)->bounds;
	const unsigned char* base = (const unsigned char*) GetPixBaseAddr(pixels);
	return base[(15 - bounds.top) * ((*pixels)->rowBytes & 0x3FFF) + 15 - bounds.left];
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	Rect content = {120, 120, 280, 440};
	WindowRef window = NULL;
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &content, &window) != noErr) {
		printf("FAIL: CreateNewWindow\n");
		return 1;
	}
	GDHandle device = GetMainDevice();
	if (HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr) {
		printf("FAIL: the main screen does not take 8 bits\n");
		return 1;
	}
	ShowWindow(window);
	SetPortWindowPort(window);
	SetGDevice(device);

	const short entry = 20;
	const RGBColor color = {0x1234, 0x8765, 0x4321}, other = {0x9999, 0x1111, 0x7777};
	PaletteHandle palette = NewPalette(32, NULL, pmCourteous, 0);
	SetEntryColor(palette, entry, &color);
	SetEntryUsage(palette, entry, pmAnimated, 0);
	SetPalette(window, palette, false);
	ActivatePalette(window);

	RGBColor held = (*(*(*device)->gdPMap)->pmTable)->ctTable[entry].rgb;
	expect("the animated color is in the screen's table", held.red == color.red && held.green == color.green && held.blue == color.blue);
	expect("Color2Index gives another entry for the same color", Color2Index(&color) != entry);
	RGBForeColor(&color);
	expect("drawing in the same color takes another entry", painted(window) != entry);
	PmForeColor(entry);
	expect("PmForeColor draws with the entry", painted(window) == entry);
	AnimateEntry(window, entry, &other);
	RGBForeColor(&other);
	expect("so does drawing in the color it was animated to", painted(window) != entry && Color2Index(&other) != entry);

	// a palette without animated colors gives the entry back
	PaletteHandle plain = NewPalette(32, NULL, pmTolerant | pmExplicit, 0);
	SetEntryColor(plain, entry, &color);
	SetPalette(window, plain, false);
	ActivatePalette(window);
	expect("the entry is free again with another palette", Color2Index(&color) == entry);

	SetPalette(window, palette, false);
	ActivatePalette(window);
	expect("held again", Color2Index(&color) != entry);
	DisposeWindow(window);
	expect("free again when the window is gone", Color2Index(&(*(*(*device)->gdPMap)->pmTable)->ctTable[entry].rgb) == entry);

	RestoreDeviceClut(device);
	printf(failures ? "FAIL: %d failures\n" : "PASS\n", failures);
	return failures != 0;
#endif
}
