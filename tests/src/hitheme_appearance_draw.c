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

// The rectangle draws of Appearance 1.0.1 (Inside Macintosh: Mac OS 8 Toolbox Reference, Appearance Manager): each
// draws into the current port, in its coordinates (an origin from SetOrigin counts, y runs down), inside the
// rectangle, except DrawThemeEditTextFrame and DrawThemeListBoxFrame (just outside it) and DrawThemeFocusRect (the
// ring outside it, erased with inHasFocus false); only an active or an inactive state is drawn. Not compiled by CI:
// run by hand under Darling.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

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
static int g_erased, g_labeled;
static Rect g_label_bounds;

static void eraseButton(const Rect *bounds, UInt32 data, SInt16 depth, Boolean color)
{
	g_erased++;
	CHECK(data == 0x12345678);
	CHECK(depth == 32 && color);
	RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF };
	RGBForeColor(&white);
	PaintRect(bounds);
}

static void labelButton(const Rect *bounds, ThemeButtonKind kind, const ThemeButtonDrawInfo *info,
	UInt32 data, SInt16 depth, Boolean color)
{
	g_labeled++;
	g_label_bounds = *bounds;
	CHECK(kind == kThemePushButton);
	CHECK(info->state == kThemeStatePressed && info->value == kThemeButtonOn);
	CHECK(data == 0x12345678);
	CHECK(depth == 32 && color);
	RGBColor black = { 0, 0, 0 };
	RGBForeColor(&black);
	PaintRect(bounds);
}

// The port is 100 by 100 pixels with its origin at (10, 10): local (x, y) is pixel (x - 10, y - 10)
static UInt32 pixel(int x, int y)
{
	// a 32-bit offscreen world stores A, R, G, B in this order
	const UInt8 *p = (const UInt8 *) GetPixBaseAddr(g_pix) + (long) (y - 10) * GetPixRowBytes(g_pix) + 4 * (x - 10);
	return ((UInt32) p[1] << 16) | ((UInt32) p[2] << 8) | p[3];
}

static int brightness(int x, int y)
{
	UInt32 p = pixel(x, y);
	return (int) (((p >> 16) & 0xFF) + ((p >> 8) & 0xFF) + (p & 0xFF));
}

static void paintBackground(UInt16 level)
{
	RGBColor c = { level, level, level };
	Rect all = { 10, 10, 110, 110 };
	RGBForeColor(&c);
	PaintRect(&all);
}

static uint64_t worldHash(void)
{
	uint64_t hash = 14695981039346656037ULL;
	for (int y = 10; y < 110; y++)
		for (int x = 10; x < 110; x++)
			hash = (hash ^ pixel(x, y)) * 1099511628211ULL;
	return hash;
}

typedef OSStatus (*StateDraw)(const Rect *, ThemeDrawState);

static uint64_t look(StateDraw draw, ThemeDrawState state)
{
	Rect r = { 30, 30, 70, 70 };
	paintBackground(0xFFFF);
	CHECK(draw(&r, state) == noErr);
	return worldHash();
}

static OSStatus drawWellFilled(const Rect *r, ThemeDrawState state)
{
	return DrawThemeGenericWell(r, state, true);
}

static OSStatus drawArrowDown(const Rect *r, ThemeDrawState state)
{
	return DrawThemePopupArrow(r, kThemeArrowDown, kThemeArrow7pt, state, NULL, 0);
}

static OSStatus drawBar(const Rect *r, ThemeDrawState state)
{
	return DrawThemeMenuBarBackground(r, state, 0);
}

static OSStatus drawFrameOfWindow(const Rect *r, ThemeDrawState state)
{
	ThemeWindowMetrics metrics = { sizeof metrics, 14, 50, 0, 0, 0 };
	return DrawThemeWindowFrame(kThemeDocumentWindow, r, state, &metrics, kThemeWindowHasCloseBox, NULL, 0);
}

