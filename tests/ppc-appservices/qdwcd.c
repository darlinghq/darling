/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A world of the depth of the main screen (NewGWorld with depth 0), copied to a window whose local origin is not 0, 0
 * with CopyBits: the window has the pixels the world has. Contract: Inside Macintosh: Imaging With QuickDraw, "NewGWorld" (a depth of 0
 * is that of the deepest device the rectangle touches), "SetOrigin" and "CopyBits". Built for ppc as ppc_qdwcd (build-qdwcd.sh);
 * prints a line for each failed check and PASS at the end.
 */
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__

int main(void)
{
	printf("SKIP: the port API is 32-bit only\n");
	return 0;
}

#else

// not an Apple API: the Window Manager gives the window port of a classic program the record of a GrafPort (portBits at offset 2)
void _QDPortUseGrafPortLayout(CGrafPtr port);

static int failures = 0;

static void expect_that(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static unsigned pixel_value(PixMapHandle pm, int x, int y)
{
	unsigned char* row = (unsigned char*) GetPixBaseAddr(pm) + (long) y * (GetPixRowBytes(pm) & 0x3FFF);
	int depth = GetPixDepth(pm);

	switch (depth) {
		case 1: case 2: case 4: {
			int bit = x * depth;
			return (row[bit >> 3] >> (8 - depth - (bit & 7))) & ((1u << depth) - 1);
		}
		case 8: return row[x];
		case 16: return (unsigned) (row[x * 2] << 8 | row[x * 2 + 1]);
		default: return (unsigned) (row[x * 4] << 24 | row[x * 4 + 1] << 16 | row[x * 4 + 2] << 8 | row[x * 4 + 3]);
	}
}

static void one_window(void)
{
	Rect bounds = { 0, 0, 32, 32 }, square_a = { 0, 0, 16, 16 }, square_b = { 16, 16, 32, 32 };
	Rect wrect = { 100, 100, 300, 300 }, dst = { 10, -45, 42, -13 };
	RGBColor red = { 0xFFFF, 0, 0 }, blue = { 0, 0, 0xFFFF };
	GWorldPtr world = NULL;
	GrafPtr port;
	GDHandle device;
	short depth;
	WindowRef window;
	PixMapHandle wpm, gpm;
	CGrafPtr wport;
	char what[120];
	int x, y, way;

	GetGWorld((CGrafPtr*) &port, &device);
	expect_that("NewGWorld with depth 0", NewGWorld(&world, 0, &bounds, NULL, NULL, 0) == noErr);
	if (!world)
		return;
	gpm = GetGWorldPixMap(world);
	depth = GetPixDepth(gpm); // (the depth of the main screen)
	SetGWorld(world, NULL);
	RGBBackColor(&(RGBColor){ 0xFFFF, 0xFFFF, 0xFFFF });
	EraseRect(&bounds);
	RGBForeColor(&red);
	PaintRect(&square_a);
	RGBForeColor(&blue);
	PaintRect(&square_b);
	SetGWorld((CGrafPtr) port, device);

	window = NewCWindow(NULL, &wrect, "\p", true, plainDBox, (WindowRef) -1, false, 0);
	expect_that("NewCWindow", window != NULL);
	if (!window)
		return;
	wport = GetWindowPort(window);
	SetPort(wport);
	SetOrigin(-64, -90); // (the local coordinates of the window's top left are not 0, 0)
	wpm = GetPortPixMap(wport);
	LockPixels(gpm);
	for (way = 0; way < 3; way++) {
		const BitMap* destination = way == 0 ? (const BitMap*) *wpm : (const BitMap*) ((char*) wport + 2);

		if (way == 2)
			_QDPortUseGrafPortLayout(wport);

		EraseRect(&dst);
		CopyBits((const BitMap*) *gpm, destination, &bounds, &dst, srcCopy, NULL);
		for (y = 0; y < 32; y += 4)
			for (x = 0; x < 32; x += 4) {
				Rect pr;

				GetPixBounds(wpm, &pr);
				// the window's pixels at the copy's place, in the port's local coordinates
				snprintf(what, sizeof what, "%d-bit screen, destination named %s: the window has the world's pixel at %d, %d", depth,
					way == 0 ? "by the port's pixel map" : way == 1 ? "by the portPixMap at offset 2 of the record" : "by the portBits at offset 2 of a GrafPort record", x, y);
				expect_that(what, pixel_value(wpm, dst.left - pr.left + x, dst.top - pr.top + y) == pixel_value(gpm, x, y));
			}
	}
	UnlockPixels(gpm);
	DisposeWindow(window);
	DisposeGWorld(world);
}

int main(void)
{
	one_window();
	if (failures) {
		printf("%d FAILED\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
