// Copyright (C) 2026 Lubos Dolezel
//
// NSView convertPointToBacking: and its relatives: the backing store's y axis
// points up, so a flipped view's y changes sign, and a view returns sizes that
// are not negative. The values are those of macOS. Needs a display.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

@interface Flipped : NSView
@end

@implementation Flipped
- (BOOL)isFlipped { return YES; }
@end

@interface FlippedGL : NSOpenGLView
@end

@implementation FlippedGL
- (BOOL)isFlipped { return YES; }
@end

static void expect(const char *what, const char *view, NSRect got, NSRect want)
{
	if (fabs(got.origin.x - want.origin.x) < 1e-6 && fabs(got.origin.y - want.origin.y) < 1e-6 &&
	    fabs(got.size.width - want.size.width) < 1e-6 && fabs(got.size.height - want.size.height) < 1e-6)
		return;
	printf("FAIL: %s, %s: (%g,%g,%g,%g) instead of (%g,%g,%g,%g)\n", view, what,
	       got.origin.x, got.origin.y, got.size.width, got.size.height,
	       want.origin.x, want.origin.y, want.size.width, want.size.height);
	failures++;
}

static void checkView(const char *name, NSView *view)
{
	// One backing pixel per point, or a multiple of it.
	CGFloat s = [view window] != nil ? [[view window] backingScaleFactor] : 1;
	CGFloat y = [view isFlipped] ? -1 : 1;
	NSRect rect = NSMakeRect(3, 5, 7, 11);
	CGFloat toY = [view isFlipped] ? -16 : 5;
	NSPoint p = [view convertPointToBacking:NSMakePoint(3, 5)];
	NSSize size = [view convertSizeToBacking:NSMakeSize(7, 11)];

	expect("point to backing", name, (NSRect){p, NSZeroSize}, NSMakeRect(3 * s, 5 * y * s, 0, 0));
	p = [view convertPointFromBacking:NSMakePoint(3 * s, 5 * y * s)];
	expect("point from backing", name, (NSRect){p, NSZeroSize}, NSMakeRect(3, 5, 0, 0));
	expect("rect to backing", name, [view convertRectToBacking:rect], NSMakeRect(3 * s, toY * s, 7 * s, 11 * s));
	expect("rect from backing", name, [view convertRectFromBacking:NSMakeRect(3 * s, toY * s, 7 * s, 11 * s)], rect);
	expect("size to backing", name, (NSRect){NSZeroPoint, size}, NSMakeRect(0, 0, 7 * s, 11 * s));
	size = [view convertSizeToBacking:NSMakeSize(-7, -11)];
	expect("negative size", name, (NSRect){NSZeroPoint, size}, NSMakeRect(0, 0, 7 * s, 11 * s));
	expect("negative rect", name, [view convertRectToBacking:NSMakeRect(3, 5, -7, -11)],
	      NSMakeRect(-4 * s, ([view isFlipped] ? -5 : -6) * s, 7 * s, 11 * s));
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSRect frame = NSMakeRect(10, 20, 100, 50);
		checkView("view without a window", [[[NSView alloc] initWithFrame:frame] autorelease]);
		checkView("flipped view without a window", [[[Flipped alloc] initWithFrame:frame] autorelease]);
		checkView("flipped OpenGL view", [[[FlippedGL alloc] initWithFrame:frame] autorelease]);

		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 300, 200)
		    styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
		for (int layer = 0; layer < 2; layer++) {
			NSView *plain = [[[NSView alloc] initWithFrame:frame] autorelease];
			NSView *flipped = [[[Flipped alloc] initWithFrame:frame] autorelease];
			NSView *scrolled = [[[Flipped alloc] initWithFrame:frame] autorelease];
			NSView *inner = [[[NSView alloc] initWithFrame:frame] autorelease];
			[plain setWantsLayer:layer];
			[flipped setWantsLayer:layer];
			[scrolled setWantsLayer:layer];
			[scrolled setBoundsOrigin:NSMakePoint(40, 30)];
			[[window contentView] addSubview:plain];
			[[window contentView] addSubview:flipped];
			[[window contentView] addSubview:scrolled];
			[flipped addSubview:inner];
			checkView("view", plain);
			checkView("flipped view", flipped);
			checkView("flipped view with a moved bounds origin", scrolled);
			checkView("view inside a flipped view", inner);
		}
		[window release];
	}

	if (failures)
		return 1;
	puts("OK");
	return 0;
}
