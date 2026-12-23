// Copyright (C) 2026 Lubos Dolezel
//
// A mouse down over a window that is not a Carbon window, here an AppKit window of the same application (a file panel is one),
// is that window's: the Event Manager does not give it to the program as a click. A mouse down over no window (a synthetic one)
// is still returned by GetNextEvent(). Needs a display (X or Wayland on Darling). The Event Manager
// is 32-bit only: the 64-bit build does nothing.

#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifndef __LP64__
static Boolean clickOver(NSInteger windowNumber)
{
	CGEventRef down = CGEventCreateMouseEvent(NULL, kCGEventLeftMouseDown, CGPointMake(100, 10), kCGMouseButtonLeft);
	EventRef event = NULL;
	EventRecord record;

	CGEventSetIntegerValueField(down, kCGMouseEventWindowUnderMousePointer, windowNumber);
	CHECK(CreateEventWithCGEvent(NULL, down, kEventAttributeNone, &event) == noErr);
	CFRelease(down);
	CHECK(PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard) == noErr);
	ReleaseEvent(event);

	Boolean got = GetNextEvent(mDownMask, &record) && record.what == mouseDown;

	FlushEventQueue(GetMainEventQueue());
	return got;
}

#endif

int main(void)
{
#ifndef __LP64__
	@autoreleasepool
	{
		[NSApplication sharedApplication];

		NSWindow* window = [[NSWindow alloc] initWithContentRect: NSMakeRect(50, 50, 300, 200) styleMask: NSTitledWindowMask
			backing: NSBackingStoreBuffered defer: NO];

		[window makeKeyAndOrderFront: nil];
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];
		FlushEventQueue(GetMainEventQueue());
		CHECK([window windowNumber] > 0);
		CHECK(clickOver(0));
		CHECK(!clickOver([window windowNumber]));
	}
#endif
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures ? 1 : 0;
}
