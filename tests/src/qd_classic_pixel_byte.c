// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): the unused byte of the 32-bit pixels of the images that DrawPicture creates, for a classic
// application. Inside Macintosh Volume VI (17-5; quoted by Apple's technical Q&A "QuickDraw: No System 7 QuickDraw alpha channel
// support"): the 8 bits of a 32-bit pixel that are not part of any component are unused, and "Color QuickDraw sets them to 0 in any
// image it creates". The launcher of classic applications asks for that with _QDSetUnusedPixelByteZero; a Mac OS X program keeps the
// 0xFF that macOS shows (qd_alpha_byte.c). The fourth component of a picture with four components is the picture's own data and is
// kept either way. The images are the three-component DirectBitsRect and the QuickTime-compressed picture (CompressedQuickTime,
// here a PNG), which the classic applications' pictures are often made of.
// This is a Darling interface (the call does not exist on macOS). Build for i386.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_classic_pixel_byte (no 64-bit API)\n");
	return 0;
}
#else

extern void _QDSetUnusedPixelByteZero(Boolean on);

static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static GWorldPtr mk(int w, int h)
{
	GWorldPtr g; Rect r = {0, 0, (short) h, (short) w};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static unsigned char pict[512];
static int plen;
static void b8(unsigned v) { pict[plen++] = (unsigned char) v; }
static void b16(unsigned v) { b8(v >> 8); b8(v); }
static void b32(unsigned long v) { b16(v >> 16); b16(v & 0xffff); }

static Handle finish_picture(void)
{
	b16(0x00ff);
	if (plen & 1) b8(0);
	pict[0] = (unsigned char) (plen >> 8); pict[1] = (unsigned char) plen;
	Handle h = NewHandle(plen);
	memcpy(*h, pict, plen);
	return h;
}

static void picture_header(void)
{
	plen = 0;
	b16(0); b16(0); b16(0); b16(2); b16(4);          // size, frame (top left bottom right)
	b16(0x0011); b16(0x02ff);                          // version
	b16(0x0c00); b16(0xfffe); b16(0); b32(0x00480000); b32(0x00480000); b16(0); b16(0); b16(2); b16(4); b32(0);
	b16(0x0001); b16(10); b16(0); b16(0); b16(2); b16(4);   // clip region
}

// A 4 by 2 picture: a DirectBitsRect with packed 32-bit pixels of 3 components (red, green, blue planes) or 4 (alpha first)
static Handle make_direct_picture(int components)
{
	picture_header();
	b16(0x009a); b32(0x000000ff);
	b16(0x8000 | (4 * 4)); b16(0); b16(0); b16(2); b16(4);   // rowBytes (pixel map flag), bounds
	b16(0); b16(4); b32(0); b32(0x00480000); b32(0x00480000);  // pmVersion, packType, packSize, hRes, vRes
	b16(16); b16(32); b16(components); b16(8); b32(0); b32(0); b32(0);
	b16(0); b16(0); b16(2); b16(4); b16(0); b16(0); b16(2); b16(4);  // src, dst
	b16(0);                                            // srcCopy
	for (int y = 0; y < 2; y++) {
		b8(components * 4 + 1);                       // byte count of the row
		b8(components * 4 - 1);                       // a literal run
		if (components == 4) for (int x = 0; x < 4; x++) b8(x == 0 ? 0 : x == 1 ? 64 : x == 2 ? 128 : 255);   // alpha
		for (int x = 0; x < 4; x++) b8(10 * (x + 1));       // red
		for (int x = 0; x < 4; x++) b8(50 + y);             // green
		for (int x = 0; x < 4; x++) b8(200 - 10 * x);       // blue
	}
	return finish_picture();
}

// The same colors as a PNG of 4 by 2 pixels (the image has no alpha channel)
static const unsigned char png[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
	0x00, 0x02, 0x08, 0x02, 0x00, 0x00, 0x00, 0xf0, 0xca, 0xea, 0x34, 0x00, 0x00, 0x00, 0x23, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63,
	0xe0, 0x32, 0x3a, 0x21, 0x62, 0xb4, 0x4f, 0xce, 0x68, 0x8b, 0x86, 0xd1, 0x2a, 0x06, 0x2e, 0xe3, 0x13, 0x22, 0xc6, 0xfb, 0xe4, 0x8c,
	0xb7, 0x68, 0x18, 0xaf, 0x02, 0x00, 0x64, 0xd4, 0x08, 0x25, 0x27, 0x73, 0x3c, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44,
	0xae, 0x42, 0x60, 0x82
};

// A 4 by 2 picture with the PNG as a CompressedQuickTime image (opcode 0x8200: the size, a record of the version, the matrix, the
// matte size and rectangle, the mode, the source rectangle, the accuracy and the mask size, then the image description and the data)
static Handle make_quicktime_picture(void)
{
	const unsigned description = 86, record = 2 + 36 + 4 + 8 + 2 + 8 + 4 + 4 + description + (unsigned) sizeof png;
	picture_header();
	b16(0x8200); b32(record);
	b16(0);                                              // version
	b32(0x00010000); b32(0); b32(0); b32(0); b32(0x00010000); b32(0); b32(0); b32(0); b32(0x40000000);   // identity matrix
	b32(0); b16(0); b16(0); b16(0); b16(0);              // matte size and rectangle
	b16(0);                                              // srcCopy
	b16(0); b16(0); b16(2); b16(4);                      // source rectangle
	b32(0x200);                                          // accuracy
	b32(0);                                              // mask size
	b32(description); b32('png ');                       // image description: size, codec
	b32(0); b16(0); b16(1); b16(0); b16(0); b32(0); b32(0x200); b32(0x200); b16(4); b16(2); b32(0x00480000); b32(0x00480000);
	b32((unsigned long) sizeof png); b16(1);             // data size, frame count
	for (int i = 0; i < 32; i++) b8(0);                  // name
	b16(24); b16(0xffff);                                // depth, no color table
	for (unsigned i = 0; i < sizeof png; i++) b8(png[i]);
	return finish_picture();
}

static int g_failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); g_failures++; } } while (0)