// Which states look alike, as observed on Mac OS X 10.14.4
static void testLooks(void)
{
	paintBackground(0xFFFF);
	uint64_t nothing = worldHash();
	static const StateDraw blank[] = { DrawThemeEditTextFrame, drawWellFilled, drawArrowDown };
	for (size_t i = 0; i < sizeof blank / sizeof blank[0]; i++)
	{
		CHECK(look(blank[i], 2) == nothing && look(blank[i], 3) == nothing && look(blank[i], 6) == nothing);
		CHECK(look(blank[i], 5) == look(blank[i], 1) && look(blank[i], 7) == look(blank[i], 0));
	}
	CHECK(look(DrawThemeListBoxFrame, 2) == look(DrawThemeListBoxFrame, 1));
	CHECK(look(DrawThemeListBoxFrame, 8) == look(DrawThemeListBoxFrame, 0));
	CHECK(look(DrawThemePlacard, 2) == look(DrawThemePlacard, 3));
	CHECK(look(DrawThemePlacard, 2) != look(DrawThemePlacard, 1));
	CHECK(look(DrawThemePlacard, 6) == look(DrawThemePlacard, 1) && look(DrawThemePlacard, 0) == look(DrawThemePlacard, 1));
	CHECK(look(drawBar, 2) == look(drawBar, 1) && look(drawBar, 100) == look(drawBar, 1));
	CHECK(look(drawFrameOfWindow, 2) == look(drawFrameOfWindow, 0) && look(drawFrameOfWindow, 7) == look(drawFrameOfWindow, 0));
}

