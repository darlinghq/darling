// Copyright (C) 2026 Lubos Dolezel
// A program for 32-bit PowerPC (Mac OS X 10.5) that asks the window server about the displays, the pointer and the
// windows through the ppc slice of CoreGraphics, which reaches the X server through the ppc slice of its X11 backend
// and the wrappers of Xlib and its extensions, or the Wayland compositor through that of its Wayland backend and the
// wrappers of libwayland-client, libwayland-cursor and libxkbcommon (DARLING_APPKIT_BACKEND=wayland, WAYLAND_DISPLAY).
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc) with DISPLAY naming an X server whose screen is <width>x<height>:
// `darling shell env DISPLAY=:102 <program> 1280 1024 [<owner>]` prints a line for each check and "PASS". With
// <owner>, a window whose owner name (the class of its WM_CLASS) is <owner> must be listed. Only windows of Darling
// processes are listed, so that is a window of another Darling program that is open meanwhile, such as the i386 AppKit
// test's (tests/mldr/i386_appkit_window.c, owner name "i386_appkit_window", open for two seconds).
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(cond, ...) do { \
		printf("%s: ", (cond) ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!(cond)) failures++; \
	} while (0)

static CGPoint pointerLocation(void)
{
	CGEventRef event = CGEventCreate(NULL);
	CGPoint location = CGEventGetLocation(event);
	CFRelease(event);
	return location;
}

int main(int argc, char** argv)
{
	if (argc != 3 && argc != 4) {
		fprintf(stderr, "usage: %s <screen width> <screen height> [<window owner>]\n", argv[0]);
		return 2;
	}
	const size_t width = strtoul(argv[1], NULL, 10), height = strtoul(argv[2], NULL, 10);

	CGDirectDisplayID main = CGMainDisplayID();
	CHECK(main != kCGNullDirectDisplay, "CGMainDisplayID (%u)", (unsigned) main);

	CGDirectDisplayID displays[8];
	CGDisplayCount count = 0;
	CGError error = CGGetActiveDisplayList(8, displays, &count);
	int mainListed = 0;
	for (CGDisplayCount i = 0; i < count; i++)
		mainListed |= displays[i] == main;
	CHECK(error == kCGErrorSuccess && count >= 1 && mainListed, "CGGetActiveDisplayList has the main display (%d, %u)",
		(int) error, (unsigned) count);

	CGRect bounds = CGDisplayBounds(main);
	CHECK(bounds.origin.x == 0 && bounds.origin.y == 0 && bounds.size.width == width && bounds.size.height == height,
		"CGDisplayBounds is the screen (%g,%g %gx%g)", bounds.origin.x, bounds.origin.y, bounds.size.width,
		bounds.size.height);
	CHECK(CGDisplayPixelsWide(main) == width && CGDisplayPixelsHigh(main) == height,
		"CGDisplayPixelsWide and CGDisplayPixelsHigh (%zu x %zu)", CGDisplayPixelsWide(main),
		CGDisplayPixelsHigh(main));

	CGDirectDisplayID atPoint = kCGNullDirectDisplay;
	count = 0;
	error = CGGetDisplaysWithPoint(CGPointMake(width / 2, height / 2), 1, &atPoint, &count);
	CHECK(error == kCGErrorSuccess && count == 1 && atPoint == main, "CGGetDisplaysWithPoint of the centre (%d, %u)",
		(int) error, (unsigned) count);

	// The pointer is moved by the window server, and an event made afterwards carries its new location. A Wayland client
	// is not told where the pointer is (CGEventGetLocation() has no value: not a finite one), so these two are for X11.
	CGPoint target = CGPointMake(width / 4 + 3, height / 3 + 5);
	error = CGWarpMouseCursorPosition(target);
	CGPoint location = pointerLocation();
	const int pointerKnown = location.x < 1e30f && location.y < 1e30f;
	if (pointerKnown) {
		CHECK(error == kCGErrorSuccess && location.x == target.x && location.y == target.y,
			"CGWarpMouseCursorPosition then CGEventGetLocation (%d, %g,%g)", (int) error, location.x, location.y);
		target = CGPointMake(width - 10, 12);
		CGWarpMouseCursorPosition(target);
		location = pointerLocation();
		CHECK(location.x == target.x && location.y == target.y, "a second warp, near the top right (%g,%g)", location.x,
			location.y);
	} else {
		printf("skip: the window server does not report the pointer position\n");
	}

	CFArrayRef windows = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID);
	CHECK(windows != NULL, "CGWindowListCopyWindowInfo (%ld windows)", windows ? (long) CFArrayGetCount(windows) : -1L);
	if (windows != NULL) {
		int described = 1, ownerFound = 0;
		CFStringRef owner = argc == 4 ? CFStringCreateWithCString(NULL, argv[3], kCFStringEncodingUTF8) : NULL;
		for (CFIndex i = 0; i < CFArrayGetCount(windows); i++) {
			CFDictionaryRef window = (CFDictionaryRef) CFArrayGetValueAtIndex(windows, i);
			described &= CFDictionaryGetValue(window, kCGWindowNumber) != NULL
				&& CFDictionaryGetValue(window, kCGWindowLayer) != NULL
				&& CFDictionaryGetValue(window, kCGWindowBounds) != NULL;
			CFStringRef name = (CFStringRef) CFDictionaryGetValue(window, kCGWindowOwnerName);
			if (owner != NULL && name != NULL && CFEqual(name, owner))
				ownerFound = 1;
		}
		CHECK(described, "every window has a number, a layer and bounds");
		if (owner != NULL) {
			CHECK(ownerFound, "a window of %s is listed", argv[3]);
			CFRelease(owner);
		}
		CFRelease(windows);
	}

	if (failures == 0)
		printf("PASS\n");
	else
		printf("%d FAILED\n", failures);
	return failures != 0;
}
