// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): the flags UpdateGWorld returns when it replaces an offscreen world for a new size or depth
// (QuickDraw Reference, UpdateGWorld and GWorldFlags). The values were observed black-box on macOS 10.14.4 i386; this test
// covers the QUIRK of UpdateGWorld in QDDrawing.c and passes there too.
//
// Build for i386 and run with `darling shell`.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_update_gworld_flags: QuickDraw is 32-bit only\n");
	return 0;
}
#else
static int failures;

#define CHECK(cond) do { if (cond) printf("PASS line %d\n", __LINE__); else { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

enum { kMap = 1L << 16, kDepth = 1L << 17, kRow = 1L << 19, kRealloc = 1L << 20, kClip = 1L << 28, kStretch = 1L << 29 };

// A red world of depth d0 and size w0 x w0 updated to depth d1 and size w1 x w1 with the flags: the flags returned, and whether its
// top left pixel is still red
static GWorldFlags update(short d0, short w0, short d1, short w1, GWorldFlags in, int *red)
{
	GWorldPtr w = NULL;
	Rect r;
	CGrafPtr savedPort;
	GDHandle savedDevice;
	RGBColor c = { 0xFFFF, 0, 0 };

	SetRect(&r, 0, 0, w0, w0);
	if (NewGWorld(&w, d0, &r, NULL, NULL, 0) != noErr || !w)
		return 1UL << 31;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(w, NULL);
	RGBForeColor(&c);
	PaintRect(&r);
	SetRect(&r, 0, 0, w1, w1);
	GWorldFlags f = UpdateGWorld(&w, d1, &r, NULL, NULL, in);
	SetGWorld(w, NULL);
	GetCPixel(0, 0, &c);
	SetGWorld(savedPort, savedDevice);
	*red = c.red > 0xF000 && c.green < 0x1000 && c.blue < 0x1000;
	DisposeGWorld(w);
	return f;
}

int main(void)
{
	int red;

	// a new size: clipPix when it was passed, stretchPix otherwise
	CHECK(update(32, 2, 32, 4, kClip, &red) == (kClip | kRealloc | kRow | kMap) && red);
	CHECK(update(32, 2, 32, 4, kStretch, &red) == (kStretch | kRealloc | kRow | kMap) && red);
	CHECK(update(32, 4, 32, 2, kClip, &red) == (kClip | kRealloc | kRow | kMap) && red);
	CHECK(update(32, 2, 32, 4, 0, &red) == (kStretch | kRealloc | kRow | kMap));
	CHECK(update(32, 4, 32, 2, 0, &red) == (kStretch | kRealloc | kRow | kMap));
	// newRowBytes also when the row bytes stay
	CHECK(update(32, 16, 32, 17, kClip, &red) == (kClip | kRealloc | kRow | kMap) && red);
	// between 8-bit pixel maps there is no mapPix
	CHECK(update(8, 2, 8, 40, 0, &red) == (kStretch | kRealloc | kRow));
	// a new depth at the same size: newDepth, and no pixel flag
	CHECK(update(8, 4, 32, 4, kClip, &red) == (kRealloc | kDepth | kRow | kMap) && red);
	CHECK(update(8, 4, 32, 4, 0, &red) == (kRealloc | kDepth | kRow | kMap));
	CHECK(update(32, 4, 8, 4, 0, &red) == (kRealloc | kDepth | kRow | kMap));
	// nothing to change in a world of 1, 8 or 16 bits given its own size and depth
	CHECK(update(8, 4, 8, 4, 0, &red) == 0 && red);
	CHECK(update(1, 4, 1, 4, kClip, &red) == 0);
	CHECK(update(16, 4, 16, 4, 0, &red) == 0 && red);
	// a 32-bit world given its own size and depth, or depth 0, is replaced: reallocPix and mapPix; clipPix keeps the pixels
	CHECK(update(32, 4, 32, 4, 0, &red) == (kRealloc | kMap));
	CHECK(update(32, 4, 32, 4, kClip, &red) == (kRealloc | kMap) && red);
	CHECK(update(32, 4, 0, 4, 0, &red) == (kRealloc | kMap));
	CHECK(update(32, 4, 0, 4, kClip, &red) == (kRealloc | kMap) && red);

	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
#endif
