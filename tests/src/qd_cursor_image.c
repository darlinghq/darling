// Copyright (C) 2026 Lubos Dolezel
//
// The image and hot spot that QuickDraw gives the window system for a cursor: set from memory (SetCursor), from a
// 'CURS' resource (GetCursor, SetCursor) and from a 'crsr' resource (GetCCursor, SetCCursor). Where the mask is set a
// pixel is the cursor's (black or white, or its color), where it is clear it is transparent, or black for a set data
// bit. The image is taken where QuickDraw makes the Core Graphics cursor. Run it in either byte order (i386 and
// PowerPC). Prints PASS/FAIL lines; exits 1 on a failure.
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static CGImageRef seen;
static CGPoint seenHotSpot;
static IMP original;
static int failures;

static id keep(id self, SEL sel, CGImageRef image, CGSize size, CGPoint hotSpot)
{
	seen = CGImageRetain(image);
	seenHotSpot = hotSpot;
	return ((id (*)(id, SEL, CGImageRef, CGSize, CGPoint)) original)(self, sel, image, size, hotSpot);
}

struct expected {
	int x, y;
	unsigned char rgba[4];
	const char *what;
};

static void check(const char *cursor, const struct expected *expected, int count, int h, int v)
{
	unsigned char pixels[16 * 16 * 4] = {0};
	if (!seen) {
		printf("FAIL %s: no cursor image\n", cursor);
		failures++;
		return;
	}
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 16, 16, 8, 16 * 4, space, kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(0, 0, 16, 16), seen);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	for (int i = 0; i < count; i++) {
		const unsigned char *p = pixels + 4 * (16 * expected[i].y + expected[i].x);
		int ok = memcmp(p, expected[i].rgba, 4) == 0;
		printf("%s %s: %s (%d %d %d %d)\n", ok ? "PASS" : "FAIL", cursor, expected[i].what, p[0], p[1], p[2], p[3]);
		failures += !ok;
	}
	int ok = seenHotSpot.x == h && seenHotSpot.y == v;
	printf("%s %s: hot spot (%g %g)\n", ok ? "PASS" : "FAIL", cursor, seenHotSpot.x, seenHotSpot.y);
	failures += !ok;
	CGImageRelease(seen);
	seen = NULL;
}

// resources are big-endian
static void put16(unsigned char *p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void put32(unsigned char *p, unsigned long v) { put16(p, v >> 16); put16(p + 2, v & 0xFFFF); }

static void addResource(const void *bytes, long size, ResType type)
{
	Handle h = NULL;
	PtrToHand(bytes, &h, size);
	AddResource(h, type, 128, "\p");
}

// row 0: black, white, transparent, data without mask; the last pixel of the last row black
static const struct expected blackAndWhite[] = {
	{ 0, 0, { 0, 0, 0, 255 }, "data and mask: black" },
	{ 1, 0, { 255, 255, 255, 255 }, "mask: white" },
	{ 2, 0, { 0, 0, 0, 0 }, "neither: transparent" },
	{ 3, 0, { 0, 0, 0, 255 }, "data without mask: black" },
	{ 15, 15, { 0, 0, 0, 255 }, "last pixel" },
	{ 8, 15, { 0, 0, 0, 0 }, "its row's other half" },
};

int main(void)
{
	Method method = class_getInstanceMethod(objc_getClass("CGSCursor"), sel_registerName("_initWithImage:logicalSize:hotSpot:"));
	if (!method) {
		printf("SKIP no hook into the cursor of Core Graphics\n");
		return 77;
	}
	original = method_setImplementation(method, (IMP) keep);

	Cursor cursor;
	memset(&cursor, 0, sizeof(cursor));
	cursor.data[0] = (short) 0x9000;
	cursor.mask[0] = (short) 0xC000;
	cursor.data[15] = 1;
	cursor.mask[15] = 1;
	cursor.hotSpot.h = 3;
	cursor.hotSpot.v = 5;
	SetCursor(&cursor);
	check("SetCursor", blackAndWhite, 6, 3, 5);

	char dir[] = "/tmp/qd_cursor.XXXXXX";
	FSRef dirRef, ref;
	UniChar name = 'r';
	ResFileRefNum file = -1;
	if (!mkdtemp(dir) || FSPathMakeRef((const UInt8 *) dir, &dirRef, NULL) != noErr
		|| FSCreateResourceFile(&dirRef, 1, &name, kFSCatInfoNone, NULL, 0, NULL, &ref, NULL) != noErr
		|| FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &file) != noErr) {
		printf("FAIL cannot make a resource file\n");
		return 1;
	}

	unsigned char curs[68] = {0};
	put16(curs, 0x9000);
	put16(curs + 32, 0xC000);
	put16(curs + 30, 1);
	put16(curs + 62, 1);
	put16(curs + 64, 7);   // v
	put16(curs + 66, 2);   // h
	addResource(curs, sizeof(curs), 'CURS');
	CursHandle fromResource = GetCursor(128);
	if (fromResource)
		SetCursor(*fromResource);
	check("'CURS'", blackAndWhite, 6, 2, 7);

	// a CCrsr of 96 bytes, its pixel map of 50, a color table of 4 entries and 16 rows of 4-bit pixels
	unsigned char crsr[96 + 50 + 8 + 4 * 8 + 16 * 8] = {0};
	unsigned char *map = crsr + 96, *table = map + 50, *pixels = table + 8 + 4 * 8;
	put16(crsr, 0x8001);
	put32(crsr + 2, map - crsr);
	put32(crsr + 6, pixels - crsr);
	put16(crsr + 20 + 0, 0x0800);   // data: pixel 4, without mask
	put16(crsr + 52 + 0, 0xF000);   // mask: pixels 0 to 3
	put16(crsr + 52 + 30, 0x0001);
	put16(crsr + 84, 9);    // v
	put16(crsr + 86, 4);    // h
	put16(map + 4, 0x8000 | 8);
	put16(map + 10, 16);
	put16(map + 12, 16);
	put16(map + 32, 4);     // bits per pixel
	put16(map + 34, 1);
	put16(map + 36, 4);
	put32(map + 42, table - crsr);
	put16(table + 6, 3);
	static const unsigned short colors[4][3] = {{0xFFFF, 0, 0}, {0, 0xFFFF, 0}, {0, 0, 0xFFFF}, {0xFFFF, 0xFFFF, 0xFFFF}};
	for (int i = 0; i < 4; i++) {
		put16(table + 8 + 8 * i, i);
		for (int c = 0; c < 3; c++)
			put16(table + 8 + 8 * i + 2 + 2 * c, colors[i][c]);
	}
	pixels[0] = 0x01;
	pixels[1] = 0x23;
	pixels[15 * 8 + 7] = 0x02;   // the last pixel: blue
	addResource(crsr, sizeof(crsr), 'crsr');
	static const struct expected color[] = {
		{ 0, 0, { 255, 0, 0, 255 }, "red" },
		{ 1, 0, { 0, 255, 0, 255 }, "green" },
		{ 2, 0, { 0, 0, 255, 255 }, "blue" },
		{ 3, 0, { 255, 255, 255, 255 }, "white" },
		{ 4, 0, { 0, 0, 0, 255 }, "data without mask: black" },
		{ 5, 0, { 0, 0, 0, 0 }, "neither: transparent" },
		{ 15, 15, { 0, 0, 255, 255 }, "last pixel" },
	};
	CCrsrHandle colored = GetCCursor(128);
	if (colored)
		SetCCursor(colored);
	check("'crsr'", color, 7, 4, 9);

	CloseResFile(file);
	return failures != 0;
}