static int near(int a, int b) { return a - b <= 4 && b - a <= 4; }

// Draws the picture into a 32-bit world that starts as 0x55 bytes and checks the unused byte of the pixels, whose colors are those
// of the pictures above; `alphas` gives the expected byte of each of the four pixels, or -1 for "any"
static void draw_and_check(GWorldPtr dst, Handle pic, const char *what, const int alphas[4])
{
	Rect all = {0, 0, 2, 4};
	const long rowBytes = GetPixRowBytes(GetGWorldPixMap(dst));
	memset(base(dst), 0x55, (size_t) rowBytes * 2);
	BackColor(whiteColor); ForeColor(blackColor);
	DrawPicture((PicHandle) pic, &all);
	CHECK(QDError() == noErr, "%s: error %d", what, QDError());
	for (int y = 0; y < 2; y++)
		for (int x = 0; x < 4; x++) {
			unsigned char *p = base(dst) + y * rowBytes + x * 4;
			CHECK(alphas[x] < 0 || p[0] == alphas[x], "%s: the unused byte of pixel %d,%d is %02x, expected %02x", what, x, y, p[0], alphas[x]);
			CHECK(near(p[1], 10 * (x + 1)) && near(p[2], 50 + y) && near(p[3], 200 - 10 * x),
			      "%s: pixel %d,%d is %02x%02x%02x%02x", what, x, y, p[0], p[1], p[2], p[3]);
		}
}

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr dst = mk(4, 2);
	CGrafPtr sp; GDHandle sd; GetGWorld(&sp, &sd);
	SetGWorld(dst, NULL);
	Handle three = make_direct_picture(3), four = make_direct_picture(4), quicktime = make_quicktime_picture();
	const int opaque[4] = {255, 255, 255, 255}, zero[4] = {0, 0, 0, 0}, planes[4] = {0, 64, 128, 255};

	// a Mac OS X program: 0xFF, as macOS gives
	draw_and_check(dst, three, "OS X, three components", opaque);
	draw_and_check(dst, quicktime, "OS X, QuickTime image", opaque);
	draw_and_check(dst, four, "OS X, four components", planes);

	// a classic application: Color QuickDraw leaves the unused byte 0, and the fourth component of a picture stays its own data
	_QDSetUnusedPixelByteZero(true);
	draw_and_check(dst, three, "classic, three components", zero);
	draw_and_check(dst, quicktime, "classic, QuickTime image", zero);
	draw_and_check(dst, four, "classic, four components", planes);
	_QDSetUnusedPixelByteZero(false);
	draw_and_check(dst, three, "OS X again, three components", opaque);

	KillPicture((PicHandle) three); KillPicture((PicHandle) four); KillPicture((PicHandle) quicktime);
	SetGWorld(sp, sd);
	printf(g_failures ? "FAIL qd_classic_pixel_byte\n" : "PASS qd_classic_pixel_byte\n");
	return g_failures != 0;
}
#endif
