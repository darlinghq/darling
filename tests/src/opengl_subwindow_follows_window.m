// Copyright (C) 2026 Lubos Dolezel
//
// An OpenGL view stays where the view is when its window changes size or the view is moved: on X11 the view draws
// into a child window, placed from the top of the window while AppKit counts from the bottom. Needs a window
// system.
#import <AppKit/AppKit.h>
#import <OpenGL/gl.h>
#include <stdio.h>
#include <unistd.h>

static int g_hold, g_unreadable;

@interface GreenView : NSOpenGLView
@end
@implementation GreenView
- (void) drawRect: (NSRect) rect
{
	[[self openGLContext] makeCurrentContext];
	glViewport(0, 0, (GLsizei) [self bounds].size.width, (GLsizei) [self bounds].size.height);
	glClearColor(0, 1, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	[[self openGLContext] flushBuffer];
}
@end

static void pump(void)
{
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.4]];
}

// The window's picture has the view's colour just inside the view's frame and not just outside it.
static int placed(NSWindow* window, NSView* view, const char* what)
{
	// twice: the host driver gives the buffer of a resized window its new size only after a swap
	[view setNeedsDisplay: YES];
	pump();
	[view setNeedsDisplay: YES];
	pump();
	NSRect frame = [view convertRect: [view bounds] toView: nil];
	NSSize content = [[window contentView] frame].size;
	printf("%s: window content %d x %d, view at %d,%d %d x %d\n", what, (int) content.width, (int) content.height,
		(int) frame.origin.x, (int) frame.origin.y, (int) frame.size.width, (int) frame.size.height);
	if (g_hold) {
		printf("SHOW\n");
		fflush(stdout);
		sleep(5);
	}
	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow,
		(CGWindowID) [window windowNumber], kCGWindowImageBoundsIgnoreFraming);
	if (!image) {
		g_unreadable++;
		return 1;
	}
	NSBitmapImageRep* rep = [[[NSBitmapImageRep alloc] initWithCGImage: image] autorelease];
	CGImageRelease(image);
	int height = (int) [rep pixelsHigh], failures = 0;
	// points of the view's frame (window coordinates, lower left origin): inside near each edge, outside beyond it
	int cx = NSMidX(frame), cy = NSMidY(frame);
	struct { int x, y, green; } points[] = {
		{ cx, (int) NSMinY(frame) + 3, 1 }, { cx, (int) NSMaxY(frame) - 4, 1 },
		{ (int) NSMinX(frame) + 3, cy, 1 }, { (int) NSMaxX(frame) - 4, cy, 1 },
		{ cx, (int) NSMinY(frame) - 4, 0 }, { cx, (int) NSMaxY(frame) + 3, 0 },
		{ (int) NSMinX(frame) - 4, cy, 0 }, { (int) NSMaxX(frame) + 3, cy, 0 },
	};
	for (int i = 0; i < 8; i++) {
		int x = points[i].x, y = points[i].y;
		if (x < 0 || y < 0 || x >= content.width || y >= content.height)
			continue;
		NSColor* color = [[rep colorAtX: x y: height - 1 - y] colorUsingColorSpaceName: NSDeviceRGBColorSpace];
		int green = [color greenComponent] > 0.9 && [color redComponent] < 0.1 && [color blueComponent] < 0.1;
		if (green != points[i].green) {
			printf("  at %d,%d: %s\n", x, y, green ? "the view shows outside its frame" : "the view is missing");
			failures++;
		}
	}
	return failures == 0;
}

int main(int argc, char** argv)
{
	g_hold = argc > 1;
	int failures = 0;
	@autoreleasepool {
		[NSApplication sharedApplication];
		for (int resizes = 0; resizes < 2; resizes++) {
			NSWindow* window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, resizes ? 10 : 200, resizes ? 10 : 160)
				styleMask: NSTitledWindowMask | NSResizableWindowMask backing: NSBackingStoreBuffered defer: NO];
			GreenView* view = [[GreenView alloc] initWithFrame: resizes ? NSMakeRect(0, 0, 10, 10)
				: NSMakeRect(20, 30, 100, 60) pixelFormat: [GreenView defaultPixelFormat]];
			// either the view grows with the window, or it keeps its frame at the bottom
			[view setAutoresizingMask: resizes ? NSViewWidthSizable | NSViewHeightSizable : NSViewMaxXMargin | NSViewMaxYMargin];
			[[window contentView] addSubview: view];
			[window makeKeyAndOrderFront: nil];
			pump();
			printf("== the view %s\n", resizes ? "resizes with the window" : "keeps its frame");
			if (!resizes)
				failures += !placed(window, view, "first");
			[window setContentSize: NSMakeSize(320, 270)];
			if (resizes)
				[view setFrame: NSMakeRect(0, 30, 320, 240)];
			failures += !placed(window, view, "window grown");
			[window setContentSize: NSMakeSize(240, 180)];
			failures += !placed(window, view, "window shrunk");
			[view setFrameOrigin: NSMakePoint(40, 50)];
			[[window contentView] setNeedsDisplay: YES];
			failures += !placed(window, view, "view moved");
			[window orderOut: nil];
		}
		// a view that has drawn in one window is put into another, which then changes its height
		NSWindow* first = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 200, 160)
			styleMask: NSTitledWindowMask backing: NSBackingStoreBuffered defer: NO];
		NSWindow* second = [[NSWindow alloc] initWithContentRect: NSMakeRect(400, 100, 200, 160)
			styleMask: NSTitledWindowMask | NSResizableWindowMask backing: NSBackingStoreBuffered defer: NO];
		GreenView* view = [[GreenView alloc] initWithFrame: NSMakeRect(20, 30, 100, 60)
			pixelFormat: [GreenView defaultPixelFormat]];
		[view setAutoresizingMask: NSViewMaxXMargin | NSViewMaxYMargin];
		[[first contentView] addSubview: view];
		[first makeKeyAndOrderFront: nil];
		[view setNeedsDisplay: YES];
		pump();
		[[second contentView] addSubview: view];
		[second makeKeyAndOrderFront: nil];
		[first orderOut: nil];
		printf("== a view moved from another window\n");
		failures += !placed(second, view, "moved here");
		[second setContentSize: NSMakeSize(320, 270)];
		failures += !placed(second, view, "window grown");
		[second orderOut: nil];
		if (g_unreadable)
			printf("%d pictures could not be read back and were not checked\n", g_unreadable);
		printf("%d failures\n", failures);
	}
	return failures != 0;
}
