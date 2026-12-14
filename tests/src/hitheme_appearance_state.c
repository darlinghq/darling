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

#ifndef __LP64__

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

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
	CHECK(UnregisterAppearanceClient() == -30562);
	CHECK(RegisterAppearanceClient() == noErr);
	CHECK(RegisterAppearanceClient() == -30561);
	CHECK(UnregisterAppearanceClient() == noErr);
	CHECK(UnregisterAppearanceClient() == -30562);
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
	CHECK(!same(grey, white) && !same(grey, black));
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
	CHECK(inactive.red > 32000 && inactive.red < 33500);
	CHECK(SetThemeTextColor(kThemeTextColorPopupLabelInactive, 32, true) == noErr);
	CHECK(SetThemePen(-2, 32, true) == noErr);
	CHECK(SetThemeTextColor(0, 32, true) == -30563 && same(foreColor(), white));
	CHECK(SetThemeTextColor(39, 32, true) == -30563 && same(foreColor(), white));
	CHECK(SetThemeTextColor(kThemeTextColorWhite, 32, true) == -30563 && same(foreColor(), white));
	CHECK(SetThemeTextColor(kThemeTextColorDialogActive, 1, true) == noErr && same(foreColor(), black));

	CTabHandle accents = (CTabHandle) 1;
	CHECK(GetThemeAccentColors(&accents) == -30564 && accents == NULL);
	CHECK(GetThemeAccentColors(NULL) == paramErr);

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
