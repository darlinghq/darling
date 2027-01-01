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

// ScrollRect in a port whose clip region is smaller than the rectangle, or not a rectangle. i386 only. Inside Macintosh: Imaging With
// QuickDraw, "ScrollRect": the pixels inside the intersection of the rectangle with the visible and the clip region are shifted, no other
// pixel is changed, and the vacated area is filled with the background pattern and becomes the update region.
//
// macOS 10.14.4 passes all but two cases: with a clip region of two rectangles and a shift that goes down it fills the vacated area and
// returns the right update region, but leaves the other pixels where they are. That is against the description, which this test follows.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#ifndef __LP64__

enum { kSize = 48 };

static int failures;

static Boolean clipped(RgnHandle clip, int h, int v)
{
	Point p = {(short) v, (short) h};
	return PtInRgn(p, clip);
}

static void check(unsigned char *base, long rowBytes, RgnHandle clip, const char *name, int dh, int dv)
{
	static const Rect r = {6, 5, 40, 41};
	static unsigned char before[kSize][kSize];
	RgnHandle update = NewRgn();
	int wrong = 0, wrongUpdate = 0;

	// values that differ between neighbours, and never white (0)
	for (int v = 0; v < kSize; v++)
		for (int h = 0; h < kSize; h++)
			base[v * rowBytes + h] = before[v][h] = (unsigned char) (1 + (v * 53 + h * 7) % 250);
	SetClip(clip);
	ScrollRect(&r, (short) dh, (short) dv, update);
	for (int v = 0; v < kSize; v++)
		for (int h = 0; h < kSize; h++) {
			Point here = {(short) v, (short) h}, source = {(short) (v - dv), (short) (h - dh)};
			Boolean in = PtInRect(here, &r) && clipped(clip, h, v);
			Boolean filled = in && !(PtInRect(source, &r) && clipped(clip, source.h, source.v));
			unsigned char want = !in ? before[v][h] : filled ? 0 : before[source.v][source.h];
			wrong += base[v * rowBytes + h] != want;
			wrongUpdate += PtInRgn(here, update) != filled;
		}
	if (wrong || wrongUpdate) {
		printf("FAIL: %s, by %d,%d: %d pixels and %d points of the update region wrong\n", name, dh, dv, wrong, wrongUpdate);
		failures++;
	}
	DisposeRgn(update);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (ScrollRect is 32-bit only)\n");
	return 0;
#else
	static const int by[][2] = {{3, 0}, {-3, 0}, {0, 4}, {0, -4}, {5, -7}, {-6, 2}, {0, 0}, {60, 0}, {0, -35}};
	Rect bounds = {0, 0, kSize, kSize}, part = {10, 12, 30, 33}, more = {20, 25, 45, 46};
	GWorldPtr world;

	if (NewGWorld(&world, 8, &bounds, NULL, NULL, 0) != noErr) {
		printf("FAIL: NewGWorld\n");
		return 1;
	}
	SetGWorld(world, NULL);
	PixMapHandle pm = GetGWorldPixMap(world);
	LockPixels(pm);
	RgnHandle all = NewRgn(), smaller = NewRgn(), corner = NewRgn(), empty = NewRgn();
	RectRgn(all, &bounds);
	RectRgn(smaller, &part);
	RectRgn(corner, &more);
	UnionRgn(corner, smaller, corner);
	for (unsigned i = 0; i < sizeof by / sizeof by[0]; i++) {
		unsigned char *base = (unsigned char *) GetPixBaseAddr(pm);
		long rowBytes = GetPixRowBytes(pm);
		check(base, rowBytes, all, "no clipping", by[i][0], by[i][1]);
		check(base, rowBytes, smaller, "a smaller rectangle", by[i][0], by[i][1]);
		check(base, rowBytes, corner, "two rectangles", by[i][0], by[i][1]);
		check(base, rowBytes, empty, "an empty clip region", by[i][0], by[i][1]);
	}
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
