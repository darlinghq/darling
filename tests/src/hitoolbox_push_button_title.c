// Copyright (C) 2026 Lubos Dolezel
//
// The title of a push button (Carbon Control Manager). It is centred in the label rectangle of the button's theme
// metrics (HIThemeGetButtonContentBounds) and is not cut to that rectangle: the cut is a little wider (see the QUIRK
// below), so that a title that the label rectangle is a bit too narrow for, such as "Cancel" in the 60 point wide
// button of a dialog item list, is shown whole.
//   1. a title is drawn whole in a button whose label rectangle is narrower than the title but whose bounds are not;
//   2. QUIRK: a title that is too long for the button is cut at the label rectangle widened by 3 points on each side.
// The controls are drawn by sending kEventControlDraw to them with the context of a bitmap, read back as pixels.
// Needs a window system (X11 or Wayland) for the window the buttons belong to. The result is PASS or FAIL lines; the
// same measurements on macOS (10.14 and later, 64-bit) give the numbers the QUIRK check pins.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// The dark pixels of the title of a push button of the given width and a height of 20, drawn in a bitmap: the first
// and the last column that has one, in the columns that are inside the button's frame
static int inkColumns(WindowRef window, CFStringRef title, int width, int* first, int* last)
{
	ControlRef button = NULL;
	Rect rect = { 10, 10, 30, (SInt16) (10 + width) };
	const int height = 20;
	unsigned char* pixels = calloc((size_t) width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = pixels ? CGBitmapContextCreate(pixels, width, height, 8, (size_t) width * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast) : NULL;
	EventRef event = NULL;
	int found = 0;

	CGColorSpaceRelease(space);
	if (!ctx || CreatePushButtonControl(window, &rect, title, &button) != noErr)
	{
		free(pixels);
		if (ctx)
			CGContextRelease(ctx);
		return 0;
	}
	CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
	CGContextFillRect(ctx, CGRectMake(0, 0, width, height));
	// the context of a view has its origin at the top left
	CGContextTranslateCTM(ctx, 0, height);
	CGContextScaleCTM(ctx, 1, -1);
	if (CreateEvent(NULL, kEventClassControl, kEventControlDraw, 0, kEventAttributeNone, &event) == noErr)
	{
		ControlPartCode part = kControlEntireControl;

		SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(button), &button);
		SetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
		SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
		SendEventToEventTarget(event, GetControlEventTarget(button));
		ReleaseEvent(event);
	}
	*first = width;
	*last = -1;
	for (int y = 4; y < height - 4; y++)
	{
		for (int x = 3; x < width - 3; x++)
		{
			const unsigned char* p = pixels + ((size_t) y * width + x) * 4;

			// premultiplied: the colour of an opaque dark pixel is dark
			if (p[3] > 200 && (p[0] + p[1] + p[2]) / 3 < 140)
			{
				if (x < *first)
					*first = x;
				if (x > *last)
					*last = x;
				found = 1;
			}
		}
	}
#ifdef __LP64__
	HIViewRemoveFromSuperview(button);
	CFRelease(button);
#else
	DisposeControl(button);
#endif
	CGContextRelease(ctx);
	free(pixels);
	return found;
}

static void test_title_shown_whole(WindowRef window)
{
	int firstWide, lastWide, first, last;

	CHECK(inkColumns(window, CFSTR("Cancel"), 100, &firstWide, &lastWide));
	CHECK(inkColumns(window, CFSTR("Cancel"), 60, &first, &last));
	// the label rectangle of a 60 point button is narrower than the title ...
	{
		HIRect bounds = CGRectMake(0, 0, 60, 20), label;
		HIThemeButtonDrawInfo info = { 0, kThemeStateActive, kThemeButtonOff, kThemeAdornmentNone };

		info.kind = kThemePushButton;
		CHECK(HIThemeGetButtonContentBounds(&bounds, &info, &label) == noErr);
		CHECK(lastWide - firstWide + 1 > label.size.width);
	}
	// ... and the title is the same width as in the wide button: nothing of it is cut
	CHECK(last - first + 1 == lastWide - firstWide + 1);
}

// QUIRK: the title of a push button is cut at the label rectangle widened by 3 points on each side. Not documented.
// Evidence: black-box observation on macOS 26.7.3 (64-bit, tier 2): a 20 point high button of 40, 60, 80, 100 and 130
// points with a title too long for any of them shows ink from 9 points from its left edge to 10 from its right edge,
// while HIThemeGetButtonContentBounds gives a label rectangle from 12 to 12 points from the edges; the same at a
// height of 21 and 22, where the label rectangle is 14 points from the edges and the ink 11 and 12.
// Test: test_quirk_push_button_title_cut_outset
static void test_quirk_push_button_title_cut_outset(WindowRef window)
{
	int first, last;
	HIRect bounds = CGRectMake(0, 0, 60, 20), label;
	HIThemeButtonDrawInfo info = { 0, kThemeStateActive, kThemeButtonOff, kThemeAdornmentNone };

	info.kind = kThemePushButton;
	CHECK(HIThemeGetButtonContentBounds(&bounds, &info, &label) == noErr);
	CHECK(inkColumns(window, CFSTR("WWWWWWWWWWWWWWWWWWWWWWWW"), 60, &first, &last));
	CHECK(first >= (int) label.origin.x - 3 - 1 && first <= (int) label.origin.x - 3 + 1);
	CHECK(last >= (int) (label.origin.x + label.size.width) + 3 - 2 && last <= (int) (label.origin.x + label.size.width) + 3 + 1);
}

int main(void)
{
	WindowRef window = NULL;
	Rect bounds = { 300, 700, 400, 900 };
	WindowAttributes attributes = kWindowNoUpdatesAttribute | kWindowStandardHandlerAttribute;
	ControlRef root = NULL;

#ifdef __LP64__
	attributes |= kWindowCompositingAttribute;
#endif
	if (CreateNewWindow(kFloatingWindowClass, attributes, &bounds, &window) != noErr)
	{
		printf("SKIP hitoolbox_push_button_title (no window)\n");
		return 0;
	}
#ifndef __LP64__
	CreateRootControl(window, &root);
#endif
	(void) root;
	test_title_shown_whole(window);
	test_quirk_push_button_title_cut_outset(window);
	DisposeWindow(window);
	if (g_failures)
	{
		printf("FAIL hitoolbox_push_button_title (%d)\n", g_failures);
		return 1;
	}
	printf("PASS hitoolbox_push_button_title\n");
	return 0;
}
