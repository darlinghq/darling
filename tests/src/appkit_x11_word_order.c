// Copyright (C) 2026 Lubos Dolezel
//
// 32-bit pixel words reach X11 and come from it in the right byte order, in PowerPC processes too: the part of a screen
// capture that lies past the screen is black, and the window's _NET_WM_ICON holds the red application icon (checked by
// appkit_x11_word_order.sh, which runs this). X11 only. Prints PASS/FAIL lines, then READY and waits. AppKit is
// reached through the Objective-C runtime, so that the file builds for PowerPC with the C compiler's headers alone.
#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <unistd.h>

#define CLASS(name) ((id) objc_getClass(name))
#define SEL_(name) sel_registerName(name)
static id send(id object, const char *name) { return ((id (*)(id, SEL)) objc_msgSend)(object, SEL_(name)); }
static void send1(id object, const char *name, const void *argument)
{
	((void (*)(id, SEL, const void *)) objc_msgSend)(object, SEL_(name), argument);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	send(CLASS("NSAutoreleasePool"), "new");
	id application = send(CLASS("NSApplication"), "sharedApplication");

	id icon = ((id (*)(id, SEL, CGSize)) objc_msgSend)(send(CLASS("NSImage"), "alloc"), SEL_("initWithSize:"), CGSizeMake(64, 64));
	send(icon, "lockFocus");
	id red = ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat)) objc_msgSend)(CLASS("NSColor"),
		SEL_("colorWithDeviceRed:green:blue:alpha:"), 1, 0, 0, 1);
	send(red, "set");
	((void (*)(id, SEL, CGRect)) objc_msgSend)(CLASS("NSBezierPath"), SEL_("fillRect:"), CGRectMake(0, 0, 64, 64));
	send(icon, "unlockFocus");
	send1(application, "setApplicationIconImage:", icon);

	id window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL)) objc_msgSend)(send(CLASS("NSWindow"), "alloc"),
		SEL_("initWithContentRect:styleMask:backing:defer:"), CGRectMake(100, 100, 200, 100), 1 /* titled */, 2 /* buffered */, NO);
	send1(window, "setTitle:", CFSTR("word-order-test"));
	send1(window, "makeKeyAndOrderFront:", NULL);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1, false);

	unsigned char pixel[4] = {1, 2, 3, 4};
	CGImageRef capture = CGWindowListCreateImage(CGRectMake(-8, -8, 16, 16), kCGWindowListOptionOnScreenOnly, kCGNullWindowID,
		kCGWindowImageDefault);
	if (capture) {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(pixel, 1, 1, 8, 4, space, kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
		// the image's top left pixel, which is past the screen
		CGContextDrawImage(context, CGRectMake(0, 1 - (CGFloat) CGImageGetHeight(capture), CGImageGetWidth(capture),
			CGImageGetHeight(capture)), capture);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		CGImageRelease(capture);
	}
	int black = pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0 && pixel[3] == 255;
	printf("%s capture past the screen is black (%d %d %d %d)\n", black ? "PASS" : "FAIL", pixel[0], pixel[1], pixel[2], pixel[3]);

	printf("READY\n");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 10, false);
	return black ? 0 : 1;
}
