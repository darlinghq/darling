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

// The menu metrics and backgrounds of Appearance 1.0.1 (Inside Macintosh: Mac OS 8 Toolbox Reference, Appearance
// Manager): GetThemeMenuBarHeight, and DrawThemeMenuBarBackground (the rectangle is global), DrawThemeMenuBackground and
// DrawThemeMenuSeparator, which draw into the current port inside their rectangle. Hand-run under Darling: no CI builds
// tests/src.

#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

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

int main(void)
{
	Rect bounds = { 0, 0, 100, 100 };
	if (NewGWorld(&g_world, 32, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	g_pix = GetGWorldPixMap(g_world);
	LockPixels(g_pix);
	SetGWorld(g_world, NULL);
	SetOrigin(10, 10);
	const UInt32 white = 0xFFFFFF;

	SInt16 height = 0;
	CHECK(GetThemeMenuBarHeight(&height) == noErr && height == 22);
	CHECK(GetThemeMenuBarHeight(NULL) == paramErr);
	// The preferred height is the one GetMBarHeight gives while the bar is shown, and stays when the bar is hidden
	CHECK(height == GetMBarHeight());
	HideMenuBar();
	SInt16 hidden = 0;
	CHECK(GetMBarHeight() == 0 && GetThemeMenuBarHeight(&hidden) == noErr && hidden == height);
	ShowMenuBar();
	CHECK(GetMBarHeight() == height);

	// The bar background fills its rectangle, given in global coordinates (local plus the origin offset of 10), with the
	// theme's bar color, and nothing around it
	Rect global = { 40, 40, 62, 80 };
	paintWhite();
	CHECK(DrawThemeMenuBarBackground(&global, kThemeMenuBarNormal, 0) == noErr);
	UInt32 bar = pixel(30, 30);
	CHECK(bar != white && pixel(69, 51) == bar && pixel(50, 40) == bar);
	CHECK(pixel(29, 40) == white && pixel(70, 40) == white && pixel(50, 29) == white && pixel(50, 52) == white);
	paintWhite();
	CHECK(DrawThemeMenuBarBackground(&global, kThemeMenuBarSelected, kThemeMenuSquareMenuBar) == noErr && pixel(50, 40) != white);
	paintWhite();
	CHECK(DrawThemeMenuBarBackground(&global, 2, 0) == paramErr);
	CHECK(DrawThemeMenuBarBackground(&global, kThemeMenuBarNormal, 2) == paramErr);
	CHECK(DrawThemeMenuBarBackground(NULL, kThemeMenuBarNormal, 0) == paramErr);
	CHECK(pixel(50, 40) == white);

	// The menu background fills exactly the rectangle, for each of the three menu types
	Rect menu = { 20, 20, 80, 70 };
	for (int type = kThemeMenuTypePullDown; type <= kThemeMenuTypeHierarchical; type++)
	{
		paintWhite();
		CHECK(DrawThemeMenuBackground(&menu, type) == noErr);
		UInt32 fill = pixel(20, 20);
		CHECK(fill != white && pixel(69, 79) == fill && pixel(40, 50) == fill);
		CHECK(pixel(19, 50) == white && pixel(70, 50) == white && pixel(40, 19) == white && pixel(40, 80) == white);
	}
	// A rectangle shorter than the theme's margin of 8 is still filled, and only it
	Rect shortMenu = { 40, 20, 46, 70 };
	paintWhite();
	CHECK(DrawThemeMenuBackground(&shortMenu, kThemeMenuTypePullDown) == noErr);
	CHECK(pixel(20, 40) != white && pixel(69, 45) != white && pixel(40, 39) == white && pixel(40, 46) == white);
	CHECK(DrawThemeMenuBackground(&menu, 3) == paramErr);
	CHECK(DrawThemeMenuBackground(NULL, kThemeMenuTypePullDown) == paramErr);

	// The separator is a line across the middle of its rectangle, as high as GetThemeMenuSeparatorHeight says
	SInt16 sepHeight = 0;
	CHECK(GetThemeMenuSeparatorHeight(&sepHeight) == noErr && sepHeight > 0);
	Rect sep = { 30, 30, (short) (30 + sepHeight), 70 };
	paintWhite();
	CHECK(DrawThemeMenuSeparator(&sep) == noErr);
	CHECK(pixel(50, 30 + sepHeight / 2) != white && pixel(50, 30) == white && pixel(29, 30 + sepHeight / 2) == white);
	CHECK(DrawThemeMenuSeparator(NULL) == paramErr);

	UnlockPixels(g_pix);
	DisposeGWorld(g_world);

	if (g_failures != 0)
	{
		printf("hitheme_appearance_menu: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS hitheme_appearance_menu\n");
	return 0;
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_menu\n");
	return 0;
}

#endif
