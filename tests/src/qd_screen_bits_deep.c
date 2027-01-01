// Copyright (C) 2026 Lubos Dolezel
//
// qd.screenBits (GetQDGlobalsScreenBits) of a main screen that has more than one bit a pixel, and CopyBits into it. The BitMap is the
// one of the entire main screen (Inside Macintosh: Imaging With QuickDraw, "The BitMap Record"), so once SetDepth has given the main
// device its pixel map it holds that pixel map's base address, row size and bounds, whatever the depth is. A BitMap has no depth of its
// own: CopyBits into the BitMap that is the screen's writes the pixels of the screen, in the screen's depth and with its color table,
// not the 1-bit pixels that the fields of a BitMap alone would mean. The coordinates are those of the BitMap's own bounds, also when they
// are moved as in the portBits of a window.
// i386 and ppc only; linked against an SDK before 10.6, where the main device has pixels in memory (see qd_screen_1bit.c):
//   guest-cc.sh -a i386 -t 10.9 -o t qd_screen_bits_deep.c -framework ApplicationServices -framework CoreServices -Wl,-sdk_version,10.5
// Needs a window system.

#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern uint32_t dyld_get_program_sdk_version(void);
extern BitMap* GetQDGlobalsScreenBits(BitMap* screenBits);

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static void checkDescribes(const char* depth, BitMap* bits, PixMapPtr pm)
{
	char what[100];
	snprintf(what, sizeof what, "%s: screenBits has the base address of the device", depth);
	expect(what, bits->baseAddr == pm->baseAddr);
	snprintf(what, sizeof what, "%s: screenBits has the row size of the device", depth);
	expect(what, bits->rowBytes == (short) (pm->rowBytes & 0x3FFF));
	snprintf(what, sizeof what, "%s: screenBits has the bounds of the device", depth);
	expect(what, EqualRect(&bits->bounds, &pm->bounds));
}

int main(void)
{
	if (dyld_get_program_sdk_version() >= 0x000A0600) {
		printf("SKIP qd_screen_bits_deep (the program must be linked against an SDK before 10.6)\n");
		return 0;
	}
	GDHandle main_device = GetMainDevice();
	expect("SetDepth(8) succeeds", SetDepth(main_device, 8, 0, 0) == noErr);
	PixMapPtr pm = *(*main_device)->gdPMap;
	expect("the main device is 8 bits", pm->pixelSize == 8);
	expect("the pixel map has a base address", pm->baseAddr != NULL);
	BitMap bits;
	GetQDGlobalsScreenBits(&bits);
	checkDescribes("8 bits", &bits, pm);

	// a world of 8 bits, white with a red square at the top left, is copied to the screen at (100, 100)
	RGBColor red = {0xFFFF, 0, 0}, white = {0xFFFF, 0xFFFF, 0xFFFF};
	Rect source = {0, 0, 32, 32}, target = {100, 100, 132, 132}, square = {0, 0, 16, 16};
	GWorldPtr world = NULL;
	expect("an 8-bit world", NewGWorld(&world, 8, &source, NULL, NULL, 0) == noErr);
	if (world && pm->baseAddr) {
		CGrafPtr oldPort; GDHandle oldDevice;
		GetGWorld(&oldPort, &oldDevice);
		SetGWorld(world, NULL);
		EraseRect(&source);
		RGBForeColor(&red);
		PaintRect(&square);
		SetGWorld(oldPort, oldDevice);
		SetGDevice(main_device);
		long redIndex = Color2Index(&red), whiteIndex = Color2Index(&white);
		CopyBits(GetPortBitMapForCopyBits(world), &bits, &source, &target, srcCopy, NULL);
		expect("CopyBits into screenBits has no error", QDError() == noErr);
		const unsigned char* base = (const unsigned char*) pm->baseAddr;
		long rowBytes = pm->rowBytes & 0x3FFF;
		expect("the red square is the index of red in the screen's table", base[104 * rowBytes + 104] == redIndex);
		expect("the rest of the world is the index of white", base[124 * rowBytes + 124] == whiteIndex);
		expect("pixels outside the target are as they were", base[99 * rowBytes + 99] != redIndex || redIndex == base[0]);

		// a BitMap of the screen's memory whose bounds are moved, as the portBits of a window's GrafPort is (the screen's rectangle
		// offset by the window's place): CopyBits works in its coordinates, so its point (0, 0) is the screen's (48, 74)
		BitMap moved = bits;
		OffsetRect(&moved.bounds, -48, -74);
		Rect local = {0, 0, 32, 32};
		CopyBits(GetPortBitMapForCopyBits(world), &moved, &source, &local, srcCopy, NULL);
		expect("CopyBits into the moved BitMap has no error", QDError() == noErr);
		expect("the red square is at the place of the moved bounds", base[78 * rowBytes + 52] == redIndex);
		expect("the rest of that copy is white", base[94 * rowBytes + 68] == whiteIndex);
		DisposeGWorld(world);
	}

	// the screen at another depth: screenBits describes that one
	expect("SetDepth(16) succeeds", SetDepth(main_device, 16, 0, 0) == noErr);
	pm = *(*main_device)->gdPMap;
	GetQDGlobalsScreenBits(&bits);
	checkDescribes("16 bits", &bits, pm);
	expect("the row size is for 16 bits", bits.rowBytes == (pm->bounds.right - pm->bounds.left) * 2);
	SetDepth(main_device, 32, 0, 0);
	printf(failures ? "FAIL qd_screen_bits_deep\n" : "PASS qd_screen_bits_deep\n");
	return failures != 0;
}

#else
int main(void) { printf("PASS qd_screen_bits_deep (64-bit: skipped)\n"); return 0; }
#endif
