// This file is part of Darling.
// Copyright (C) 2026 Lubos Dolezel

// A window that is shown, or given a new size, has its content painted with its background by the Window Manager, also
// when the program declares the content valid and draws nothing. Black-box observation on Mojave 10.14.4 x86_64: a
// compositing document window is white. The window's pixels are read back from the window system. Needs a window system.

#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

extern CGWindowID _HIWindowGetCGSWindowID(WindowRef window);

static int failures;

// Runs the main run loop only: no update or activation reaches the window through the event queue
static void settle(void)
{
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.6, false);
}

// Whether the middle and the corners of the content are white
static void expectWhite(WindowRef window, const char* what, int width, int height)
{
	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow,
		_HIWindowGetCGSWindowID(window), kCGWindowImageBoundsIgnoreFraming);

	if (!image || CGImageGetWidth(image) < (size_t) width || CGImageGetHeight(image) < (size_t) height)
	{
		printf("FAIL %s: no picture of the window\n", what);
		failures++;
		if (image)
			CGImageRelease(image);
		return;
	}

	unsigned char* pixels = calloc((size_t) width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space,
		(CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	// the content is at the bottom of the picture of the window
	CGContextSetBlendMode(context, kCGBlendModeCopy);
	CGContextDrawImage(context, CGRectMake(0, 0, CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(image);

	const int points[][2] = { { 10, 10 }, { width / 2, height / 2 }, { 10, height - 20 }, { width - 30, height - 30 } };
	for (size_t i = 0; i < sizeof(points) / sizeof(points[0]); i++)
	{
		const unsigned char* p = pixels + ((size_t) points[i][1] * width + points[i][0]) * 4;

		if (p[0] < 253 || p[1] < 253 || p[2] < 253 || p[3] != 255)
		{
			printf("FAIL %s: pixel %d,%d is %02x%02x%02x/%02x\n", what, points[i][0], points[i][1], p[0], p[1], p[2], p[3]);
			failures++;
		}
	}
	free(pixels);
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowCompositingAttribute,
			&bounds, &window) != noErr)
	{
		printf("FAIL no window\n");
		return 1;
	}
	ShowWindow(window);
#ifndef __LP64__
	Rect all = { 0, 0, 200, 300 };
	ValidWindowRect(window, &all);
#endif
	settle();
	expectWhite(window, "shown", 300, 200);

	SizeWindow(window, 380, 260, false);
#ifndef __LP64__
	Rect larger = { 0, 0, 260, 380 };
	ValidWindowRect(window, &larger);
#endif
	settle();
	expectWhite(window, "grown", 380, 260);

	DisposeWindow(window);
	printf("failures=%d\n", failures);
	return failures != 0;
}
