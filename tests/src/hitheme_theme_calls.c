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

// The Appearance Manager's text, shape, track, window and colour calls (Appearance Manager Reference, Carbon), each
// drawn into an offscreen graphics world. Not compiled by CI: run by hand under Darling.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

#ifndef __LP64__

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

// Darling's own behaviour where Mac OS X 10.14.4 differs or crashes; the checks run in Darling only
static Boolean underDarling(void)
{
	return access("/Volumes/SystemRoot", F_OK) == 0;
}
#define CHECK_DARLING(cond) do { if (underDarling()) CHECK(cond); } while (0)

static int g_labels;

static void tabLabel(const Rect *bounds, ThemeTabStyle style, ThemeTabDirection direction, SInt16 depth,
	Boolean color, UInt32 data)
{
	if (bounds->right > bounds->left && data == 7)
		g_labels++;
}

static void windowTitle(const Rect *bounds, SInt16 depth, Boolean color, UInt32 data)
{
	if (bounds->right > bounds->left && data == 8)
		g_labels++;
}

static void testText(void)
{
	static const ThemeFontID fonts[] = { kThemeSystemFont, kThemeSmallSystemFont, kThemeSmallEmphasizedSystemFont,
		kThemeViewsFont, kThemeEmphasizedSystemFont, kThemeApplicationFont, kThemeLabelFont };
	CFStringRef text = CFSTR("A rather long line of theme text");
	for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; i++)
	{
		Str255 name;
		SInt16 size = 0, baseline = 0;
		Style style;
		Point extent = { 0, 0 };
		CHECK(GetThemeFont(fonts[i], smSystemScript, name, &size, &style) == noErr && name[0] > 0 && size > 0);
		CHECK(UseThemeFont(fonts[i], smSystemScript) == noErr);
		CHECK(GetThemeTextDimensions(text, fonts[i], kThemeStateActive, false, &extent, &baseline) == noErr);
		CHECK(extent.h > 0 && extent.v > 0 && baseline < 0);

		Point wrapped = { 0, extent.h / 2 };
		CHECK(GetThemeTextDimensions(text, fonts[i], kThemeStateActive, true, &wrapped, NULL) == noErr);
		CHECK(wrapped.h == extent.h / 2 && wrapped.v > extent.v);

		Rect box = { 10, 10, 190, 190 };
		CHECK(DrawThemeTextBox(text, fonts[i], kThemeStateActive, true, &box, teJustCenter, NULL) == noErr);

		CFMutableStringRef copy = CFStringCreateMutableCopy(NULL, 0, text);
		Boolean truncated = false;
		CHECK(TruncateThemeText(copy, fonts[i], kThemeStateActive, extent.h / 2, truncMiddle, &truncated) == noErr);
		Point cut = { 0, 0 };
		CHECK(truncated && CFStringGetLength(copy) < CFStringGetLength(text));
		CHECK(GetThemeTextDimensions(copy, fonts[i], kThemeStateActive, false, &cut, NULL) == noErr);
		// macOS 10.14.4 may leave the result one point over the limit
		CHECK(cut.h <= extent.h / 2 + 1);
		CHECK(TruncateThemeText(copy, fonts[i], kThemeStateActive, 1000, truncEnd, &truncated) == noErr && !truncated);
		CFRelease(copy);

		Rect outset = { 1, 1, 1, 1 };
		CHECK(GetThemeTextShadowOutset(fonts[i], kThemeStateActive, &outset) == noErr && outset.top == 0);
	}
}

static void testColors(void)
{
	RGBColor color;
	CHECK(GetThemeBrushAsColor(kThemeBrushDialogBackgroundActive, 32, true, &color) == noErr);
	CHECK(GetThemeBrushAsColor(1000, 32, true, &color) != noErr);
	CHECK(GetThemeTextColor(kThemeTextColorDialogActive, 32, true, &color) == noErr);
	CHECK(GetThemeTextColor(1000, 32, true, &color) != noErr);
	CHECK(SetAnimatedThemeCursor(kThemeWatchCursor, 1) == noErr);
	CHECK(SetAnimatedThemeCursor(kThemeArrowCursor, 1) == themeBadCursorIndexErr);
}

