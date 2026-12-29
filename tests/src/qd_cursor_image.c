// Copyright (C) 2026 Lubos Dolezel
//
// The image SetCursor() gives the window system: where the mask is set a set data bit is black and a clear one white,
// where it is clear the pixel is transparent, or black for a set data bit. The image is taken where QuickDraw makes the
// Core Graphics cursor. Prints PASS/FAIL lines; exits 1 on a failure.
#include <ApplicationServices/ApplicationServices.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static CGImageRef seen;
static IMP original;

static id keep(id self, SEL sel, CGImageRef image, CGSize size, CGPoint hotSpot)
{
	seen = CGImageRetain(image);
	return ((id (*)(id, SEL, CGImageRef, CGSize, CGPoint)) original)(self, sel, image, size, hotSpot);
}

int main(void)
{
	{
		Method method = class_getInstanceMethod(objc_getClass("CGSCursor"), sel_registerName("_initWithImage:logicalSize:hotSpot:"));
		if (!method) {
			printf("SKIP no hook into the cursor of Core Graphics\n");
			return 77;
		}
		original = method_setImplementation(method, (IMP) keep);
		Cursor cursor;
		memset(&cursor, 0, sizeof(cursor));
		// row 0: black, white, transparent, inverted (shown black)
		cursor.data[0] = (short) 0x9000;
		cursor.mask[0] = (short) 0xC000;
		SetCursor(&cursor);
		if (!seen) {
			printf("FAIL SetCursor made no cursor image\n");
			return 1;
		}
		unsigned char pixels[16 * 16 * 4] = {0};
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(pixels, 16, 16, 8, 16 * 4, space, kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
		CGContextDrawImage(context, CGRectMake(0, 0, 16, 16), seen);
		static const struct { const char *what; unsigned char rgba[4]; } expected[] = {
			{ "data and mask set: black", { 0, 0, 0, 255 } },
			{ "mask set: white", { 255, 255, 255, 255 } },
			{ "neither: transparent", { 0, 0, 0, 0 } },
			{ "data set, mask clear: black", { 0, 0, 0, 255 } },
		};
		int failures = 0;
		for (int i = 0; i < 4; i++) {
			const unsigned char *p = pixels + 4 * i;
			int ok = memcmp(p, expected[i].rgba, 4) == 0;
			printf("%s %s (%d %d %d %d)\n", ok ? "PASS" : "FAIL", expected[i].what, p[0], p[1], p[2], p[3]);
			failures += !ok;
		}
		return failures != 0;
	}
}
