/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A line drawn with a pen of more than one pixel, in the modes that show how often a pixel is drawn: each pixel that the pen passes
// over changes once. i386 only. The area is worked out here from the pixels of the same line drawn with a pen of one pixel (which ones
// those are: qd_lines.c), with the pen rectangle below and to the right of each. Mac OS X 10.14.4 (i386) passes.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef __LP64__

enum { kSize = 64, kCenter = 28 };

static int failures, checks, depth;
static GWorldPtr world;
static unsigned char *base;
static long rowBytes;
static unsigned before[kSize][kSize];
static unsigned char area[kSize][kSize];

static unsigned pixel(int x, int y)
{
	int at = x * depth;
	return base[y * rowBytes + at / 8] >> (8 - depth - at % 8) & ((1u << depth) - 1);
}

static void background(void)
{
	unsigned seed = 12345;
	for (int y = 0; y < kSize; y++)
		for (int i = 0; i < kSize * depth / 8; i++) {
			seed = seed * 1103515245u + 12345u;
			base[y * rowBytes + i] = (unsigned char) (seed >> 16);
		}
	for (int y = 0; y < kSize; y++)
		for (int x = 0; x < kSize; x++)
			before[y][x] = pixel(x, y);
}

static void drawLine(int dx, int dy)
{
	MoveTo(kCenter, kCenter);
	LineTo((short) (kCenter + dx), (short) (kCenter + dy));
}

static void findArea(int dx, int dy, int width, int height)
{
	PenNormal();
	memset(area, 0, sizeof area);
	background();
	PenMode(patXor);
	drawLine(dx, dy);
	for (int y = 0; y < kSize; y++)
		for (int x = 0; x < kSize; x++)
			if (pixel(x, y) != before[y][x])
				for (int v = y; v < y + height && v < kSize; v++)
					for (int h = x; h < x + width && h < kSize; h++)
						area[v][h] = 1;
}

// The pattern has black (every bit of the pixel set) at a 1 and white (no bit) at a 0
static void check(int dx, int dy, int width, int height, short mode, const Pattern *pattern)
{
	unsigned all = (1u << depth) - 1;
	int wrong = 0, wrongX = 0, wrongY = 0;
	unsigned wanted = 0;

	background();
	PenSize((short) width, (short) height);
	PenPat(pattern);
	PenMode(mode);
	drawLine(dx, dy);
	for (int y = 0; y < kSize; y++)
		for (int x = 0; x < kSize; x++) {
			unsigned source = pattern->pat[y & 7] >> (7 - (x & 7)) & 1 ? all : 0, want = before[y][x];
			if (area[y][x])
				want = mode == patCopy ? source : mode == patXor ? want ^ source : want ^ source ^ all;
			if (pixel(x, y) != want && !wrong++) {
				wrongX = x;
				wrongY = y;
				wanted = want;
			}
		}
	checks++;
	if (wrong && ++failures <= 20)
		printf("FAIL: %d bits, line %d,%d, pen %dx%d, mode %d: %d pixels wrong, the first at %d,%d is %u, not %u\n", depth, dx, dy,
			width, height, mode, wrong, wrongX - kCenter, wrongY - kCenter, pixel(wrongX, wrongY), wanted);
}

// patXor with black and InvertRect invert the pixel value itself, not the color it stands for
static void checkRectangles(void)
{
	static const Rect all = {0, 0, kSize, kSize};
	for (int i = 0; i < 2; i++) {
		int wrong = 0;
		background();
		PenNormal();
		PenMode(patXor);
		if (i)
			InvertRect(&all);
		else
			PaintRect(&all);
		for (int y = 0; y < kSize; y++)
			for (int x = 0; x < kSize; x++)
				wrong += pixel(x, y) != (before[y][x] ^ ((1u << depth) - 1));
		checks++;
		if (wrong) {
			printf("FAIL: %d bits, %s: %d pixels wrong\n", depth, i ? "InvertRect" : "PaintRect with patXor", wrong);
			failures++;
		}
	}
}

static void checkLine(int dx, int dy)
{
	static const Pattern black = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}};
	static const Pattern mixed = {{0xAA, 0x55, 0xF0, 0x0F, 0x81, 0x3C, 0xFF, 0x00}};
	static const struct { int width, height; } pens[] = {{1, 1}, {2, 2}, {3, 3}, {5, 2}, {1, 4}, {7, 1}};

	for (unsigned i = 0; i < sizeof pens / sizeof pens[0]; i++) {
		findArea(dx, dy, pens[i].width, pens[i].height);
		check(dx, dy, pens[i].width, pens[i].height, patXor, &black);
		check(dx, dy, pens[i].width, pens[i].height, patXor, &mixed);
		check(dx, dy, pens[i].width, pens[i].height, notPatXor, &mixed);
		check(dx, dy, pens[i].width, pens[i].height, patCopy, &black);
	}
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw lines are 32-bit only)\n");
	return 0;
#else
	static const int depths[] = {1, 2, 4, 8};
	Rect bounds = {0, 0, kSize, kSize};

	for (unsigned i = 0; i < 4; i++) {
		int failedBefore = failures;
		depth = depths[i];
		if (NewGWorld(&world, (short) depth, &bounds, NULL, NULL, 0) != noErr) {
			printf("FAIL: NewGWorld, %d bits\n", depth);
			return 1;
		}
		SetGWorld(world, NULL);
		PixMapHandle pm = GetGWorldPixMap(world);
		LockPixels(pm);
		base = (unsigned char *) GetPixBaseAddr(pm);
		rowBytes = GetPixRowBytes(pm);
		checkRectangles();
		for (int dy = -6; dy <= 6; dy++)
			for (int dx = -6; dx <= 6; dx++)
				checkLine(dx, dy);
		checkLine(25, 9);
		checkLine(-24, 11);
		checkLine(8, -23);
		checkLine(-7, -26);
		printf("%d bits: %d failures\n", depth, failures - failedBefore);
		UnlockPixels(pm);
		SetGWorld(NULL, GetMainDevice());
		DisposeGWorld(world);
	}
	printf("%d checks, %d failures\n", checks, failures);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