static void testShapes(void)
{
	Rect r = { 40, 40, 61, 140 };
	CHECK(DrawThemeTab(&r, kThemeTabFront, kThemeTabNorth, tabLabel, 7) == noErr && g_labels == 1);
	CHECK(DrawThemeTabPane(&r, kThemeStateActive) == noErr);
	CHECK(DrawThemeTabPane(&r, kThemeStatePressed) == paramErr);
	CHECK(DrawThemeTabPane(&r, kThemeStateRollover) == noErr);
	RgnHandle region = NewRgn();
	CHECK(GetThemeTabRegion(&r, kThemeTabFront, kThemeTabNorth, region) == noErr && !EmptyRgn(region));
	CHECK(DrawThemePopupArrow(&r, kThemeArrowDown, kThemeArrow7pt, kThemeStateActive, NULL, 0) == noErr);
	CHECK(DrawThemeChasingArrows(&r, 3, kThemeStateActive, NULL, 0) == noErr);
	CHECK(DrawThemeWindowHeader(&r, kThemeStateActive) == noErr);
	CHECK(DrawThemeWindowListViewHeader(&r, kThemeStateActive) == noErr);

	Rect content = { 60, 40, 160, 160 };
	ThemeWindowMetrics metrics = { sizeof metrics, 14, 50, 0, 0, 0 };
	ThemeWindowAttributes attributes = kThemeWindowHasCloseBox | kThemeWindowHasTitleText;
	g_labels = 0;
	CHECK(DrawThemeWindowFrame(kThemeDocumentWindow, &content, kThemeStateActive, &metrics, attributes, windowTitle, 8)
		== noErr);
	// Mac OS X 10.14.4 does not call the title function
	CHECK_DARLING(g_labels == 1);
	CHECK(DrawThemeTitleBarWidget(kThemeDocumentWindow, &content, kThemeStatePressed, &metrics, attributes,
		kThemeWidgetCloseBox) == noErr);
	Point corner = { 180, 180 };
	CHECK(DrawThemeStandaloneGrowBox(corner, kThemeGrowRight | kThemeGrowDown, false, kThemeStateActive) == noErr);
	// Mac OS X 10.14.4 gives resNotFound for the small one
	CHECK_DARLING(DrawThemeStandaloneNoGrowBox(corner, kThemeGrowRight | kThemeGrowDown, true, kThemeStateInactive) == noErr);
	DisposeRgn(region);
}

static void testTrack(ThemeTrackKind kind, const Rect *bounds)
{
	ThemeTrackDrawInfo info = { 0 };
	info.kind = kind;
	info.bounds = *bounds;
	info.min = 0;
	info.max = 100;
	info.value = 50;
	info.attributes = kThemeTrackHorizontal | kThemeTrackShowThumb;
	info.enableState = kThemeTrackActive;
	if (kind == kThemeScrollBarMedium)
		info.trackInfo.scrollbar.viewsize = 20;

	CHECK(DrawThemeTrack(&info, NULL, NULL, 0) == noErr);
	CHECK(DrawThemeTrackTickMarks(&info, 5, NULL, 0) == noErr);
	Rect track;
	CHECK(GetThemeTrackBounds(&info, &track) == noErr);
	// Mac OS X 10.14.4 bounds reach 3 past the ends of the proposed rectangle
	CHECK_DARLING(track.left >= bounds->left && track.top >= bounds->top && track.right <= bounds->right
		&& track.bottom <= bounds->bottom && track.right > track.left);
	CHECK(track.right > track.left);
	RgnHandle thumb = NewRgn();
	Rect box;
	CHECK(GetThemeTrackThumbRgn(&info, thumb) == noErr && !EmptyRgn(thumb));
	GetRegionBounds(thumb, &box);
	Point middle = { (box.top + box.bottom) / 2, (box.left + box.right) / 2 };
	AppearancePartCode part = 0;
	CHECK(HitTestThemeTrack(&info, middle, &part) && part == kAppearancePartIndicator);
	Point outside = { bounds->bottom + 40, bounds->left };
	CHECK(!HitTestThemeTrack(&info, outside, &part) && part == 0);
	DisposeRgn(thumb);
}

static void testScrollBar(void)
{
	Rect bar = { 100, 10, 115, 190 }, track, drawn;
	CHECK(GetThemeScrollBarTrackRect(&bar, kThemeTrackActive, 0, true, &track) == noErr);
	// Mac OS X 10.14.4 gives the whole bar
	CHECK_DARLING(track.left > bar.left && track.right < bar.right);
	CHECK(DrawThemeScrollBarArrows(&bar, kThemeTrackActive, 0, true, &drawn) == noErr);
	CHECK(EqualRect(&track, &drawn));
}

int main(void)
{
	GWorldPtr world;
	Rect bounds = { 0, 0, 200, 200 };
	if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	LockPixels(GetGWorldPixMap(world));
	SetGWorld(world, NULL);
	EraseRect(&bounds);

	testText();
	testColors();
	testShapes();
	Rect slider = { 130, 20, 151, 180 }, scroll = { 160, 20, 175, 180 };
	testTrack(kThemeSliderMedium, &slider);
	testTrack(kThemeScrollBarMedium, &scroll);
	testScrollBar();

	DisposeGWorld(world);
	if (g_failures)
		return 1;
	puts("PASS");
	return 0;
}

#else

int main(void)
{
	puts("SKIP: 32-bit only");
	return 0;
}

#endif
