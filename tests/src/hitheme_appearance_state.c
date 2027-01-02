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

// The state and colour calls of Appearance 1.0.1 (Inside Macintosh: Mac OS 8 Toolbox Reference, Appearance Manager):
// Register and Unregister give noErr and then appearanceProcessRegisteredErr (-30561) or
// appearanceProcessNotRegisteredErr (-30562); a bad brush (-30560) or text color (-30563) leaves the port's colour
// alone; the accent colors are appearanceThemeHasNoAccents (-30564). Not compiled by CI: run by hand under Darling.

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

static int same(RGBColor a, RGBColor b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

static RGBColor foreColor(void)
{
	RGBColor c;
	GetForeColor(&c);
	return c;
}

static RGBColor backColor(void)
{
	RGBColor c;
	GetBackColor(&c);
	return c;
}

int main(void)
{
	// Where Mac OS X 10.14.4 differs from the reference (registration, text colors past 38, accent colors, the grey of
	// brush 1), the reference is checked in Darling only
	CHECK_DARLING(UnregisterAppearanceClient() == -30562);
	CHECK(RegisterAppearanceClient() == noErr);
	CHECK_DARLING(RegisterAppearanceClient() == -30561);
	CHECK(UnregisterAppearanceClient() == noErr);
	CHECK_DARLING(UnregisterAppearanceClient() == -30562);
	CHECK(RegisterAppearanceClient() == noErr);

	Rect bounds = { 100, 100, 300, 300 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window != NULL);
	if (window == NULL)
		return 1;
	SetPort(GetWindowPort(window));

	RGBColor black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };

	// Brush -1 is black, -2 white, in any depth
	CHECK(SetThemePen(-1, 32, true) == noErr && same(foreColor(), black));
	CHECK(SetThemePen(-2, 32, true) == noErr && same(foreColor(), white));
	CHECK(SetThemeBackground(-1, 8, true) == noErr && same(backColor(), black));
	CHECK(SetThemeBackground(-2, 8, true) == noErr && same(backColor(), white));

	// A bad brush gives -30560 and leaves the colour
	CHECK(SetThemePen(0, 32, true) == -30560 && same(foreColor(), white));
	CHECK(SetThemePen(999, 32, true) == -30560 && same(foreColor(), white));
	CHECK(SetThemeBackground(0, 32, true) == -30560 && same(backColor(), white));
	CHECK(SetThemeBackground(999, 32, true) == -30560 && same(backColor(), white));

	// Brush 1 is a light grey: it stays grey in colour and turns white at depth 1 or 2 or on a device that is not color
	CHECK(SetThemePen(1, 32, true) == noErr);
	RGBColor grey = foreColor();
	CHECK_DARLING(!same(grey, white) && !same(grey, black));
	CHECK(SetThemePen(1, 2, true) == noErr && same(foreColor(), white));
	CHECK(SetThemePen(1, 1, true) == noErr && same(foreColor(), white));
	CHECK(SetThemePen(1, 32, false) == noErr && same(foreColor(), white));
	CHECK(SetThemePen(-1, 1, true) == noErr && same(foreColor(), black));

	// Text colors 1 to 38; 0, 39 and black and white are not Appearance 1.0.1 text colors
	CHECK(SetThemePen(-2, 32, true) == noErr);
	CHECK(SetThemeTextColor(kThemeTextColorDialogActive, 32, true) == noErr && !same(foreColor(), white));
	// Inactive text is black at 50%: over white that is a mid gray (32768 of 65535), not black
	CHECK(SetThemeTextColor(kThemeTextColorDialogInactive, 32, true) == noErr);
	RGBColor inactive = foreColor();
	CHECK(inactive.red == inactive.green && inactive.green == inactive.blue);
	CHECK_DARLING(inactive.red > 32000 && inactive.red < 33500);
	CHECK(SetThemeTextColor(kThemeTextColorPopupLabelInactive, 32, true) == noErr);
	CHECK(SetThemePen(-2, 32, true) == noErr);
	CHECK(SetThemeTextColor(0, 32, true) == -30563 && same(foreColor(), white));
	CHECK_DARLING(SetThemeTextColor(39, 32, true) == -30563 && same(foreColor(), white));
	CHECK_DARLING(SetThemeTextColor(kThemeTextColorWhite, 32, true) == -30563 && same(foreColor(), white));
	CHECK(SetThemeTextColor(kThemeTextColorDialogActive, 1, true) == noErr && same(foreColor(), black));

	CTabHandle accents = (CTabHandle) 1;
	CHECK_DARLING(GetThemeAccentColors(&accents) == -30564 && accents == NULL);
	CHECK_DARLING(GetThemeAccentColors(NULL) == paramErr);

	// GetThemeDrawingState / SetThemeDrawingState / DisposeThemeDrawingState / NormalizeThemeDrawingState (the reference, Appearance
	// Manager): the state of the port is saved, what a Theme call did is undone by putting it back, and Normalize gives the
	// default state: a white background, a black pen of 1 by 1 pixel, patCopy, text mode srcOr.
	{
		RGBColor red = { 0xFFFF, 0, 0 }, blue = { 0, 0, 0xFFFF }, got;
		ThemeDrawingState state = NULL;
		PenState pen;

		RGBForeColor(&red);
		RGBBackColor(&blue);
		PenSize(4, 3);
		TextMode(srcXor);
		CHECK_DARLING(GetThemeDrawingState(NULL) == paramErr);
		CHECK(GetThemeDrawingState(&state) == noErr && state != NULL);
		CHECK(NormalizeThemeDrawingState() == noErr);
		GetForeColor(&got);
		CHECK(got.red == 0 && got.green == 0 && got.blue == 0);
		GetBackColor(&got);
		CHECK(got.red == 0xFFFF && got.green == 0xFFFF && got.blue == 0xFFFF);
		GetPenState(&pen);
		CHECK(pen.pnSize.h == 1 && pen.pnSize.v == 1 && pen.pnMode == patCopy);
		CHECK(GetPortTextMode(GetWindowPort(window)) == srcOr);
		CHECK(SetThemeDrawingState(state, true) == noErr);
		GetForeColor(&got);
		CHECK(same(got, red));
		GetBackColor(&got);
		CHECK(same(got, blue));
		GetPenState(&pen);
		CHECK(pen.pnSize.h == 4 && pen.pnSize.v == 3);
		CHECK(GetPortTextMode(GetWindowPort(window)) == srcXor);
		CHECK_DARLING(SetThemeDrawingState(NULL, false) == paramErr && DisposeThemeDrawingState(NULL) == paramErr);
		NormalizeThemeDrawingState();
	}

	DisposeWindow(window);

	if (g_failures != 0)
	{
		printf("hitheme_appearance_state: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS hitheme_appearance_state\n");
	return 0;
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_state\n");
	return 0;
}

#endif
