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

// The two Appearance Manager calls a classic program imports by name: RegisterAppearanceClient gives noErr once and
// appearanceProcessRegisteredErr (-30561) after that; SetThemeWindowBackground gives appearanceBadBrushIndexErr
// (-30560) for brush 0 and for an unknown brush and then leaves the window's brush alone (Inside Macintosh: Mac OS 8
// Toolbox Reference, Appearance Manager, "Updated for Appearance 1.0.2").

#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__

CGColorRef _HIWindowCopyBackgroundColor(WindowRef window);

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Whether the window's background is the colour of the brush
static int backgroundIs(WindowRef window, ThemeBrush brush)
{
	CGColorRef have = _HIWindowCopyBackgroundColor(window);
	CGColorRef want = NULL;
	int same = 0;
	if (HIThemeBrushCreateCGColor(brush, &want) == noErr && have != NULL)
		same = CGColorEqualToColor(have, want);
	CGColorRelease(have);
	CGColorRelease(want);
	return same;
}

int main(void)
{
	CHECK(RegisterAppearanceClient() == noErr);
	CHECK(RegisterAppearanceClient() == -30561);
	CHECK(RegisterAppearanceClient() == -30561);

	Rect bounds = { 100, 100, 300, 300 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr && window != NULL);
	if (window == NULL)
		return 1;

	CHECK(SetThemeWindowBackground(window, 1, true) == noErr);
	CHECK(backgroundIs(window, 1));
	CHECK(SetThemeWindowBackground(window, 0, true) == -30560);
	CHECK(backgroundIs(window, 1));
	CHECK(SetThemeWindowBackground(window, 999, false) == -30560);
	CHECK(backgroundIs(window, 1));
	// -1 and -2 are the black and the white brush
	CHECK(SetThemeWindowBackground(window, -1, false) == noErr);
	CHECK(backgroundIs(window, -1));
	CHECK(SetThemeWindowBackground(window, -2, false) == noErr);
	CHECK(backgroundIs(window, -2));

	DisposeWindow(window);
	CHECK(SetThemeWindowBackground(window, 1, false) == errInvalidWindowPtr);

	if (g_failures != 0)
	{
		printf("hitheme_appearance_classic: %d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS hitheme_appearance_classic\n");
	return 0;
}

#else

int main(void)
{
	printf("PASS hitheme_appearance_classic\n");
	return 0;
}

#endif
