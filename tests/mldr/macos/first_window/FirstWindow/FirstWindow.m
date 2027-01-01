// SPDX-License-Identifier: GPL-3.0-only
// The smallest Cocoa app with a window: one NSWindow, one NSView that fills itself with a colour. No text, no menu, no nib.
// It prints one line per step, so a log shows how far it came: start, app, window, draw, shown, click X Y, close.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <stdlib.h>

static void say(const char *s) { printf("%s\n", s); fflush(stdout); }

@interface FWView : NSView
@end
@implementation FWView
- (void)drawRect:(NSRect)dirty
{
	(void)dirty;
	[[NSColor colorWithDeviceRed:0.0 green:0.5 blue:1.0 alpha:1.0] set];
	NSRectFill([self bounds]);
	say("draw");
}
// The tests do not give the window the keyboard, and AppKit keeps a click on a window that is not key from a view that does not ask for it
- (BOOL)acceptsFirstMouse:(NSEvent *)event { (void)event; return YES; }
- (void)mouseDown:(NSEvent *)event
{
	NSPoint p = [self convertPoint:[event locationInWindow] fromView:nil];
	printf("click %.0f %.0f\n", (double)p.x, (double)p.y);
	fflush(stdout);
}
@end

// FW_TRACE=1 prints every event that reaches the application, with the state that decides where a click goes
@interface FWApp : NSApplication
@end
@implementation FWApp
- (void)sendEvent:(NSEvent *)e
{
	if (getenv("FW_TRACE")) {
		NSWindow *w = [e window]; NSPoint p = [e locationInWindow];
		printf("event type %d window %p at %.0f %.0f active %d key %d main %d visible %d\n", (int)[e type], (void *)w, (double)p.x, (double)p.y, (int)[self isActive], (int)[w isKeyWindow], (int)[w isMainWindow], (int)[w isVisible]);
		fflush(stdout);
	}
	[super sendEvent:e];
}
@end

@interface FWDelegate : NSObject
@end
@implementation FWDelegate
- (void)windowWillClose:(NSNotification *)note
{
	(void)note;
	say("close");
	[NSApp terminate:nil];
}
@end

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	say("start");
	[FWApp sharedApplication];
	say("app");
	NSRect r = NSMakeRect(200, 200, 480, 320);
	NSWindow *w = [[NSWindow alloc] initWithContentRect:r
		styleMask:getenv("FW_BORDERLESS") ? NSBorderlessWindowMask : NSTitledWindowMask | NSClosableWindowMask backing:NSBackingStoreBuffered defer:NO];
	say("window");
	[w setReleasedWhenClosed:NO];
	[w setDelegate:(id)[[FWDelegate alloc] init]];
	[w setContentView:[[[FWView alloc] initWithFrame:NSMakeRect(0, 0, 480, 320)] autorelease]];
	[w makeKeyAndOrderFront:nil];
	say("shown");
	[NSApp run];
	[pool release];
	return 0;
}
