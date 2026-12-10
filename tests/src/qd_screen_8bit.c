// Copyright (C) 2026 Lubos Dolezel
//
// A window on the 8-bit (256 color) main screen mode of QuickDraw, with what it shows on the display. The test sets the
// depth to 8, draws four bars into the window's port by CopyBits from 8-bit and 32-bit offscreen worlds, changes the
// palette (SetEntries on the screen, the Palette Manager's ActivatePalette and AnimateEntry) and sets the depth back to 32.
// Between the phases it prints a "PHASEn" line and waits three seconds, in which qd_screen_8bit.sh photographs the
// display and looks for the colors of the bars. Contract: Inside Macintosh: Imaging With QuickDraw ("Graphics Devices",
// "CopyBits") and Advanced Color Imaging ("Palette Manager").
// i386 and ppc only; linked against an SDK before 10.6 (see qd_device_depth_old_sdk.c). Needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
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

static void phase(int n)
{
	printf("PHASE%d\n", n);
	fflush(stdout);
	pump(3.0);
}

static void paint(GWorldPtr world, short left, RGBColor color)
{
	CGrafPtr port; GDHandle device;
	GetGWorld(&port, &device);
	SetGWorld(world, NULL);
	Rect bar = {0, left, 160, (short) (left + 80)};
	RGBForeColor(&color);
	PaintRect(&bar);
	SetGWorld(port, device);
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
	CGrafPtr wport = GetWindowPort(window);
	expect("the window's port starts at 32 bits", GetPixDepth(GetPortPixMap(wport)) == 32);

	GDHandle main = GetMainDevice();
	expect("HasDepth 8", HasDepth(main, 8, 0, 0) == 8);
	expect("SetDepth 8", SetDepth(main, 8, 0, 0) == noErr);
	pump(0.5);
	PixMapHandle wpm = GetPortPixMap(wport);
	CTabHandle table = (*(*main)->gdPMap)->pmTable;
	expect("the window's port is 8 bits now, with the table of the screen", GetPixDepth(wpm) == 8 && (*wpm)->pmTable == table);

	RGBColor red = {0xFFFF, 0, 0}, green = {0, 0xFFFF, 0}, blue = {0, 0, 0xFFFF}, orange = {0xFFFF, 0x9999, 0};
	Rect all = {0, 0, 160, 320};
	GWorldPtr indexed = NULL, direct = NULL;
	expect("an 8-bit world", NewGWorld(&indexed, 8, &all, NULL, NULL, 0) == noErr);
	expect("a 32-bit world", NewGWorld(&direct, 32, &all, NULL, NULL, 0) == noErr);
	if (!indexed || !direct) {
		printf("FAIL: no worlds, stopping\n");
		return 1;
	}
	paint(indexed, 0, red);
	paint(indexed, 80, green);
	paint(indexed, 160, blue);
	paint(direct, 240, orange);
	Rect left = {0, 0, 160, 240}, right = {0, 240, 160, 320};
	CopyBits(GetPortBitMapForCopyBits(indexed), GetPortBitMapForCopyBits(wport), &left, &left, srcCopy, NULL);
	CopyBits(GetPortBitMapForCopyBits(direct), GetPortBitMapForCopyBits(wport), &right, &right, srcCopy, NULL);
	QDFlushPortBuffer(wport, NULL);
	// the pixels of the window's port are indices into the table
	{
		LockPixels(wpm);
		const unsigned char* base = (const unsigned char*) GetPixBaseAddr(wpm);
		long rowBytes = GetPixRowBytes(wpm);
		RGBColor c;
		SetGDevice(main);
		Index2Color(base[40 * rowBytes + 40], &c);
		expect("the first bar of the port is the index of red", c.red == 0xFFFF && c.green == 0 && c.blue == 0);
		Index2Color(base[40 * rowBytes + 280], &c);
		expect("the bar copied from 32 bits is the index of orange", c.red == 0xFFFF && c.green == 0x9999 && c.blue == 0);
		UnlockPixels(wpm);
	}
	phase(1);   // red, green, blue, orange

	// the screen's table changes: red becomes yellow
	long redIndex = Color2Index(&red), greenIndex = Color2Index(&green);
	ColorSpec yellow = {0, {0xFFFF, 0xFFFF, 0}};
	SetEntries((short) redIndex, 0, &yellow);
	expect("SetEntries has no error", QDError() == noErr);
	// the Palette Manager animates green to cyan through the window's palette
	PaletteHandle palette = NewPalette(256, NULL, pmTolerant, 0);
	expect("NewPalette", palette != NULL);
	if (palette) {
		RGBColor cyan = {0, 0xFFFF, 0xFFFF};
		SetEntryColor(palette, (short) greenIndex, &green);
		SetEntryUsage(palette, (short) greenIndex, pmAnimated + pmWhite, 0);
		SetPalette(window, palette, true);
		expect("GetPalette", GetPalette(window) == palette);
		ActivatePalette(window);
		AnimateEntry(window, (short) greenIndex, &cyan);
		RGBColor got;
		GetEntryColor(palette, (short) greenIndex, &got);
		expect("AnimateEntry changed the palette entry", got.green == 0xFFFF && got.blue == 0xFFFF && got.red == 0);
	}
	phase(2);   // yellow, cyan, blue, orange

	expect("SetDepth 32", SetDepth(main, 32, 0, 0) == noErr);
	pump(0.5);
	expect("the window's port is 32 bits again", GetPixDepth(GetPortPixMap(wport)) == 32);
	phase(3);   // the same colors, from the converted pixels

	if (palette) {
		SetPalette(window, NULL, false);
		DisposePalette(palette);
	}
	DisposeGWorld(indexed);
	DisposeGWorld(direct);
	DisposeWindow(window);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
