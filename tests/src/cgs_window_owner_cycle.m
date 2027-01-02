// Copyright (C) 2026 Lubos Dolezel
//
// Two CGS windows named as each other's owner (_CGSWindowSetOwner): the program keeps its connection to the window
// system. On Wayland a parent cycle is a protocol error that ends the connection, and with it the process.
// Needs a window system (X11 or Wayland). Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <stdio.h>
#include <unistd.h>

static void spin(void)
{
	for (int i = 0; i < 20; i++) {
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
		usleep(10000);
	}
}

// a window is mapped on Wayland only once it has contents
static void fill(CGSConnectionID connection, CGSWindowID window)
{
	static unsigned char pixels[200 * 150 * 4];
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 200, 150, 8, 800, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGContextSetRGBFillColor(context, 1, 1, 1, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 200, 150));
	CGImageRef image = CGBitmapContextCreateImage(context);
	_CGSWindowDrawImage(connection, window, image, CGPointZero);
	CGImageRelease(image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
}

static CGSWindowID makeWindow(CGSConnectionID connection, CGFloat x, CGWindowLevel level)
{
	CGRect frame = CGRectMake(x, 100, 200, 150);
	CGSRegionRef region = NULL;
	CGSWindowID window = 0;

	CGSNewRegionWithRect(&frame, &region);
	CGSNewWindow(connection, 0, 0, 0, region, &window);
	CGSRegionRelease(region);
	CGSSetWindowLevel(connection, window, level);
	return window;
}

int main(void)
{
	@autoreleasepool {
		CGSConnectionID connection = CGSMainConnectionID();
		CGSWindowID document = makeWindow(connection, 100, kCGNormalWindowLevel);
		CGSWindowID palette = makeWindow(connection, 340, kCGFloatingWindowLevel);
		if (!document || !palette) {
			printf("FAILED: no windows\n");
			return 1;
		}
		CGSOrderWindow(connection, document, kCGSOrderAbove, 0);
		fill(connection, document);
		spin();
		_CGSWindowSetOwner(connection, palette, document);
		CGSOrderWindow(connection, palette, kCGSOrderAbove, 0);
		fill(connection, palette);
		spin();
		// the other way round while the first relation stands
		_CGSWindowSetOwner(connection, document, palette);
		CGSOrderWindow(connection, document, kCGSOrderAbove, 0);
		fill(connection, document);
		spin();
		// a protocol error arrives by now; the process ends when the connection is lost
		CGSOrderWindow(connection, document, kCGSOrderOut, 0);
		CGSOrderWindow(connection, document, kCGSOrderAbove, 0);
		spin();
		printf("PASSED\n");
	}
	return 0;
}
