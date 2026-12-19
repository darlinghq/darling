// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): the Boolean source transfer modes of CopyBits between 32-bit worlds with the default colors
// combine the pixel values component by component (srcOr is an AND of the values, because white is all ones). The expected values
// were observed on Mac OS X 10.14.4 (i386); the behavior is marked QUIRK in the QD sources. Reference: Inside Macintosh: Imaging With
// QuickDraw (CopyBits, "Transfer Modes").
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_copybits_boolean_modes (no 64-bit API)\n");
	return 0;
}
#else

static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static long rowbytes(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)); }
static unsigned char *pixel(GWorldPtr g, int i) { return base(g) + (i / 4) * rowbytes(g) + (i % 4) * 4; }
static GWorldPtr mk(void)
{
	GWorldPtr g; Rect r = {0, 0, 4, 4};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); g_failures++; } } while (0)

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr src = mk(), dst = mk();
	CGrafPtr sp; GDHandle sd; GetGWorld(&sp, &sd);
	// source 20 40 80, destination 10 01 C2; results of the modes 1 to 7 (the red, green and blue bytes)
	static const unsigned char expected[8][3] = {
		{0x20, 0x40, 0x80}, {0x00, 0x00, 0x80}, {0xCF, 0xBE, 0xBD}, {0xDF, 0xBF, 0xFF},
		{0xDF, 0xBF, 0x7F}, {0x10, 0x01, 0x42}, {0x30, 0x41, 0x42}, {0x30, 0x41, 0xC2},
	};
	static const char *names[8] = {"srcCopy", "srcOr", "srcXor", "srcBic", "notSrcCopy", "notSrcOr", "notSrcXor", "notSrcBic"};
	Rect r = {0, 0, 4, 4};
	SetGWorld(dst, NULL);
	RGBColor black = {0, 0, 0}, white = {0xFFFF, 0xFFFF, 0xFFFF};
	RGBForeColor(&black); RGBBackColor(&white);
	for (int mode = 0; mode < 8; mode++) {
		for (int i = 0; i < 16; i++) {
			unsigned char *s = pixel(src, i), *d = pixel(dst, i);
			s[0] = 0xFF; s[1] = 0x20; s[2] = 0x40; s[3] = 0x80;
			d[0] = 0xFF; d[1] = 0x10; d[2] = 0x01; d[3] = 0xC2;
		}
		CopyBits(GetPortBitMapForCopyBits(src), GetPortBitMapForCopyBits(dst), &r, &r, (short) mode, NULL);
		CHECK(QDError() == noErr, "%s: error %d", names[mode], QDError());
		for (int i = 0; i < 16; i++) {
			unsigned char *d = pixel(dst, i);
			CHECK(d[1] == expected[mode][0] && d[2] == expected[mode][1] && d[3] == expected[mode][2],
			      "%s: pixel %d is %02x%02x%02x, expected %02x%02x%02x", names[mode], i, d[1], d[2], d[3],
			      expected[mode][0], expected[mode][1], expected[mode][2]);
		}
	}
	SetGWorld(sp, sd);
	printf(g_failures ? "FAIL qd_copybits_boolean_modes\n" : "PASS qd_copybits_boolean_modes\n");
	return g_failures != 0;
}
#endif
