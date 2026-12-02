// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): SeedCFill and CalcCMask with a 32-bit source image (a blue ring on white with a
// red dot inside) and a one-bit destination mask. The expected masks were observed on macOS 10.14.4 (i386); the
// behaviors that differ from or go beyond the documentation are marked QUIRK in the QD sources. Reference: Inside
// Macintosh: Imaging With QuickDraw ("Calculating Masks"); QuickDraw Reference (Carbon).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_seed_color_fill (no 64-bit API)\n");
	return 0;
}
#else

typedef Boolean (*TProc)(RGBColor *, long *); /* only NULL is passed: what a search procedure does was not pinned */
void SeedCFill_(const BitMap *, const BitMap *, const Rect *, const Rect *, short, short, TProc, long) __asm("_SeedCFill");
void CalcCMask_(const BitMap *, const BitMap *, const Rect *, const Rect *, const RGBColor *, TProc, long) __asm("_CalcCMask");

static int g_failures;

static void rows(int line, const char *what, const unsigned char *b, int rowBytes, int h, const char *const *want)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < rowBytes * 8; x++) {
			char c = (b[y * rowBytes + x / 8] >> (7 - x % 8)) & 1 ? '#' : '.';
			if (c != want[y][x]) {
				printf("FAIL line %d: %s: pixel %d,%d is %c, expected %c\n", line, what, x, y, c, want[y][x]);
				g_failures++;
				return;
			}
		}
}

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr g; Rect r = {0, 0, 6, 8};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); return 2; }
	LockPixels(GetGWorldPixMap(g));
	unsigned char *b = (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g));
	long rbytes = GetPixRowBytes(GetGWorldPixMap(g));
	for (int y = 0; y < 6; y++)
		for (int x = 0; x < 8; x++) { unsigned char *p = b + y * rbytes + x * 4; p[0] = p[1] = p[2] = p[3] = 0xff; }
#define PX(x, y, R, G, B) do { unsigned char *p = b + (y) * rbytes + (x) * 4; p[1] = R; p[2] = G; p[3] = B; } while (0)
	for (int x = 1; x <= 6; x++) { PX(x, 1, 0, 0, 255); PX(x, 4, 0, 0, 255); }
	for (int y = 1; y <= 4; y++) { PX(1, y, 0, 0, 255); PX(6, y, 0, 0, 255); }
	PX(3, 2, 255, 0, 0);
	const BitMap *src = GetPortBitMapForCopyBits(g);
	unsigned char m[16];
	BitMap dm; dm.baseAddr = (Ptr) m; dm.rowBytes = 2; dm.bounds = r;

	// QUIRK: without a search procedure SeedCFill marks only the seed pixel
	{ static const char *const w[6] = { "................", "................", "....#...........", "................", "................", "................" };
	  memset(m, 0xAA, sizeof m); SeedCFill_(src, &dm, &r, &r, 4, 2, NULL, 0); rows(__LINE__, "seed in the white interior", m, 2, 6, w); }
	{ static const char *const w[6] = { "#...............", "................", "................", "................", "................", "................" };
	  memset(m, 0xAA, sizeof m); SeedCFill_(src, &dm, &r, &r, 0, 0, NULL, 0); rows(__LINE__, "seed in the white outside", m, 2, 6, w); }
	{ static const char *const w[6] = { "................", ".#..............", "................", "................", "................", "................" };
	  memset(m, 0xAA, sizeof m); SeedCFill_(src, &dm, &r, &r, 1, 1, NULL, 12345); rows(__LINE__, "seed on the ring", m, 2, 6, w); }
	// CalcCMask: pixels of the seed color and the pixels it encloses; the bits beyond the rectangle are set
	{ static const char *const w[6] = { "################", "################", "################", "################", "################", "################" };
	  RGBColor white = {0xffff, 0xffff, 0xffff};
	  memset(m, 0xAA, sizeof m); CalcCMask_(src, &dm, &r, &r, &white, NULL, 0); rows(__LINE__, "seed color white (the edge is white)", m, 2, 6, w); }
	{ static const char *const w[6] = { "........########", ".######.########", ".######.########", ".######.########", ".######.########", "........########" };
	  RGBColor blue = {0, 0, 0xffff};
	  memset(m, 0xAA, sizeof m); CalcCMask_(src, &dm, &r, &r, &blue, NULL, 0); rows(__LINE__, "seed color blue (the ring and its inside)", m, 2, 6, w); }
	{ static const char *const w[6] = { "........########", "........########", "........########", "........########", "........########", "........########" };
	  RGBColor near_white = {0xfff0, 0xffff, 0xffff};
	  memset(m, 0xAA, sizeof m); CalcCMask_(src, &dm, &r, &r, &near_white, NULL, 0); rows(__LINE__, "a color that is not exact", m, 2, 6, w); }
	if (g_failures) { printf("FAIL qd_seed_color_fill: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_seed_color_fill\n");
	return 0;
}
#endif
