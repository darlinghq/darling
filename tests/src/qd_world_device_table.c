// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): the graphics device of an indexed offscreen world describes the pixels of the world,
// so its color table is the table of the world's pixel map: Index2Color and Color2Index on the device give the colors that
// the pixels have, and SetEntries on the device changes the colors that the pixels show, in the world and in a copy of it.
// Contract: Inside Macintosh: Imaging With QuickDraw, chapter 7 (GetGWorldDevice: the device of an offscreen graphics world;
// its pixel map is the world's) and chapter 5 (Index2Color, SetEntries).
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_world_device_table.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_world_device_table (no 64-bit API)\n"); return 0; }
#else

static int is(const RGBColor *got, unsigned short r, unsigned short g, unsigned short b)
{
	return got->red == r && got->green == g && got->blue == b;
}

static void test_device_shares_the_table(void)
{
	GWorldPtr w = NULL, copy = NULL;
	Rect r = { 0, 0, 4, 8 };
	CGrafPtr port; GDHandle dev;
	RGBColor c;

	CHECK(NewGWorld(&w, 8, &r, NULL, NULL, 0) == noErr && w);
	CHECK(NewGWorld(&copy, 32, &r, NULL, NULL, 0) == noErr && copy);
	LockPixels(GetGWorldPixMap(w));
	LockPixels(GetGWorldPixMap(copy));
	GDHandle wd = GetGWorldDevice(w);
	CHECK(wd != NULL);
	GetGWorld(&port, &dev);
	SetGWorld(w, NULL);
	CHECK(GetGDevice() == wd);

	// The standard 256-color table: white first, the colors of the cube, black last
	Index2Color(0, &c);
	CHECK(is(&c, 0xFFFF, 0xFFFF, 0xFFFF));
	Index2Color(24, &c);
	CHECK(is(&c, 0xFFFF, 0x3333, 0xFFFF));
	Index2Color(255, &c);
	CHECK(is(&c, 0, 0, 0));
	RGBColor red = { 0xFFFF, 0, 0 };
	CHECK(Color2Index(&red) == 35);

	// New colors for entries 0 and 1 show in the pixels of the world
	ColorSpec spec[2] = { { 0, { 0xFFFF, 0, 0 } }, { 0, { 0, 0, 0xFFFF } } };
	SetEntries(0, 1, spec);
	CHECK(QDError() == noErr);
	Index2Color(0, &c);
	CHECK(is(&c, 0xFFFF, 0, 0));
	Index2Color(1, &c);
	CHECK(is(&c, 0, 0, 0xFFFF));
	PixMapHandle pm = GetGWorldPixMap(w);
	CTabHandle table = (*pm)->pmTable;
	CHECK(table && (*table)->ctTable[0].rgb.red == 0xFFFF && (*table)->ctTable[0].rgb.green == 0);

	// Pixel bytes written by the program: index 0 on the left half, index 1 on the right
	unsigned char *base = (unsigned char *) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 8; x++)
			base[y * rb + x] = x < 4 ? 0 : 1;
	GetCPixel(1, 1, &c);
	CHECK(is(&c, 0xFFFF, 0, 0));
	GetCPixel(6, 1, &c);
	CHECK(is(&c, 0, 0, 0xFFFF));

	// A copy of the world to a direct world gets the colors of the new entries
	SetGWorld(copy, NULL);
	CopyBits((const BitMap *) *GetGWorldPixMap(w), GetPortBitMapForCopyBits(copy), &r, &r, srcCopy, NULL);
	GetCPixel(1, 1, &c);
	CHECK(is(&c, 0xFFFF, 0, 0));
	GetCPixel(6, 1, &c);
	CHECK(is(&c, 0, 0, 0xFFFF));

	SetGWorld(port, dev);
	DisposeGWorld(w);
	DisposeGWorld(copy);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	test_device_shares_the_table();
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
#endif
