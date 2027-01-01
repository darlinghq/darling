// Copyright (C) 2026 Lubos Dolezel
//
// DrawPicture of an extended version 2 picture (OpenCPicture, Inside Macintosh: Imaging With QuickDraw, "Pictures"), 32-bit
// only. The drawing operations of such a picture are in the coordinates of the optimal source rectangle of its header, and its
// picFrame is that rectangle at 72 dpi. The source rectangle has to fill the destination rectangle.
// Covers a quirk (black box, Mac OS X 10.14.4): picFrame plays no part, not even when the application has changed it.
#include <QD/QD.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw pictures: 32-bit only)\n");
	return 0;
}
#else

#define WIDTH 200
#define HEIGHT 150

static int failures;
static GWorldPtr world;

// The extent of the black pixels.
static Rect black(void)
{
	PixMapHandle pixels = GetGWorldPixMap(world);
	const unsigned char *base = (const unsigned char *) GetPixBaseAddr(pixels);
	long rowBytes = GetPixRowBytes(pixels);
	Rect found = {HEIGHT, WIDTH, 0, 0};
	for (int y = 0; y < HEIGHT; y++) {
		for (int x = 0; x < WIDTH; x++) {
			const unsigned char *p = base + y * rowBytes + x * 4;
			if (p[1] || p[2] || p[3])
				continue;
			if (x < found.left) found.left = x;
			if (y < found.top) found.top = y;
			if (x + 1 > found.right) found.right = x + 1;
			if (y + 1 > found.bottom) found.bottom = y + 1;
		}
	}
	return found;
}

static void check(PicHandle picture, const Rect *dst, int right, int bottom, const char *what)
{
	Rect all = {0, 0, HEIGHT, WIDTH};
	EraseRect(&all);
	DrawPicture(picture, dst);
	Rect r = black();
	if (r.left != 0 || r.top != 0 || r.right != right || r.bottom < bottom || r.bottom > bottom + 1) {
		printf("FAIL %s: black (%d,%d)-(%d,%d), wanted (0,0)-(%d,%d)\n", what, r.left, r.top, r.right, r.bottom, right, bottom);
		failures++;
	}
}

static short big(short value)
{
	return (short) CFSwapInt16HostToBig((unsigned short) value);
}

int main(void)
{
	Rect all = {0, 0, HEIGHT, WIDTH}, quarter = {0, 0, HEIGHT / 2, WIDTH / 2}, half = {0, 0, HEIGHT / 2, WIDTH / 2};
	if (NewGWorld(&world, 32, &all, NULL, NULL, 0) != noErr) {
		printf("FAIL: NewGWorld\n");
		return 1;
	}
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	EraseRect(&all);

	OpenCPicParams params;
	memset(&params, 0, sizeof(params));
	params.srcRect = all;
	params.hRes = params.vRes = 144 << 16;
	params.version = -2;
	PicHandle picture = OpenCPicture(&params);
	PaintRect(&quarter);
	ClosePicture();

	// The frame is the source rectangle at 72 dpi.
	Rect frame = (*picture)->picFrame;
	if (big(frame.right) != WIDTH / 2 || big(frame.bottom) != HEIGHT / 2) {
		printf("FAIL: picFrame %d x %d\n", big(frame.right), big(frame.bottom));
		failures++;
	}
	check(picture, &all, WIDTH / 2, HEIGHT / 2, "at the picture's resolution");
	check(picture, &half, WIDTH / 4, HEIGHT / 4, "at 72 dpi");    // 37.5 rows
	Rect moved = {big(10), big(20), big(310), big(420)};
	(*picture)->picFrame = moved;
	check(picture, &all, WIDTH / 2, HEIGHT / 2, "with a changed picFrame");
	KillPicture(picture);

	printf("%s\n", failures ? "FAILED" : "PASSED");
	return failures != 0;
}
#endif
