// Copyright (C) 2026 Lubos Dolezel
//
// An AppKit program for 32-bit PowerPC (Mac OS X 10.5) that needs no input: it orders windows front, closes them and
// lets the application free them, as a program does with a panel or a pop-up menu. It also builds for x86_64 and i386.
//
//   ppc_appkit_window-close
//
// Each round makes a window (titled, borderless at the pop-up menu level, and a utility panel), orders it front, runs the
// run loop until the window is up, closes it (a window releases itself when closed, NSWindow's default) and then takes
// the next event, when the application frees the windows that were released. The program prints a line for each round
// and PASS. Freeing a window frees its views, whose associated storage is released then; on ppc that crashed when a
// [super dealloc] of a framework class written in Objective-C++ was compiled as a tail call.
#import <AppKit/AppKit.h>
#include <stdio.h>

static void spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

static NSWindow *makeWindow(int kind)
{
	NSRect frame = NSMakeRect(100, 100, 240, 120);
	NSWindow *window;
	switch (kind) {
	case 0:
		window = [[NSWindow alloc] initWithContentRect: frame
			styleMask: NSTitledWindowMask | NSClosableWindowMask
			backing: NSBackingStoreBuffered defer: NO];
		break;
	case 1:
		window = [[NSWindow alloc] initWithContentRect: frame styleMask: NSBorderlessWindowMask
			backing: NSBackingStoreBuffered defer: NO];
		[window setLevel: NSPopUpMenuWindowLevel];
		[window setHasShadow: YES];
		break;
	default:
		window = [[NSPanel alloc] initWithContentRect: frame
			styleMask: NSTitledWindowMask | NSUtilityWindowMask | NSClosableWindowMask
			backing: NSBackingStoreBuffered defer: NO];
		break;
	}
	return window;
}

int main(int argc, char **argv)
{
	NSAutoreleasePool *outer = [[NSAutoreleasePool alloc] init];
	int round;
	[NSApplication sharedApplication];
	for (round = 0; round < 6; round++) {
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		NSWindow *window = makeWindow(round % 3);
		NSView *content = [window contentView];
		NSButton *button = [[[NSButton alloc] initWithFrame: NSMakeRect(20, 20, 100, 24)] autorelease];
		[button setTitle: @"OK"];
		[content addSubview: button];
		[window makeKeyAndOrderFront: nil];
		spin(0.3);
		[window close];
		[pool release];
		pool = [[NSAutoreleasePool alloc] init];
		[NSApp nextEventMatchingMask: NSAnyEventMask untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]
			inMode: NSDefaultRunLoopMode dequeue: YES];
		[pool release];
		printf("ok: window %d (kind %d) ordered front, closed and freed\n", round, round % 3);
		fflush(stdout);
	}
	[outer release];
	printf("PASS\n");
	return 0;
}
