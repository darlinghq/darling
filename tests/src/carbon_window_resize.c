// This file is part of Darling.
// Copyright (C) 2026 Lubos Dolezel

// A window of the 32-bit Window Manager that changes size keeps what was drawn in it; what it gains is white, as the
// content of a new window, until the program draws it (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager,
// "SizeWindow"). Showing a window paints its content with its content color, over whatever was drawn in it while it was
// hidden (black-box observation on Mojave 10.14.4 i386). The window's pixels are read back from the window system. Needs a window system.

#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

extern CGWindowID _HIWindowGetCGSWindowID(WindowRef window);

static int failures;

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

// Lets the Event Manager flush what was drawn and the window system show it
static void settle(void)
{
	CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + 0.5;

	while (CFAbsoluteTimeGetCurrent() < end)
	{
		EventRecord event;

		WaitNextEvent(0, &event, 2, NULL);
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.02, false);
	}
}

// The window's content as the window system shows it: RGBA, the top row first
static unsigned char* copyContent(WindowRef window, int width, int height)
{
	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow,
		_HIWindowGetCGSWindowID(window), kCGWindowImageBoundsIgnoreFraming);

	if (!image || CGImageGetWidth(image) < (size_t) width || CGImageGetHeight(image) < (size_t) height)
	{
		if (image)
			CGImageRelease(image);
		return NULL;
	}

	unsigned char* pixels = calloc((size_t) width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
	// the content is at the bottom of the picture of the window
	CGContextSetBlendMode(context, kCGBlendModeCopy);
	CGContextDrawImage(context, CGRectMake(0, 0, CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(image);
	return pixels;
}

static int pixelIs(const unsigned char* pixels, int width, int x, int y, int red, int green, int blue)
{
	const unsigned char* p = pixels + ((size_t) y * width + x) * 4;
	int ok = abs(p[0] - red) <= 2 && abs(p[1] - green) <= 2 && abs(p[2] - blue) <= 2 && p[3] == 255;

	if (!ok)
		printf("pixel %d,%d is %02x%02x%02x/%02x\n", x, y, p[0], p[1], p[2], p[3]);
	return ok;
}

static void expectColors(WindowRef window, const char* what, int width, int height, int red, int green, int blue)
{
	unsigned char* pixels = copyContent(window, width, height);

	CHECK(pixels != NULL);
	if (!pixels)
		return;
	const int points[][2] = { { 20, 20 }, { 80, 20 }, { width - 5, height - 5 } };
	for (int i = 0; i < 3; i++)
	{
		if (!pixelIs(pixels, width, points[i][0], points[i][1], red, green, blue))
		{
			printf("FAIL %s\n", what);
			failures++;
		}
	}
	free(pixels);
}

int main(void)
{
	Rect bounds = { 100, 100, 200, 300 };
	// grown, shrunk, grown again
	const short sizes[][2] = { { 300, 160 }, { 120, 80 }, { 260, 140 } };
	const Rect spot = { 10, 10, 40, 60 };
	RGBColor red = { 0xFFFF, 0, 0 }, black = { 0, 0, 0 };
	Rect everything = { 0, 0, 2000, 2000 };
	WindowRef window = NULL;

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) == noErr);
	if (!window)
		return 1;
	SetPortWindowPort(window);
	RGBForeColor(&red);
	PaintRect(&spot);
	RGBForeColor(&black);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	ShowWindow(window);
	settle();
	expectColors(window, "shown", 200, 100, 255, 255, 255);
	SetPortWindowPort(window);
	RGBForeColor(&red);
	PaintRect(&spot);
	RGBForeColor(&black);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	settle();

	for (int i = 0; i < 3; i++)
	{
		int width = sizes[i][0], height = sizes[i][1];

		SizeWindow(window, width, height, false);
		settle();

		unsigned char* pixels = copyContent(window, width, height);
		CHECK(pixels != NULL);
		if (!pixels)
			break;
		CHECK(pixelIs(pixels, width, 20, 20, 255, 0, 0));
		CHECK(pixelIs(pixels, width, 80, 20, 255, 255, 255));
		CHECK(pixelIs(pixels, width, width - 5, height - 5, 255, 255, 255));
		free(pixels);
	}
	// Showing the window paints it again, with its content color, also over what was drawn while it was hidden
	RGBColor blue = { 0, 0, 0xFFFF };
	CHECK(SetWindowContentColor(window, &blue) == noErr);
	HideWindow(window);
	SetPortWindowPort(window);
	RGBForeColor(&red);
	PaintRect(&spot);
	RGBForeColor(&black);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	ShowWindow(window);
	ValidWindowRect(window, &everything);
	settle();
	expectColors(window, "shown again", 260, 140, 0, 0, 255);

	// what the window gains has the content color too
	SizeWindow(window, 300, 160, false);
	settle();
	expectColors(window, "grown with a content color", 300, 160, 0, 0, 255);

	DisposeWindow(window);
	printf("failures=%d\n", failures);
	return failures != 0;
}
