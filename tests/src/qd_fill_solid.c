// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw fills with a solid pattern (32-bit only): PaintRect, FillRect with the solid patterns and PenMode patCopy in ports of 8 and 32
// bits give the colors Imaging With QuickDraw describes (the foreground color where a pattern bit is set, the background where it is not),
// only where the clip region and the visible region allow, and leave the other pixels alone. The fills go by rows for rectangular regions
// and per pixel for others; both must agree. Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: QuickDraw's classic port is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <sys/time.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;
static Pattern gBlack, gWhite;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int is(int x, int y, unsigned r, unsigned g, unsigned b)
{
	RGBColor c;
	GetCPixel((short) x, (short) y, &c);
	return (c.red >> 8) == r && (c.green >> 8) == g && (c.blue >> 8) == b;
}

static void fills_in(short depth)
{
	GWorldPtr gw = NULL;
	Rect bounds = { 0, 0, 120, 200 };
	CGrafPtr savedPort;
	GDHandle savedDevice;
	RGBColor red = { 0xFFFF, 0, 0 }, blue = { 0, 0, 0xFFFF }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
	Rect r = { 10, 20, 100, 180 };

	CHECK(NewGWorld(&gw, depth, &bounds, NULL, NULL, 0) == noErr);
	if (!gw)
		return;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(gw, NULL);
	LockPixels(GetGWorldPixMap(gw));
	RGBBackColor(&white);
	EraseRect(&bounds);

	// foreground where the bit is set
	RGBForeColor(&red);
	PenPat(GetQDGlobalsBlack(&gBlack));
	PaintRect(&r);
	CHECK(is(20, 10, 255, 0, 0) && is(179, 99, 255, 0, 0) && is(100, 50, 255, 0, 0));
	CHECK(is(19, 10, 255, 255, 255) && is(180, 50, 255, 255, 255) && is(100, 9, 255, 255, 255) && is(100, 100, 255, 255, 255));

	// background where it is not (patCopy of the white pattern)
	RGBBackColor(&blue);
	FillRect(&r, GetQDGlobalsWhite(&gWhite));
	CHECK(is(20, 10, 0, 0, 255) && is(100, 50, 0, 0, 255) && is(179, 99, 0, 0, 255));
	CHECK(is(19, 10, 255, 255, 255) && is(180, 99, 255, 255, 255));

	// a clip rectangle limits the fill
	Rect clip = { 30, 40, 60, 90 };
	ClipRect(&clip);
	RGBForeColor(&red);
	PaintRect(&r);
	CHECK(is(40, 30, 255, 0, 0) && is(89, 59, 255, 0, 0));
	CHECK(is(39, 30, 0, 0, 255) && is(90, 59, 0, 0, 255) && is(60, 29, 0, 0, 255) && is(60, 60, 0, 0, 255));

	// a clip region of two rectangles (the per-pixel path) gives the same colors where it allows
	RgnHandle two = NewRgn(), part = NewRgn();
	Rect a = { 20, 30, 40, 50 }, b = { 60, 100, 80, 120 };
	RectRgn(two, &a);
	RectRgn(part, &b);
	UnionRgn(two, part, two);
	SetClip(two);
	RGBForeColor(&white);
	PaintRect(&r);
	CHECK(is(35, 25, 255, 255, 255) && is(110, 70, 255, 255, 255));
	CHECK(is(60, 45, 255, 0, 0)); // outside both rectangles: left as it was
	DisposeRgn(two);
	DisposeRgn(part);

	UnlockPixels(GetGWorldPixMap(gw));
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(gw);
}

// A fill of a large rectangle must not cost a pixel at a time: 12 million pixels take a few milliseconds by rows and over a second pixel by pixel
static void big_fill_is_fast(void)
{
	GWorldPtr gw = NULL;
	Rect bounds = { 0, 0, 3000, 4000 };
	CGrafPtr savedPort;
	GDHandle savedDevice;
	RGBColor red = { 0xFFFF, 0, 0 };

	CHECK(NewGWorld(&gw, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!gw)
		return;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(gw, NULL);
	LockPixels(GetGWorldPixMap(gw));
	RGBForeColor(&red);
	PenPat(GetQDGlobalsBlack(&gBlack));
	struct timeval t0, t1;
	gettimeofday(&t0, NULL);
	PaintRect(&bounds);
	gettimeofday(&t1, NULL);
	double ms = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_usec - t0.tv_usec) / 1000.0;
	CHECK(is(0, 0, 255, 0, 0) && is(3999, 2999, 255, 0, 0));
	printf("fill took %.1f ms\n", ms);
	CHECK(ms < 400);
	UnlockPixels(GetGWorldPixMap(gw));
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(gw);
}

int main(void)
{
	fills_in(32);
	fills_in(16);
	big_fill_is_fast();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
