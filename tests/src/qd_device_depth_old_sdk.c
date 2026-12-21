// Copyright (C) 2026 Lubos Dolezel
//
// The 8-bit (256 color) and 16-bit screen modes that QuickDraw gives a program of the era that asked for them: a program
// linked against an SDK before 10.6 sees HasDepth answer 1, 2, 4, 8, 16 and 32 for the main screen, and SetDepth switches the
// screen of the process (the depth, the pixel format and, at 8 bits, the standard color table of GetCTable(8)).
// Contract: Inside Macintosh: Imaging With QuickDraw, "Graphics Devices" (HasDepth, SetDepth, the device's pixel map)
// and the QuickDraw Reference (SetEntries, Color2Index). A program linked against a recent SDK keeps the single
// 32-bit mode of Mac OS X 10.14.4 (tests/src/qd_device_depth.c).
// i386 and ppc only. Build with the old SDK recorded:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_device_depth_old_sdk.c -framework ApplicationServices -framework CoreServices -Wl,-sdk_version,10.5
// Needs the window system for the display list only.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static short depthOf(GDHandle gd) { return (*(*gd)->gdPMap)->pixelSize; }

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw devices are 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	GDHandle main = GetMainDevice();
	static const short wanted[] = {1, 2, 4, 8, 16, 32};
	static const short refused[] = {0, 3, 7, 24, 64};
	for (unsigned i = 0; i < sizeof wanted / sizeof wanted[0]; i++)
		expect("HasDepth is the depth for 1, 2, 4, 8, 16 and 32", HasDepth(main, wanted[i], 0, 0) == wanted[i] && HasDepth(main, wanted[i], 1, 1) == wanted[i]);
	for (unsigned i = 0; i < sizeof refused / sizeof refused[0]; i++)
		expect("HasDepth is 0 for the other depths", HasDepth(main, refused[i], 0, 0) == 0);
	expect("the screen starts at 32 bits, direct", depthOf(main) == 32 && (*main)->gdType == 2);

	// 8 bits: indexed, with the standard table
	SInt32 seedBefore = GetCTSeed();
	expect("SetDepth 8", SetDepth(main, 8, 0, 0) == noErr);
	PixMapHandle pm = (*main)->gdPMap;
	expect("the pixel map is 8 bits, indexed, one component", (*pm)->pixelSize == 8 && (*pm)->pixelType == 0 && (*pm)->cmpCount == 1 && (*pm)->cmpSize == 8);
	expect("the device is a clut device", (*main)->gdType == 0);
	CTabHandle table = (*pm)->pmTable;
	expect("the table has 256 entries", table && *table && (*table)->ctSize == 255);
	expect("the table got a new seed", table && (*table)->ctSeed > seedBefore);
	RGBColor c;
	Index2Color(0, &c);
	expect("index 0 is white in the standard table", c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF);
	Index2Color(255, &c);
	expect("index 255 is black in the standard table", c.red == 0 && c.green == 0 && c.blue == 0);
	RGBColor red = {0xFFFF, 0, 0};
	long redIndex = Color2Index(&red);
	Index2Color(redIndex, &c);
	expect("pure red is in the standard table", c.red == 0xFFFF && c.green == 0 && c.blue == 0);
	expect("the rectangle of the device keeps its size and the pixel map has one byte per pixel",
		(*pm)->bounds.right - (*pm)->bounds.left == (*main)->gdRect.right - (*main)->gdRect.left &&
		((*pm)->rowBytes & 0x3FFF) >= (*pm)->bounds.right - (*pm)->bounds.left);
	expect("HasDepth 8 and 32 still hold", HasDepth(main, 8, 0, 0) == 8 && HasDepth(main, 32, 0, 0) == 32);

	// SetEntries changes the table of the screen
	ColorSpec entry = {0, {0x1234, 0x5678, 0x9ABC}};
	SetGDevice(main);
	SetEntries(7, 0, &entry);
	expect("SetEntries has no error", QDError() == noErr);
	Index2Color(7, &c);
	expect("SetEntries changed entry 7 of the screen's table", c.red == 0x1234 && c.green == 0x5678 && c.blue == 0x9ABC);

	// a world of the display depth shares the table, one of depth 8 has its own copy of the standard one
	Rect bounds = {0, 0, 8, 8};
	GWorldPtr display = NULL, own = NULL;
	expect("NewGWorld at depth 0", NewGWorld(&display, 0, &bounds, NULL, NULL, 0) == noErr);
	expect("the world of depth 0 is 8 bits and shares the table",
		GetPixDepth(GetGWorldPixMap(display)) == 8 && (*GetGWorldPixMap(display))->pmTable == table);
	expect("NewGWorld at depth 8", NewGWorld(&own, 8, &bounds, NULL, NULL, 0) == noErr);
	if (!own || !display || !table) {
		printf("FAIL: no 8-bit world or table, stopping\n");
		return 1;
	}
	PixMapHandle opm = GetGWorldPixMap(own);
	expect("the world of depth 8 is indexed with a table of its own",
		GetPixDepth(opm) == 8 && (*opm)->pixelType == 0 && (*opm)->pmTable != table && (*(*opm)->pmTable)->ctSize == 255);
	// a color is stored as the nearest entry of the destination's table
	CGrafPtr savedPort; GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(own, NULL);
	RGBColor blue = {0, 0, 0xFFFF};
	RGBForeColor(&blue);
	PaintRect(&bounds);
	RGBColor got;
	GetCPixel(3, 3, &got);
	expect("blue painted into the 8-bit world reads back blue", got.red == 0 && got.green == 0 && got.blue == 0xFFFF);
	PixMapHandle opm2 = GetGWorldPixMap(own);
	LockPixels(opm2);
	unsigned char index = (unsigned char) GetPixBaseAddr(opm2)[3 * GetPixRowBytes(opm2) + 3];
	UnlockPixels(opm2);
	SetGDevice(main);
	Index2Color(index, &c);
	expect("the stored pixel is an index into the 8-bit table", c.red == 0 && c.green == 0 && c.blue == 0xFFFF);
	SetGWorld(savedPort, savedDevice);

	// 4 bits and 2 bits: indexed, with the standard tables (Imaging With QuickDraw, "Color Tables"; the 4-color table has white, two grays
	// and black, which was observed on Mac OS X 10.14.4 with GetCTable(2))
	expect("SetDepth 4", SetDepth(main, 4, 1, 1) == noErr);
	pm = (*main)->gdPMap;
	expect("the pixel map is 4 bits, indexed, one component", depthOf(main) == 4 && (*pm)->pixelType == 0 && (*pm)->cmpCount == 1 && (*pm)->cmpSize == 4);
	expect("the device is a clut device at 4 bits", (*main)->gdType == 0);
	table = (*pm)->pmTable;
	expect("the table has 16 entries", table && *table && (*table)->ctSize == 15);
	Index2Color(0, &c);
	expect("index 0 is white in the 4-bit table", c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF);
	Index2Color(1, &c);
	expect("index 1 is the standard yellow", c.red == 0xFC00 && c.green == 0xF37D && c.blue == 0x052F);
	Index2Color(15, &c);
	expect("index 15 is black in the 4-bit table", c.red == 0 && c.green == 0 && c.blue == 0);
	expect("a row of the 4-bit pixel map has half a byte for each pixel",
		((*pm)->rowBytes & 0x3FFF) >= ((*pm)->bounds.right - (*pm)->bounds.left) / 2 &&
		((*pm)->rowBytes & 0x3FFF) < ((*pm)->bounds.right - (*pm)->bounds.left));
	expect("HasDepth 4 and 2 hold at 4 bits", HasDepth(main, 4, 0, 0) == 4 && HasDepth(main, 2, 0, 0) == 2);
	expect("SetDepth 2", SetDepth(main, 2, 0, 0) == noErr);
	pm = (*main)->gdPMap;
	expect("the pixel map is 2 bits, indexed", depthOf(main) == 2 && (*pm)->pixelType == 0 && (*pm)->cmpSize == 2 && (*main)->gdType == 0);
	table = (*pm)->pmTable;
	expect("the table has 4 entries", table && *table && (*table)->ctSize == 3);
	Index2Color(1, &c);
	expect("index 1 is a light gray", c.red == 0xACAC && c.green == 0xACAC && c.blue == 0xACAC);
	Index2Color(2, &c);
	expect("index 2 is a dark gray", c.red == 0x5555 && c.green == 0x5555 && c.blue == 0x5555);
	Index2Color(3, &c);
	expect("index 3 is black in the 2-bit table", c.red == 0 && c.green == 0 && c.blue == 0);
	expect("SetDepth 5 changes nothing", SetDepth(main, 5, 0, 0) == noErr && depthOf(main) == 2);
	SetDepth(main, 16, 0, 0);

	// 16 bits and back to 32
	expect("SetDepth 16", SetDepth(main, 16, 0, 0) == noErr);
	expect("16 bits direct, three 5-bit components", depthOf(main) == 16 && (*main)->gdType == 2 && (*(*main)->gdPMap)->cmpSize == 5 && (*(*main)->gdPMap)->pixelType == 16);
	expect("SetDepth 7 changes nothing", SetDepth(main, 7, 0, 0) == noErr && depthOf(main) == 16);
	expect("SetDepth 32", SetDepth(main, 32, 0, 0) == noErr);
	expect("32 bits direct again", depthOf(main) == 32 && (*main)->gdType == 2 && (*(*main)->gdPMap)->pixelType == 16 && (*(*main)->gdPMap)->cmpSize == 8);
	GWorldPtr back = NULL;
	expect("a world of depth 0 is 32 bits again", NewGWorld(&back, 0, &bounds, NULL, NULL, 0) == noErr && GetPixDepth(GetGWorldPixMap(back)) == 32);
	// SetEntries on a direct screen is an error, as before
	SetEntries(0, 0, &entry);
	expect("SetEntries on the 32-bit screen is cDevErr", QDError() == cDevErr);

	// the device of an offscreen world is not a screen
	expect("a world's device cannot be set", SetDepth(GetGWorldDevice(own), 32, 0, 0) == kDMNotFoundErr);
	DisposeGWorld(display);
	DisposeGWorld(own);
	DisposeGWorld(back);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
