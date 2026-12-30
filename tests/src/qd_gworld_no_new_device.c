// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): an offscreen world made with noNewDevice has the depth and the color table of the
// device given, not the ones passed, and that device is the world's. A program that draws such a world into a window on the
// screen of 256 colors has its pixel values arrive unchanged.
// Contract: Inside Macintosh: Imaging With QuickDraw, "Offscreen Graphics Worlds" (NewGWorld, the noNewDevice flag); the
// same answers were observed on Mac OS X 10.14.4 (i386).
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_gworld_no_new_device.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_gworld_no_new_device (no 64-bit API)\n"); return 0; }
#else

static CTabHandle blackTable(void)
{
	CTabHandle t = GetCTable(8);
	int i;

	for (i = 1; i < 255; i++)
		(**t).ctTable[i].rgb = (RGBColor) { 0, 0, 0 };
	(**t).ctSeed = GetCTSeed();
	return t;
}

static void test_device_of_another_world(void)
{
	Rect r = { 0, 0, 16, 16 };
	GWorldPtr base = NULL, w = NULL;
	CTabHandle colors = GetCTable(8), passed = blackTable();
	PixMapHandle pm;

	(**colors).ctTable[1].rgb = (RGBColor) { 0x4321, 0, 0 };
	(**colors).ctSeed = GetCTSeed();
	CHECK(NewGWorld(&base, 8, &r, colors, NULL, 0) == noErr);
	GDHandle device = GetGWorldDevice(base);
	CHECK(NewGWorld(&w, 32, &r, passed, device, noNewDevice) == noErr);
	if (w == NULL)
		return;
	pm = GetGWorldPixMap(w);
	CHECK((**pm).pixelSize == 8);
	if ((**pm).pixelSize != 8)
		return;
	CHECK((**(**pm).pmTable).ctSeed == (**(**(**device).gdPMap).pmTable).ctSeed);
	CHECK((**(**pm).pmTable).ctTable[1].rgb.red == 0x4321);
	CHECK(GetGWorldDevice(w) == device);
	DisposeGWorld(w);
	// the device given stays
	CHECK((**(**device).gdPMap).pixelSize == 8);
	DisposeGWorld(base);
}

static void test_screen_device(short screenDepth)
{
	Rect r = { 0, 0, 16, 16 };
	GWorldPtr w = NULL;
	GDHandle screen = GetMainDevice();
	PixMapHandle pm;

	CHECK(NewGWorld(&w, 8, &r, blackTable(), screen, noNewDevice) == noErr);
	if (w == NULL)
		return;
	pm = GetGWorldPixMap(w);
	CHECK((**pm).pixelSize == screenDepth);
	CHECK(GetGWorldDevice(w) == screen);
	if (screenDepth == 8) {
		// the pixel values drawn in the world are the ones that arrive on the screen's side, in a world of the screen's colors
		GWorldPtr onScreen = NULL;
		CHECK((**(**pm).pmTable).ctSeed == (**(**(**screen).gdPMap).pmTable).ctSeed);
		CHECK(NewGWorld(&onScreen, 0, &r, NULL, NULL, 0) == noErr);
		CHECK(LockPixels(pm) && LockPixels(GetGWorldPixMap(onScreen)));
		((unsigned char*) GetPixBaseAddr(pm))[0] = 7;
		CopyBits(GetPortBitMapForCopyBits(w), GetPortBitMapForCopyBits(onScreen), &r, &r, srcCopy, NULL);
		CHECK(((unsigned char*) GetPixBaseAddr(GetGWorldPixMap(onScreen)))[0] == 7);
		DisposeGWorld(onScreen);
	}
	DisposeGWorld(w);
	CHECK((**(**screen).gdPMap).pixelSize == screenDepth);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	GDHandle screen = GetMainDevice();
	short depth = (**(**screen).gdPMap).pixelSize;

	test_device_of_another_world();
	test_screen_device(depth);
	if (HasDepth(screen, 8, 0, 0) && SetDepth(screen, 8, 0, 0) == noErr) {
		test_screen_device(8);
		SetDepth(screen, depth, 0, 0);
	}
	printf("%s qd_gworld_no_new_device\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
#endif
