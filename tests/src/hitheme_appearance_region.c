/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

#ifndef __LP64__

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Darling's own behaviour where Mac OS X 10.14.4 differs or crashes; the checks run in Darling only
static Boolean underDarling(void)
{
	return access("/Volumes/SystemRoot", F_OK) == 0;
}
#define CHECK_DARLING(cond) do { if (underDarling()) CHECK(cond); } while (0)

static GWorldPtr g_world;
static PixMapHandle g_pix;

// The port is 100 by 100 pixels with its origin at (10, 10): local (x, y) is pixel (x - 10, y - 10)
static UInt32 pixel(int x, int y)
{
	const UInt8 *row = (const UInt8 *) GetPixBaseAddr(g_pix) + (long) (y - 10) * GetPixRowBytes(g_pix);
	return ((const UInt32 *) row)[x - 10] & 0xFFFFFF;
}

static void paintWhite(void)
{
	RGBColor c = { 0xFFFF, 0xFFFF, 0xFFFF };
	Rect all = { 10, 10, 110, 110 };
	RGBForeColor(&c);
	PaintRect(&all);
}

static void openPort(void)
{
	Rect bounds = { 0, 0, 100, 100 };
	if (NewGWorld(&g_world, 32, &bounds, NULL, NULL, 0) != noErr)
		exit(1);
	g_pix = GetGWorldPixMap(g_world);
	LockPixels(g_pix);
	SetGWorld(g_world, NULL);
	SetOrigin(10, 10);
}

static int finish(const char *name)
{
	UnlockPixels(g_pix);
	DisposeGWorld(g_world);
	if (g_failures != 0)
	{
		printf("%s: %d failure(s)\n", name, g_failures);
		return 1;
	}
	printf("PASS %s\n", name);
	return 0;
}

// The region routines of Appearance 1.0.1 (Inside Macintosh: Mac OS 8 Toolbox Reference, Appearance Manager):
// DrawThemeFocusRegion draws or erases a ring around a region, outside it; GetThemeMenuBackgroundRegion sets the region
// the menu background fills. Hand-run under Darling: no CI builds
// tests/src.

int main(void)
{
	openPort();
	const UInt32 white = 0xFFFFFF;

	// An L: the arm along the top and the leg down the left
	RgnHandle arm = NewRgn(), leg = NewRgn(), ell = NewRgn();
	Rect armRect = { 30, 30, 50, 70 }, legRect = { 30, 30, 70, 50 };
	RectRgn(arm, &armRect);
	RectRgn(leg, &legRect);
	UnionRgn(arm, leg, ell);

	paintWhite();
	CHECK(DrawThemeFocusRegion(ell, true) == noErr);
	// The ring is outside the region: below the arm, right of the leg, above and left of both; never inside, not even
	// where the two rectangles meet
	CHECK(pixel(60, 51) != white && pixel(40, 71) != white && pixel(51, 60) != white && pixel(50, 28) != white);
	CHECK(pixel(28, 40) != white && pixel(71, 40) != white);
	CHECK(pixel(40, 40) == white && pixel(50, 40) == white && pixel(40, 55) == white && pixel(60, 40) == white);
	// The inside corner of the L is not part of the region and gets a ring
	CHECK(pixel(52, 52) != white);

	CHECK(DrawThemeFocusRegion(ell, false) == noErr);
	CHECK(pixel(60, 51) == white && pixel(40, 71) == white && pixel(28, 40) == white && pixel(50, 28) == white);

	// The erasure uses the port's background color
	RGBColor gray = { 0x8000, 0x8000, 0x8000 }, whiteBack = { 0xFFFF, 0xFFFF, 0xFFFF };
	RGBBackColor(&gray);
	CHECK(DrawThemeFocusRegion(ell, false) == noErr);
	UInt32 grayPixel = pixel(60, 51);
	CHECK(grayPixel != white && pixel(40, 40) == white);
	RGBBackColor(&whiteBack);

	// An empty region draws nothing, NULL is paramErr, and the port's clip holds the ring in
	paintWhite();
	RgnHandle none = NewRgn();
	CHECK(DrawThemeFocusRegion(none, true) == noErr && pixel(28, 40) == white);
	CHECK_DARLING(DrawThemeFocusRegion(NULL, true) == paramErr);
	Rect clipRect = { 0, 0, 100, 60 };
	ClipRect(&clipRect);
	CHECK(DrawThemeFocusRegion(ell, true) == noErr);
	CHECK(pixel(28, 40) != white && pixel(71, 40) == white);
	Rect everything = { -32000, -32000, 32000, 32000 };
	ClipRect(&everything);

	// The menu background region is what DrawThemeMenuBackground fills, for each type, and is set, not added to. Both
	// reach 4 above and below the menu rectangle (QUIRK, observed on Mac OS X 10.14.4, where the corners of the region
	// are also rounded: only points away from them are checked)
	Rect menu = { 20, 20, 80, 70 }, bounds;
	RgnHandle background = NewRgn();
	RectRgn(background, &legRect);
	for (int type = kThemeMenuTypePullDown; type <= kThemeMenuTypeHierarchical; type++)
	{
		CHECK(GetThemeMenuBackgroundRegion(&menu, type, background) == noErr);
		GetRegionBounds(background, &bounds);
		CHECK(bounds.top == 16 && bounds.left == 20 && bounds.bottom == 84 && bounds.right == 70);
		CHECK(PtInRgn((Point) { 16, 45 }, background) && !PtInRgn((Point) { 15, 45 }, background));
		CHECK(PtInRgn((Point) { 83, 45 }, background) && !PtInRgn((Point) { 84, 45 }, background));
		CHECK(PtInRgn((Point) { 50, 69 }, background) && !PtInRgn((Point) { 50, 70 }, background));
	}
	paintWhite();
	CHECK(DrawThemeMenuBackground(&menu, kThemeMenuTypePullDown) == noErr);
	CHECK(pixel(45, 16) != white && pixel(45, 83) != white && pixel(45, 15) == white && pixel(45, 84) == white);
	CHECK(pixel(20, 50) != white && pixel(69, 50) != white && pixel(19, 50) == white && pixel(70, 50) == white);
	CHECK(GetThemeMenuBackgroundRegion(&menu, 3, background) == paramErr);
	CHECK_DARLING(GetThemeMenuBackgroundRegion(NULL, kThemeMenuTypePullDown, background) == paramErr);
	CHECK_DARLING(GetThemeMenuBackgroundRegion(&menu, kThemeMenuTypePullDown, NULL) == paramErr);
	DisposeRgn(background);

	DisposeRgn(arm);
	DisposeRgn(leg);
	DisposeRgn(ell);
	DisposeRgn(none);
	return finish("hitheme_appearance_region");
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_region\n");
	return 0;
}

#endif
