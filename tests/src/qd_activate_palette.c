// Copyright (C) 2026 Lubos Dolezel
//
// ActivatePalette on the 8-bit main screen: which entries of a window's palette go into the screen's color table. Contract: Inside
// Macintosh: Advanced Color Imaging, "Palette Manager": the white first entry and the black last entry of a device's table are never
// changed; an entry that is tolerant and explicit at once, or animated, is put at its index; an entry that is only explicit names the
// color at its index and changes nothing; a usage that inhibits the entry on a color 8-bit device (pmInhibitC8) keeps it out.
// i386 and ppc only; linked against an SDK before 10.6 (see qd_device_depth_old_sdk.c). Needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <sys/time.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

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

static int same(RGBColor a, RGBColor b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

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
	ShowWindow(window);
	pump(0.5);
	GDHandle device = GetMainDevice();
	if (HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr) {
		printf("FAIL: the main screen does not take 8 bits\n");
		return 1;
	}
	pump(0.5);
	const RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0};
	ColorTable* screen = *(*(*device)->gdPMap)->pmTable;
	expect("the screen's table has 256 entries", screen->ctSize == 255);
	expect("its first entry is white and its last black", same(screen->ctTable[0].rgb, white) && same(screen->ctTable[255].rgb, black));

	// a palette whose every entry is tolerant and explicit, none of them white or black
	PaletteHandle palette = NewPalette(256, NULL, pmTolerant | pmExplicit, 0);
	expect("NewPalette", palette != NULL);
	for (short i = 0; i < 256; i++) {
		RGBColor c = {(unsigned short) (0x1000 + i * 200), 0x4321, (unsigned short) (0xFFFF - i * 100)};
		SetEntryColor(palette, i, &c);
	}
	// entry 10 only explicit, entry 11 inhibited on color 8-bit devices, entry 12 animated
	SetEntryUsage(palette, 10, pmExplicit, 0);
	SetEntryUsage(palette, 11, pmTolerant | pmExplicit | pmInhibitC8, 0);
	SetEntryUsage(palette, 12, pmAnimated, 0);
	RGBColor before10 = screen->ctTable[10].rgb, before11 = screen->ctTable[11].rgb;
	SetPalette(window, palette, true);
	ActivatePalette(window);
	pump(0.3);
	screen = *(*(*device)->gdPMap)->pmTable;
	RGBColor e100, e12;
	GetEntryColor(palette, 100, &e100);
	GetEntryColor(palette, 12, &e12);
	expect("a tolerant and explicit entry is at its index", same(screen->ctTable[100].rgb, e100));
	expect("an animated entry is at its index", same(screen->ctTable[12].rgb, e12));
	expect("the first entry is still white", same(screen->ctTable[0].rgb, white));
	expect("the last entry is still black", same(screen->ctTable[255].rgb, black));
	expect("an entry that is only explicit changed nothing", same(screen->ctTable[10].rgb, before10));
	expect("an entry inhibited on color 8-bit devices changed nothing", same(screen->ctTable[11].rgb, before11));

	// AnimateEntry does not change the last entry either
	SetEntryUsage(palette, 255, pmAnimated, 0);
	RGBColor red = {0xFFFF, 0, 0};
	AnimateEntry(window, 255, &red);
	screen = *(*(*device)->gdPMap)->pmTable;
	expect("AnimateEntry leaves the last entry black", same(screen->ctTable[255].rgb, black));

	SetDepth(device, 32, 0, 0);
	DisposeWindow(window);
	printf(failures ? "FAIL qd_activate_palette\n" : "PASS qd_activate_palette\n");
	return failures != 0;
#endif
}
