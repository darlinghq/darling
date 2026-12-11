// Copyright (C) 2026 Lubos Dolezel
//
// A 1-bit screen for the programs of the era of direct screen access (the Macs of the 1980s and early 1990s had a 1-bit
// screen, and programs of that time read qd.screenBits and write its pixels). SetDepth(main device, 1) gives the main
// graphics device a 1-bit pixel map over the memory of the CoreGraphics display (CGDisplayBaseAddress), which is shown;
// qd.screenBits (GetQDGlobalsScreenBits) describes the same pixels as a BitMap. A row has a whole number of 16-bit words, the
// leftmost pixel is the high bit of a byte and a set bit is black (Inside Macintosh: Imaging With QuickDraw, "The BitMap
// Record", "Graphics Devices", "Color Tables" for the 1-bit table of a pixel map).
//
// Phases, each announced by a "PHASEn" line, after which the program keeps the display for three seconds so that
// qd_screen_1bit.sh photographs it:
//   PHASE1  a black block of 200 x 100 pixels in the middle of the screen, the rest white
//   PHASE2  columns that alternate black and white from the left edge of the block (the byte 0xAA is white, black, white ...,
//           so 0x55 is black first): the block holds 0x55 bytes
// A program of a later SDK prints "NEWSDK" and checks that the screen stays 32 bits with no base address.
// i386 and ppc only. Build for the old SDK:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_screen_1bit.c -framework ApplicationServices -framework CoreServices -Wl,-sdk_version,10.5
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

static void phase(int n)
{
	printf("PHASE%d\n", n);
	fflush(stdout);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3.0, false);
}

int main(void)
{
	GDHandle main_device = GetMainDevice();
	if (dyld_get_program_sdk_version() >= 0x000A0600) {
		printf("NEWSDK\n");
		BitMap bits;
		GetQDGlobalsScreenBits(&bits);
		expect("a later SDK sees no screen memory in qd.screenBits", bits.baseAddr == NULL);
		expect("a later SDK keeps the 32-bit main device", (*(*main_device)->gdPMap)->pixelSize == 32);
		printf(failures ? "FAIL qd_screen_1bit\n" : "PASS qd_screen_1bit\n");
		return failures != 0;
	}
	printf("OLDSDK\n");
	fflush(stdout);

	expect("the screen has the depth 1 (HasDepth)", HasDepth(main_device, 1, 0, 0) == 1);
	expect("SetDepth(1) succeeds", SetDepth(main_device, 1, 0, 0) == noErr);
	PixMapPtr pm = *(*main_device)->gdPMap;
	expect("the main device is 1 bit", pm->pixelSize == 1);
	expect("the main device is indexed with 1 component of 1 bit", pm->pixelType == 0 && pm->cmpCount == 1 && pm->cmpSize == 1);
	expect("the pixel map has a base address", pm->baseAddr != NULL);
	expect("the pixel map is of version 4 (32-bit addressing)", pm->pmVersion == 4);
	short width = pm->bounds.right - pm->bounds.left, height = pm->bounds.bottom - pm->bounds.top;
	short rowBytes = (short) (pm->rowBytes & 0x3FFF);
	expect("a row is a whole number of 16-bit words", rowBytes == (width + 15) / 16 * 2);
	CTabHandle table = pm->pmTable;
	expect("the table has two entries", table && *table && (*table)->ctSize == 1);

	BitMap bits;
	GetQDGlobalsScreenBits(&bits);
	expect("screenBits has the base address of the device", bits.baseAddr == pm->baseAddr);
	expect("screenBits has the row size of the device", bits.rowBytes == rowBytes);
	expect("screenBits has the bounds of the display", bits.bounds.top == 0 && bits.bounds.left == 0 &&
	       bits.bounds.right == width && bits.bounds.bottom == height);
	expect("CoreGraphics agrees on the address", CGDisplayBaseAddress(CGMainDisplayID()) == (void*) pm->baseAddr);
	expect("CoreGraphics agrees on the depth and the row size", CGDisplayBitsPerPixel(CGMainDisplayID()) == 1 &&
	       CGDisplayBytesPerRow(CGMainDisplayID()) == (size_t) rowBytes);

	// the block is in the middle of the screen, on a byte boundary
	int left = ((width - 200) / 2) & ~7, top = (height - 100) / 2;
	unsigned char* base = (unsigned char*) pm->baseAddr;
	memset(base, 0, (size_t) rowBytes * height);
	for (int y = top; y < top + 100; y++)
		memset(base + (size_t) y * rowBytes + left / 8, 0xFF, 25);
	if (failures)
		printf("FAIL qd_screen_1bit\n");
	phase(1);
	for (int y = top; y < top + 100; y++)
		memset(base + (size_t) y * rowBytes + left / 8, 0x55, 25);
	phase(2);
	printf("block %d %d\n", left, top);
	printf(failures ? "FAIL qd_screen_1bit\n" : "PASS qd_screen_1bit\n");
	return failures != 0;
}

#else
int main(void) { printf("PASS qd_screen_1bit (64-bit: skipped)\n"); return 0; }
#endif
