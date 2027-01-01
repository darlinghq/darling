/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * A window whose content view is layer-backed draws and keeps running: the backing layer of a view that draws itself, a
 * plain layer, one with contents, rounded corners and a shadow, a text layer, an implicit animation, a resize. What the
 * view draws is asked for, and the layers get a context that renders them. Exit 77: no window system.
 */
#import <AppKit/AppKit.h>
#import <QuartzCore/CALayer.h>
#import <QuartzCore/CATextLayer.h>
#import <QuartzCore/CATransaction.h>
#include <stdio.h>

static int drawn, failures;

static void check(BOOL passed, const char *what) {
	printf("%s: %s\n", passed ? "PASS" : "FAIL", what);
	fflush(stdout);
	failures += !passed;
}

static void run(double seconds) {
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: seconds];
	while ([end timeIntervalSinceNow] > 0) {
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		NSEvent *event = [NSApp nextEventMatchingMask: NSAnyEventMask untilDate: end inMode: NSDefaultRunLoopMode dequeue: YES];
		if (event != nil)
			[NSApp sendEvent: event];
		[pool release];
	}
}

@interface DrawingView : NSView
@end

@implementation DrawingView
- (void) drawRect: (NSRect) rect {
	drawn++;
	[[NSColor colorWithDeviceRed: 0.2 green: 0.6 blue: 0.3 alpha: 1] set];
	NSRectFill([self bounds]);
}
@end

static CALayer *box(CGFloat x, CGFloat y, CGFloat width, CGFloat height, CGFloat red) {
	CALayer *layer = [CALayer layer];
	CGColorRef color = CGColorCreateGenericRGB(red, 0.4, 0.8, 1);
	[layer setFrame: CGRectMake(x, y, width, height)];
	[layer setBackgroundColor: color];
	CGColorRelease(color);
	return layer;
}

static CGImageRef newImage(void) {
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 16, 16, 8, 64, space, kCGImageAlphaPremultipliedFirst);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 16, 16));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

int main(void) {
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	if ([NSApplication sharedApplication] == nil || [NSScreen mainScreen] == nil)
		return 77;
	NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 300, 200)
	                                               styleMask: NSTitledWindowMask | NSResizableWindowMask
	                                                 backing: NSBackingStoreBuffered defer: NO];
	DrawingView *view = [[DrawingView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200)];
	[window setContentView: view];
	[view setWantsLayer: YES];
	[window makeKeyAndOrderFront: nil];
	run(0.5);
	CALayer *root = [view layer];
	check(root != nil, "the view has a layer");
	check(drawn > 0, "the view was asked to draw");

	CALayer *plain = box(10, 10, 60, 40, 0.1);
	[root addSublayer: plain];
	run(0.2);
	check([plain superlayer] == root, "a plain layer");

	CALayer *picture = box(80, 10, 60, 40, 0.5);
	CGImageRef image = newImage();
	[picture setContents: (id) image];
	CGImageRelease(image);
	[picture setCornerRadius: 8];
	[picture setMasksToBounds: YES];
	[picture setBorderWidth: 2];
	[root addSublayer: picture];
	CALayer *shadow = box(150, 10, 60, 40, 0.9);
	[shadow setShadowOpacity: 0.5];
	[root addSublayer: shadow];
	run(0.2);
	check([picture contents] != nil, "contents, rounded corners and a shadow");

	CATextLayer *text = [CATextLayer layer];
	[text setFrame: CGRectMake(10, 60, 150, 30)];
	[text setString: @"layer"];
	[root addSublayer: text];
	run(0.2);
	check([[root sublayers] count] >= 4, "a text layer");

	[plain setPosition: CGPointMake(200, 120)];
	[plain setOpacity: 0.5];
	run(0.6);
	check(CGPointEqualToPoint([(CALayer *) [plain presentationLayer] position], CGPointMake(200, 120)), "a layer animated to its place");

	int before = drawn;
	[window setContentSize: NSMakeSize(340, 260)];
	run(0.3);
	[view setNeedsDisplay: YES];
	run(0.3);
	check(drawn > before, "the view draws again after a resize");

	[window close];
	run(0.1);
	[pool release];
	return failures != 0;
}
