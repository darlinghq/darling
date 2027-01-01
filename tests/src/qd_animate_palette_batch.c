// Copyright (C) 2026 Lubos Dolezel
//
// AnimatePalette on the 8-bit main screen: it changes dstLength animated entries of the screen's color table and shows
// the screen's windows again, once for the whole call rather than once for each entry (a program that fades the palette calls it
// many times a second, with all 254 animated entries). The windows are flushed through QDFlushPortBuffer, which posts the
// notification the test counts. Contract: Inside Macintosh: Advanced Color Imaging, "Palette Manager" (AnimatePalette, AnimateEntry),
// Imaging With QuickDraw, "Graphics Devices" (SetDepth).
// i386 and ppc only; linked against an SDK before 10.6 (see qd_device_depth_old_sdk.c). Needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

static int failures = 0;
static int flushes = 0;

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

static void flushed(CFNotificationCenterRef center, void* observer, CFStringRef name, const void* object, CFDictionaryRef info)
{
	flushes++;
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
	pump(1.0);
	GDHandle device = GetMainDevice();
	if (HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr) {
		printf("FAIL: the main screen does not take 8 bits\n");
		return 1;
	}
	pump(1.0);

	PaletteHandle palette = NewPalette(256, NULL, pmAnimated | pmExplicit, 0);
	expect("NewPalette", palette != NULL);
	SetPalette(window, palette, true);
	ActivatePalette(window);
	pump(0.5);

	CTabHandle table = GetCTable(8);
	expect("GetCTable(8)", table != NULL);
	for (int i = 1; i < 255; i++) {
		(*table)->ctTable[i].rgb.red = (unsigned short) (i * 257);
		(*table)->ctTable[i].rgb.green = (unsigned short) (65535 - i * 257);
		(*table)->ctTable[i].rgb.blue = 0x1234;
	}
	CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), &flushes, flushed, CFSTR("com.darlinghq.QD.PortFlushed"), NULL,
		CFNotificationSuspensionBehaviorDeliverImmediately);
	flushes = 0;
	AnimatePalette(window, table, 1, 1, 253);
	int whole = flushes;
	flushes = 0;
	AnimateEntry(window, 5, &(*table)->ctTable[9].rgb);
	int one = flushes;
	CFNotificationCenterRemoveObserver(CFNotificationCenterGetLocalCenter(), &flushes, CFSTR("com.darlinghq.QD.PortFlushed"), NULL);

	// the screen's table has the new colors
	const ColorTable* screen = *(*(*device)->gdPMap)->pmTable;
	expect("dstLength counts the entries: the one after the last stays", screen->ctTable[254].rgb.red != 254 * 257);
	expect("the screen's entry 100 has the color", screen->ctTable[100].rgb.red == 100 * 257 && screen->ctTable[100].rgb.blue == 0x1234);
	expect("the screen's entry 253 has the color", screen->ctTable[253].rgb.red == 253 * 257);
	expect("AnimateEntry set entry 5", screen->ctTable[5].rgb.red == 9 * 257);
	// the windows were shown again about as many times for 253 entries as for one: not once for each entry
	printf("flushes: AnimatePalette of 253 entries %d, AnimateEntry %d\n", whole, one);
	expect("AnimatePalette of 253 entries flushes the windows no more often than a single entry does plus a few",
		whole >= 1 && whole <= one + 4);

	// The shift of Apple's PaletteAnimation sample: the source range ends at the last entry of a table of 256
	AnimatePalette(window, table, 2, 1, 254);
	screen = *(*(*device)->gdPMap)->pmTable;
	expect("a range up to the table's end is taken", screen->ctTable[1].rgb.red == 2 * 257 && screen->ctTable[253].rgb.red == 254 * 257);

	SetDepth(device, 32, 0, 0);
	DisposeCTable(table);
	DisposeWindow(window);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
#endif
}