// Which states the draw calls take, as observed on Mac OS X 10.14.4: all of them, but the modeless dialog frame takes
// active and inactive only, the tab pane 0, 1 and 6 to 8, and the grow boxes 0 to 8
static void testStates(void)
{
	static const ThemeDrawState states[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 100 };
	Rect r = { 30, 30, 70, 70 };
	Point corner = { 90, 90 };
	ThemeWindowMetrics metrics = { sizeof metrics, 14, 50, 0, 0, 0 };
	for (size_t i = 0; i < sizeof states / sizeof states[0]; i++)
	{
		ThemeDrawState s = states[i];
		int failed = g_failures;
		CHECK(DrawThemeEditTextFrame(&r, s) == noErr);
		CHECK(DrawThemeListBoxFrame(&r, s) == noErr);
		CHECK(DrawThemeGenericWell(&r, s, true) == noErr);
		CHECK(DrawThemeModelessDialogFrame(&r, s) == (s <= 1 ? noErr : paramErr));
		CHECK(DrawThemePrimaryGroup(&r, s) == noErr);
		CHECK(DrawThemeSecondaryGroup(&r, s) == noErr);
		CHECK(DrawThemeSeparator(&r, s) == noErr);
		CHECK(DrawThemeWindowHeader(&r, s) == noErr);
		CHECK(DrawThemeWindowListViewHeader(&r, s) == noErr);
		CHECK(DrawThemePlacard(&r, s) == noErr);
		CHECK(DrawThemeTabPane(&r, s) == (s <= 1 || (s >= 6 && s <= 8) ? noErr : paramErr));
		CHECK(DrawThemeChasingArrows(&r, 0, s, NULL, 0) == noErr);
		CHECK(DrawThemePopupArrow(&r, kThemeArrowDown, kThemeArrow7pt, s, NULL, 0) == noErr);
		CHECK(DrawThemeMenuBarBackground(&r, s, 0) == noErr);
		CHECK(DrawThemeWindowFrame(kThemeDocumentWindow, &r, s, &metrics, kThemeWindowHasCloseBox, NULL, 0) == noErr);
		CHECK(DrawThemeTitleBarWidget(kThemeDocumentWindow, &r, s, &metrics, kThemeWindowHasCloseBox,
			kThemeWidgetCloseBox) == noErr);
		CHECK(DrawThemeStandaloneGrowBox(corner, kThemeGrowRight | kThemeGrowDown, false, s) == (s <= 8 ? noErr : paramErr));
		CHECK(DrawThemeStandaloneNoGrowBox(corner, kThemeGrowRight | kThemeGrowDown, false, s) == (s <= 8 ? noErr : paramErr));
		if (g_failures != failed)
			printf("in state %d\n", (int) s);
	}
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

	Rect r = { 30, 30, 70, 70 };

	// A legacy theme button draws its background and calls the erase and label UPPs in clipped rectangles.
	ThemeButtonDrawInfo button = { kThemeStatePressed, kThemeButtonOn, kThemeAdornmentDefault };
	paintBackground(0x8000);
	CHECK(DrawThemeButton(&r, kThemePushButton, &button, NULL, eraseButton, labelButton, 0x12345678) == noErr);
	CHECK(g_erased == 1 && g_labeled == 1);
	CHECK(g_label_bounds.left >= r.left && g_label_bounds.top >= r.top
		&& g_label_bounds.right <= r.right && g_label_bounds.bottom <= r.bottom);
	CHECK(pixel(50, 50) == 0);
	CHECK_DARLING(DrawThemeButton(NULL, kThemePushButton, &button, NULL, NULL, NULL, 0) == paramErr);
	CHECK_DARLING(DrawThemeButton(&r, kThemePushButton, NULL, NULL, NULL, NULL, 0) == paramErr);

	// A bad state, a NULL or an inverted rectangle draw nothing
	paintBackground(0xFFFF);
	Rect inverted = { 70, 70, 30, 30 };
	// QUIRK (observed on Mac OS X 10.14.4): pressed, pressed down and rollover draw nothing
	CHECK(DrawThemeEditTextFrame(&r, kThemeStatePressed) == noErr);
	CHECK_DARLING(DrawThemeEditTextFrame(NULL, kThemeStateActive) == paramErr);
	CHECK(DrawThemeEditTextFrame(&inverted, kThemeStateActive) == paramErr);
	CHECK(DrawThemeFocusRect(&inverted, true) == paramErr);
	CHECK(pixel(29, 50) == white && pixel(30, 50) == white);

	// The text and list box frames are just outside the rectangle; the inside stays as it was
	CHECK(DrawThemeEditTextFrame(&r, kThemeStateActive) == noErr);
	CHECK(pixel(29, 50) != white && pixel(50, 29) != white && pixel(70, 50) != white && pixel(50, 70) != white);
	CHECK(pixel(30, 50) == white && pixel(50, 50) == white);
	paintBackground(0xFFFF);
	CHECK(DrawThemeListBoxFrame(&r, kThemeStateDisabled) == noErr);
	CHECK(pixel(29, 50) != white && pixel(30, 50) == white);

	// The focus ring is outside the rectangle, and false erases it with the background color
	paintBackground(0xFFFF);
	CHECK(DrawThemeFocusRect(&r, true) == noErr);
	CHECK(pixel(28, 50) != white && pixel(50, 28) != white && pixel(50, 50) == white && pixel(31, 50) == white);
	CHECK(DrawThemeFocusRect(&r, false) == noErr);
	CHECK(pixel(28, 50) == white && pixel(50, 28) == white);
	paintBackground(0x8000);
	RGBColor grayBack = { 0x8000, 0x8000, 0x8000 }, whiteBack = { 0xFFFF, 0xFFFF, 0xFFFF };
	RGBBackColor(&grayBack);
	UInt32 gray = pixel(28, 50);
	CHECK(DrawThemeFocusRect(&r, false) == noErr && pixel(28, 50) == gray && pixel(50, 50) == gray);

	// The generic well is a frame inside the rectangle; the center is white only when asked
	paintBackground(0x8000);
	CHECK(DrawThemeGenericWell(&r, kThemeStateActive, false) == noErr);
	CHECK_DARLING(pixel(30, 50) != gray && pixel(50, 50) == gray);
	CHECK(DrawThemeGenericWell(&r, kThemeStateActive, true) == noErr);
	CHECK_DARLING(pixel(50, 50) == white);
	paintBackground(0xFFFF);
	CHECK(DrawThemeGenericWell(&r, kThemeStatePressed, true) == noErr && pixel(30, 50) == white && pixel(50, 50) == white);

	RGBBackColor(&whiteBack);
	paintBackground(0xFFFF);
	CHECK(DrawThemeModelessDialogFrame(&r, kThemeStateActive) == noErr);
	CHECK_DARLING(pixel(30, 50) != white);
	CHECK(DrawThemeModelessDialogFrame(&r, 7) == paramErr);

	// The groups, separator, headers and placard draw inside the rectangle
	paintBackground(0xFFFF);
	CHECK(DrawThemePrimaryGroup(&r, kThemeStateActive) == noErr && pixel(30, 50) != white && pixel(29, 50) == white);
	paintBackground(0xFFFF);
	CHECK(DrawThemeSecondaryGroup(&r, kThemeStateDisabled) == noErr && pixel(30, 50) != white && pixel(29, 50) == white);
	CHECK(DrawThemePrimaryGroup(&r, kThemeStatePressed) == noErr);

	// Wider than tall is a horizontal line along the top row, taller than wide a vertical one along the left column
	paintBackground(0xFFFF);
	Rect wide = { 30, 30, 36, 70 }, tall = { 30, 80, 70, 86 };
	CHECK(DrawThemeSeparator(&wide, kThemeStateActive) == noErr);
	CHECK_DARLING(pixel(50, 30) != white && pixel(50, 33) == white);
	CHECK(DrawThemeSeparator(&tall, kThemeStateActive) == noErr);
	CHECK_DARLING(pixel(80, 50) != white && pixel(83, 50) == white);

	// The placard is lighter at the top than at the bottom (no vertical flip)
	paintBackground(0xFFFF);
	CHECK(DrawThemePlacard(&r, kThemeStateActive) == noErr);
	CHECK(pixel(50, 29) == white && brightness(50, 33) > brightness(50, 66));
	CHECK(DrawThemePlacard(&r, kThemeStatePressed) == noErr);

	// The window header has a line on its bottom row, the list view header does not
	paintBackground(0xFFFF);
	CHECK(DrawThemeWindowHeader(&r, kThemeStateActive) == noErr);
	CHECK_DARLING(pixel(50, 69) != white && brightness(50, 32) > brightness(50, 68));
	paintBackground(0xFFFF);
	CHECK(DrawThemeWindowListViewHeader(&r, kThemeStateActive) == noErr);
	CHECK_DARLING(pixel(50, 69) == white && pixel(50, 40) != white);
	CHECK(DrawThemeWindowListViewHeader(&r, kThemeStatePressed) == noErr);

	// Nothing is drawn outside the port's clip region, a region of two rectangles (an L) here
	RgnHandle arm = NewRgn(), leg = NewRgn(), ell = NewRgn();
	Rect armRect = { 30, 30, 50, 70 }, legRect = { 30, 30, 70, 50 };
	RectRgn(arm, &armRect);
	RectRgn(leg, &legRect);
	UnionRgn(arm, leg, ell);
	paintBackground(0xFFFF);
	SetClip(ell);
	CHECK(DrawThemePlacard(&r, kThemeStateActive) == noErr);
	CHECK(pixel(60, 40) != white && pixel(40, 60) != white && pixel(60, 60) == white && pixel(65, 65) == white);
	CHECK(DrawThemeFocusRect(&r, true) == noErr && pixel(60, 28) == white && pixel(28, 40) == white);
	// A rectangular clip cuts the draw at its edges
	paintBackground(0xFFFF);
	Rect cut = { 40, 40, 60, 60 };
	ClipRect(&cut);
	CHECK(DrawThemePlacard(&r, kThemeStateActive) == noErr);
	CHECK(pixel(50, 50) != white && pixel(40, 40) != white && pixel(59, 59) != white);
	CHECK(pixel(39, 50) == white && pixel(50, 39) == white && pixel(60, 50) == white && pixel(50, 60) == white);
	Rect everything = { -32000, -32000, 32000, 32000 };
	ClipRect(&everything);
	DisposeRgn(arm);
	DisposeRgn(leg);
	DisposeRgn(ell);

	// A rectangle at the top of the coordinate range does not wrap around: the margin is clamped, and the draw is clipped
	// by the port as usual (nothing of it is in the port, so nothing changes)
	paintBackground(0xFFFF);
	Rect edge = { -32768, 30, -32760, 70 };
	CHECK(DrawThemePlacard(&edge, kThemeStateActive) == noErr && DrawThemeFocusRect(&edge, true) == noErr);
	CHECK(pixel(50, 10) == white && pixel(50, 109) == white);

	testStates();
	testLooks();

	UnlockPixels(g_pix);
	DisposeGWorld(g_world);

	if (g_failures != 0)
	{
		printf("hitheme_appearance_draw: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS hitheme_appearance_draw\n");
	return 0;
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_draw\n");
	return 0;
}

#endif
