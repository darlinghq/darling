// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

int main(void)
{
	ProcessSerialNumber self = { 0, kCurrentProcess };
	ThemeScrollBarThumbStyle thumb;
	ThemeScrollBarArrowStyle arrows;
	ThemeCheckBoxStyle check;
	Collection settings = NewCollection();

	if (RegisterAppearanceClient() == noErr)
	{
		CHECK(IsAppearanceClient(&self));
		CHECK(UnregisterAppearanceClient() == noErr);
		CHECK(!IsAppearanceClient(&self));
	}
	CHECK(GetThemeScrollBarThumbStyle(&thumb) == noErr);
	CHECK(GetThemeScrollBarArrowStyle(&arrows) == noErr);
	CHECK(GetThemeCheckBoxStyle(&check) == noErr);
	CHECK(GetThemeScrollBarThumbStyle(NULL) != noErr);
	CHECK(GetThemeScrollBarArrowStyle(NULL) != noErr);
	CHECK(GetThemeCheckBoxStyle(NULL) != noErr);
	CHECK(settings && GetTheme(settings) == noErr);
	if (settings)
		DisposeCollection(settings);
	CHECK(!IsValidAppearanceFileType('TEXT'));
	CHECK(SetTheme(NULL) != noErr);
	CHECK(IterateThemes(NULL, NULL) != noErr);
	CHECK(PlayThemeSound(0) != noErr);
	CHECK(BeginThemeDragSound(0) != noErr);
	EndThemeDragSound();

	const Rect box = { 10, 10, 30, 180 };
	ThemeTrackDrawInfo track = { 0 };
	track.kind = kThemeSliderMedium;
	track.bounds = box;
	track.min = 0;
	track.max = 100;
	track.value = 50;
	track.attributes = kThemeTrackHorizontal | kThemeTrackShowThumb;
	track.enableState = kThemeTrackActive;
	RgnHandle region = NewRgn();
	Rect bounds;
	SInt32 position = 0, value = 0;

	CHECK(GetThemeTrackDragRect(&track, &bounds) == noErr);
	CHECK(GetThemeTrackThumbPositionFromOffset(&track, (Point) { 0, 0 }, &position) == noErr);
	CHECK(GetThemeTrackLiveValue(&track, position, &value) == noErr && value >= 0 && value <= 100);
	if (region)
	{
		CHECK(GetThemeTrackThumbRgn(&track, region) == noErr);
		CHECK(GetThemeTrackThumbPositionFromRegion(&track, region, &position) == noErr);
		CHECK(GetThemeTrackLiveValue(&track, position, &value) == noErr && value >= 0 && value <= 100);
	}
	value = 0;
	CHECK(GetThemeTrackLiveValue(&track, -1, &value) == paramErr && value == 50);
	CHECK(!HitTestThemeScrollBarArrows(&box, kThemeTrackActive, 0, true, (Point) { -1, -1 }, &bounds, NULL));

	ThemeButtonDrawInfo button = { kThemeStateActive, kThemeButtonOff, kThemeAdornmentNone };

	CHECK(GetThemeButtonContentBounds(&box, kThemePushButton, &button, &bounds) == noErr);
	CHECK(bounds.left >= box.left && bounds.right <= box.right);
	CHECK(GetThemeButtonBackgroundBounds(&box, kThemePushButton, &button, &bounds) == noErr);
	CHECK(!EmptyRect(&bounds));
	if (region)
		CHECK(GetThemeButtonRegion(&box, kThemePushButton, &button, region) == noErr && !EmptyRgn(region));
	CHECK(GetThemeStandaloneGrowBoxBounds((Point) { 10, 20 }, kThemeGrowRight | kThemeGrowDown, false, &bounds) == noErr);
	CHECK(!EmptyRect(&bounds));

	ThemeWindowMetrics metrics = { sizeof(metrics), 18, 30, 0, 0, 0 };
	AppearanceRegionCode part;
	const Rect content = { 50, 50, 240, 430 };

	if (region)
	{
		CHECK(GetThemeWindowRegion(kThemeDocumentWindow, &content, kThemeStateActive, &metrics, 0,
			kWindowContentRgn, region) == noErr);
		CHECK(PtInRgn((Point) { 80, 80 }, region));
		DisposeRgn(region);
	}
	CHECK(GetThemeWindowRegionHit(kThemeDocumentWindow, &content, kThemeStateActive, &metrics, 0,
		(Point) { 80, 80 }, &part));
	CHECK(part == kWindowContentRgn);

	GWorldPtr offscreen = NULL, saved = NULL;
	GDHandle device = NULL;
	Rect pixels = { 0, 0, 300, 450 };

	CHECK(NewGWorld(&offscreen, 32, &pixels, NULL, NULL, 0) == noErr && offscreen);
	if (offscreen)
	{
		GetGWorld(&saved, &device);
		SetGWorld(offscreen, NULL);
		CHECK(DrawThemeTickMark(&box, kThemeStateActive) == noErr);
		CHECK(DrawThemeScrollBarDelimiters(kThemeDocumentWindow, &content, kThemeStateActive, 0) == noErr);
		SetGWorld(saved, device);
		DisposeGWorld(offscreen);
	}

	if (!failures)
		puts("PASS carbon_cb_appearance");
	return failures != 0;
}
