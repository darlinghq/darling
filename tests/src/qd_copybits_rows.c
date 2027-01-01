// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): unscaled srcCopy with CopyBits between pixel maps of one format writes exactly the
// pixels that lie inside the destination, the source, the clipping region and the mask region, also when source and
// destination overlap. Reference: Inside Macintosh: Imaging With QuickDraw ("CopyBits").
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_copybits_rows (no 64-bit API)\n");
	return 0;
}
#else

#define W 16
#define H 12

static int g_failures;

static GWorldPtr mk(int depth)
{
	GWorldPtr g;
	Rect r = {0, 0, H, W};
	if (NewGWorld(&g, depth, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static unsigned char *at(GWorldPtr g, int x, int y, int depth)
{
	PixMapHandle pm = GetGWorldPixMap(g);
	return (unsigned char *) GetPixBaseAddr(pm) + y * GetPixRowBytes(pm) + x * (depth / 8);
}

static void fill(GWorldPtr g, int depth, int seed)
{
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			for (int i = 0; i < depth / 8; i++)
				at(g, x, y, depth)[i] = (unsigned char) (seed + x * 7 + y * 31 + i * 3);
	// the unused bit of a 16-bit pixel is clear in pixels that QuickDraw writes
	if (depth == 16)
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
				at(g, x, y, depth)[0] &= 0x7F;
}

static Boolean inside(const Rect *r, int x, int y)
{
	return x >= r->left && x < r->right && y >= r->top && y < r->bottom;
}

// copies from the rectangle at (sx, sy) to d; clip and mask are NULL or rectangles
static void run_case(int line, int depth, Boolean same, int sx, int sy, Rect d, const Rect *clip, const Rect *mask)
{
	GWorldPtr src = mk(depth), dst = same ? src : mk(depth);
	static unsigned char before[H][W][4], want[H][W][4];
	fill(src, depth, 1);
	if (!same)
		fill(dst, depth, 101);
	int bytes = depth / 8;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			memcpy(before[y][x], at(src, x, y, depth), bytes);
			memcpy(want[y][x], at(dst, x, y, depth), bytes);
		}
	for (int y = d.top; y < d.bottom; y++)
		for (int x = d.left; x < d.right; x++) {
			int fx = x - d.left + sx, fy = y - d.top + sy;
			if (x < 0 || x >= W || y < 0 || y >= H || fx < 0 || fx >= W || fy < 0 || fy >= H
					|| (clip && !inside(clip, x, y)) || (mask && !inside(mask, x, y)))
				continue;
			memcpy(want[y][x], before[fy][fx], bytes);
		}
	CGrafPtr port;
	GDHandle device;
	GetGWorld(&port, &device);
	SetGWorld(dst, NULL);
	RgnHandle region = NULL;
	if (clip)
		ClipRect(clip);
	if (mask) {
		region = NewRgn();
		RectRgn(region, mask);
	}
	Rect s = {(short) sy, (short) sx, (short) (sy + d.bottom - d.top), (short) (sx + d.right - d.left)};
	CopyBits(GetPortBitMapForCopyBits(src), GetPortBitMapForCopyBits(dst), &s, &d, srcCopy, region);
	if (QDError() != noErr) {
		printf("FAIL line %d: QDError %d\n", line, QDError());
		g_failures++;
	}
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			if (memcmp(at(dst, x, y, depth), want[y][x], bytes) != 0) {
				printf("FAIL line %d: depth %d: pixel %d,%d is %02x%02x, expected %02x%02x\n", line, depth, x, y,
					at(dst, x, y, depth)[0], at(dst, x, y, depth)[1], want[y][x][0], want[y][x][1]);
				g_failures++;
				goto done;
			}
done:
	if (region)
		DisposeRgn(region);
	SetGWorld(port, device);
	if (!same)
		DisposeGWorld(dst);
	DisposeGWorld(src);
}

// Random pictures, rectangles and clipping: the same copy made a row at a time and pixel by pixel writes the same bytes. The
// copy is made pixel by pixel when the mask region is not a rectangle: here all of the world but the last pixel, which
// must then stay as it was.
static unsigned int g_random = 1;
static int below(int n)
{
	g_random = g_random * 1103515245u + 12345u;
	return (int) ((g_random >> 8) % (unsigned) n);
}

static void noise(GWorldPtr g, int depth)
{
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W * (depth / 8); x++)
			at(g, 0, y, depth)[x] = (unsigned char) below(256);
}

static Rect some_rect(int w, int h)
{
	Rect r;
	r.left = (short) (below(W + 8) - 4);
	r.top = (short) (below(H + 8) - 4);
	r.right = (short) (r.left + w);
	r.bottom = (short) (r.top + h);
	return r;
}

static void compare(int depth)
{
	GWorldPtr src = mk(depth), fast = mk(depth), slow = mk(depth);
	static unsigned char before[H][W * 4];
	CGrafPtr port;
	GDHandle device;
	GetGWorld(&port, &device);
	int length = W * (depth / 8), bytes = depth / 8;
	RgnHandle holed = NewRgn(), corner = NewRgn();
	Rect world = {-64, -64, 64, 64}, last = {H - 1, W - 1, H, W};
	RectRgn(holed, &world);
	RectRgn(corner, &last);
	DiffRgn(holed, corner, holed);
	if (IsRegionRectangular(holed)) {
		printf("FAIL: the mask region is rectangular\n");
		g_failures++;
	}
	for (int round = 0; round < 3000; round++) {
		Boolean overlap = round % 5 == 4;
		noise(src, depth);
		noise(fast, depth);
		for (int y = 0; y < H; y++) {
			memcpy(at(slow, 0, y, depth), at(fast, 0, y, depth), length);
			if (overlap) {
				memcpy(at(slow, 0, y, depth), at(src, 0, y, depth), length);
				memcpy(at(fast, 0, y, depth), at(src, 0, y, depth), length);
			}
			memcpy(before[y], at(slow, 0, y, depth), length);
		}
		int w = 1 + below(W + 4), h = 1 + below(H + 4);
		// one copy in four is scaled, and takes the pixel by pixel way both times
		int sw = round % 4 == 3 ? 1 + below(W) : w, sh = round % 4 == 3 ? 1 + below(H) : h;
		Rect s = some_rect(sw, sh), d = some_rect(w, h), clip = some_rect(1 + below(W), 1 + below(H));
		short mode = round % 2 ? ditherCopy : srcCopy;
		SetGWorld(fast, NULL);
		if (round % 3 == 0)
			ClipRect(&clip);
		else
			ClipRect(&world);
		CopyBits(GetPortBitMapForCopyBits(overlap ? fast : src), GetPortBitMapForCopyBits(fast), &s, &d, mode, NULL);
		SetGWorld(slow, NULL);
		if (round % 3 == 0)
			ClipRect(&clip);
		else
			ClipRect(&world);
		CopyBits(GetPortBitMapForCopyBits(overlap ? slow : src), GetPortBitMapForCopyBits(slow), &s, &d, mode, holed);
		for (int y = 0; y < H; y++) {
			int n = y == H - 1 ? length - bytes : length;
			if (memcmp(at(fast, 0, y, depth), at(slow, 0, y, depth), n) != 0
					|| (y == H - 1 && memcmp(at(slow, W - 1, y, depth), before[y] + length - bytes, bytes) != 0)) {
				printf("FAIL: depth %d, round %d, row %d: the two ways differ\n", depth, round, y);
				g_failures++;
				round = 3000;
				break;
			}
		}
	}
	SetGWorld(port, device);
	DisposeRgn(holed);
	DisposeRgn(corner);
	DisposeGWorld(slow);
	DisposeGWorld(fast);
	DisposeGWorld(src);
}

int main(void)
{
	setbuf(stdout, NULL);
	static const int depths[2] = {16, 32};
	Rect all = {0, 0, H, W}, part = {2, 3, 9, 12}, over = {-4, -5, H + 3, W + 6}, clip = {4, 2, 11, 9}, mask = {0, 6, 7, 15}, none = {0, 0, 0, 0};
	for (int i = 0; i < 2; i++) {
		int n = depths[i];
		run_case(__LINE__, n, false, 0, 0, all, NULL, NULL);
		run_case(__LINE__, n, false, 1, 2, part, NULL, NULL);
		run_case(__LINE__, n, false, 0, 0, over, NULL, NULL);
		run_case(__LINE__, n, false, 5, 6, all, NULL, NULL);
		run_case(__LINE__, n, false, 0, 0, all, &clip, NULL);
		run_case(__LINE__, n, false, 2, 1, all, NULL, &mask);
		run_case(__LINE__, n, false, 2, 1, over, &clip, &mask);
		run_case(__LINE__, n, false, 0, 0, all, &none, NULL);
		run_case(__LINE__, n, true, 0, 0, part, NULL, NULL);
		run_case(__LINE__, n, true, 5, 3, part, &clip, NULL);
	}
	compare(8);
	compare(16);
	compare(32);
	if (g_failures) { printf("FAIL qd_copybits_rows: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_copybits_rows\n");
	return 0;
}
#endif
