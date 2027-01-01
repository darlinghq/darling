// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): CopyBits between two indexed pixel maps of the same depth that use the same color table
// copies the pixel values as they are. Where the table has entries of equal color, a copy that went through colors would
// give the first entry of that color instead, which is another pixel for a program that gives the entries different
// meanings later (palette changes). Reference: Inside Macintosh: Imaging With QuickDraw ("CopyBits", color table seeds);
// observed on macOS 10.14.4 (i386): the pixel value 2 of a table whose entries 1 and 2 are equal arrives as 2.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_copybits_same_table (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); g_failures++; } } while (0)

static GWorldPtr mk(CTabHandle table)
{
	GWorldPtr g;
	Rect r = {0, 0, 4, 4};
	if (NewGWorld(&g, 8, &r, table, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}
static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static long rowBytes(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)) & 0x3FFF; }

// The same at 2 and 4 bits per pixel: every pixel has the value 2, whose color entry 1 has too
static void narrowMaps(short depth)
{
	CTabHandle table = GetCTable(depth);
	CHECK(table != NULL);
	if (!table)
		return;
	(*table)->ctTable[2].rgb = (*table)->ctTable[1].rgb;
	Rect r = {0, 0, 4, 8};
	GWorldPtr src, dst;
	if (NewGWorld(&src, depth, &r, table, NULL, 0) != noErr || NewGWorld(&dst, depth, &r, table, NULL, 0) != noErr) {
		printf("FAIL: NewGWorld at %d bits\n", depth);
		exit(2);
	}
	LockPixels(GetGWorldPixMap(src));
	LockPixels(GetGWorldPixMap(dst));
	const unsigned char twos = depth == 4 ? 0x22 : 0xAA;
	const size_t row = (size_t) depth; // 8 pixels
	for (int y = 0; y < 4; y++) {
		memset(base(src) + y * rowBytes(src), twos, row);
		memset(base(dst) + y * rowBytes(dst), 0, row);
	}
	CGrafPtr port; GDHandle gd;
	GetGWorld(&port, &gd);
	SetGWorld(dst, NULL);
	CopyBits(GetPortBitMapForCopyBits(src), GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
	for (int y = 0; y < 4; y++)
		for (size_t x = 0; x < row; x++)
			CHECK(base(dst)[y * rowBytes(dst) + x] == twos);
	SetGWorld(port, gd);
	DisposeGWorld(src);
	DisposeGWorld(dst);
	DisposeCTable(table);
}

int main(void)
{
	setbuf(stdout, NULL);
	narrowMaps(2);
	narrowMaps(4);
	CTabHandle table = GetCTable(8);
	CHECK(table != NULL);
	if (!table)
		return 2;
	// entry 2 gets the color of entry 1
	(*table)->ctTable[2].rgb = (*table)->ctTable[1].rgb;
	GWorldPtr src = mk(table), dst = mk(table);
	memset(base(src), 2, (size_t) rowBytes(src) * 4);
	memset(base(dst), 0, (size_t) rowBytes(dst) * 4);
	// a few other values, to see that every pixel is copied
	base(src)[1] = 77;
	base(src)[rowBytes(src) + 3] = 200;
	CGrafPtr port; GDHandle gd;
	GetGWorld(&port, &gd);
	SetGWorld(dst, NULL);
	Rect r = {0, 0, 4, 4};
	CopyBits(GetPortBitMapForCopyBits(src), GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
	CHECK(base(dst)[0] == 2);
	CHECK(base(dst)[2] == 2);
	CHECK(base(dst)[rowBytes(dst) * 3 + 3] == 2);
	CHECK(base(dst)[1] == 77);
	CHECK(base(dst)[rowBytes(dst) + 3] == 200);
	SetGWorld(port, gd);
	DisposeGWorld(src);
	DisposeGWorld(dst);
	printf(g_failures ? "FAILED %d checks\n" : "PASS qd_copybits_same_table\n", g_failures);
	return g_failures != 0;
}
#endif
