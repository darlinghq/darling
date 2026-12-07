// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): CopyBits between 32-bit offscreen worlds averages the source pixels when the
// destination rectangle is smaller than the source one (and takes the nearest pixel when it is larger). The expected
// pixels were observed on macOS 10.14.4 (i386); the behavior is marked QUIRK in the QD sources. Reference: Inside
// Macintosh: Imaging With QuickDraw ("CopyBits").
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_copybits_shrink (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static long rb(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)); }
static GWorldPtr mk(int w, int h)
{
	GWorldPtr g; Rect r = {0, 0, (short) h, (short) w};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}
static unsigned long px(GWorldPtr g, int x, int y)
{
	unsigned char *p = base(g) + y * rb(g) + x * 4;
	return (unsigned long) p[1] << 16 | (unsigned long) p[2] << 8 | p[3];
}
// rows of expected colors, w by h
static void check_px(int line, const char *what, GWorldPtr g, int w, int h, const unsigned long *want)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (px(g, x, y) != want[y * w + x]) {
				printf("FAIL line %d: %s: pixel %d,%d is %06lx, expected %06lx\n", line, what, x, y, px(g, x, y), want[y * w + x]);
				g_failures++;
				return;
			}
}

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr src = mk(8, 8), dst = mk(8, 8);
	// red grows with x (32 per pixel), green with y, blue alternates 40 and 200 in a checkerboard
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++) {
			unsigned char *p = base(src) + y * rb(src) + x * 4;
			p[0] = 255; p[1] = (unsigned char) (x * 32); p[2] = (unsigned char) (y * 32); p[3] = ((x + y) & 1) ? 200 : 40;
		}
	CGrafPtr sp; GDHandle sd; GetGWorld(&sp, &sd); SetGWorld(dst, NULL);
	Rect s8 = {0, 0, 8, 8}, d4 = {0, 0, 4, 4}, d2 = {0, 0, 2, 2}, d3 = {0, 0, 3, 3}, d84 = {0, 0, 4, 8};
	const BitMap *sb = GetPortBitMapForCopyBits(src), *db = GetPortBitMapForCopyBits(dst);
	{ static const unsigned long w[16] = { 0x101078,0x501078,0x901078,0xd01078, 0x105078,0x505078,0x905078,0xd05078, 0x109078,0x509078,0x909078,0xd09078, 0x10d078,0x50d078,0x90d078,0xd0d078 };
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s8, &d4, srcCopy, NULL); check_px(__LINE__, "8x8 to 4x4", dst, 4, 4, w);
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s8, &d4, ditherCopy, NULL); check_px(__LINE__, "8x8 to 4x4 ditherCopy", dst, 4, 4, w); }
	{ static const unsigned long w[4] = { 0x303078, 0xb03078, 0x30b078, 0xb0b078 };
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s8, &d2, srcCopy, NULL); check_px(__LINE__, "8x8 to 2x2", dst, 2, 2, w); }
	// the boxes of a shrink that does not divide: from round(x * 8 / 3) to round((x + 1) * 8 / 3)
	{ static const unsigned long w[9] = { 0x20206f,0x702078,0xc02081, 0x207078,0x707078,0xc07078, 0x20c081,0x70c078,0xc0c06f };
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s8, &d3, srcCopy, NULL); check_px(__LINE__, "8x8 to 3x3", dst, 3, 3, w); }
	// one axis at a time
	{ static const unsigned long w[32] = {
		0x001078,0x201078,0x401078,0x601078,0x801078,0xa01078,0xc01078,0xe01078, 0x005078,0x205078,0x405078,0x605078,0x805078,0xa05078,0xc05078,0xe05078,
		0x009078,0x209078,0x409078,0x609078,0x809078,0xa09078,0xc09078,0xe09078, 0x00d078,0x20d078,0x40d078,0x60d078,0x80d078,0xa0d078,0xc0d078,0xe0d078 };
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s8, &d84, srcCopy, NULL); check_px(__LINE__, "8x8 to 8x4", dst, 8, 4, w); }
	{ static const unsigned long w[16] = { 0x100078,0x500078,0x900078,0xd00078, 0x102078,0x502078,0x902078,0xd02078, 0x104078,0x504078,0x904078,0xd04078, 0x106078,0x506078,0x906078,0xd06078 };
	  Rect s48 = {0, 0, 4, 8};
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s48, &d4, srcCopy, NULL); check_px(__LINE__, "8x4 to 4x4", dst, 4, 4, w); }
	{ static const unsigned long w[16] = { 0x101078,0x401078,0x701078,0xa01078, 0x104078,0x404028,0x704078,0xa040c8, 0x107078,0x407078,0x707078,0xa07078, 0x10a078,0x40a0c8,0x70a078,0xa0a028 };
	  Rect s6 = {0, 0, 6, 6};
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s6, &d4, srcCopy, NULL); check_px(__LINE__, "6x6 to 4x4", dst, 4, 4, w); }
	// enlarging takes the nearest pixel
	{ static const unsigned long w[16] = { 0x000028,0x000028,0x2000c8,0x2000c8, 0x000028,0x000028,0x2000c8,0x2000c8, 0x0020c8,0x0020c8,0x202028,0x202028, 0x0020c8,0x0020c8,0x202028,0x202028 };
	  Rect s4 = {0, 0, 4, 4}, d8 = {0, 0, 8, 8};
	  memset(base(dst), 0, 8 * rb(dst)); CopyBits(sb, db, &s4, &d8, srcCopy, NULL); check_px(__LINE__, "4x4 to 8x8 (top left 4x4 of it)", dst, 4, 4, w); }
	SetGWorld(sp, sd);
	if (g_failures) { printf("FAIL qd_copybits_shrink: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_copybits_shrink\n");
	return 0;
}
#endif
