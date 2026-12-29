// Copyright (C) 2026 Lubos Dolezel
//
// A display stream stopped and started again ten times, on a screen that changes (argument "changing") or does not.
// Every round gets a frame, and the program lives. A guest program for a session with a screen capture portal; not
// run by ctest.
#import <Cocoa/Cocoa.h>
#include <stdio.h>
static void run(NSTimeInterval seconds) {
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: seconds];
	while (end.timeIntervalSinceNow > 0) {
		NSEvent *event = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: end inMode: NSDefaultRunLoopMode dequeue: YES];
		if (event)
			[NSApp sendEvent: event];
	}
}

int main(int argc, char **argv) {
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(90);
	BOOL changing = argc > 1 && strcmp(argv[1], "changing") == 0;
	int failures = 0;
	[NSApplication sharedApplication];
	NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(50, 50, 400, 300)
		styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO];
	[window makeKeyAndOrderFront: nil];
	run(1);
	for (int round = 0; round < 10; round++) {
		__block int complete = 0, idle = 0, stopped = 0;
		CGDisplayStreamRef stream = CGDisplayStreamCreateWithDispatchQueue(CGMainDisplayID(), 640, 480, 'BGRA', NULL,
			dispatch_get_global_queue(0, 0), ^(CGDisplayStreamFrameStatus status, uint64_t time, IOSurfaceRef surface,
				CGDisplayStreamUpdateRef update) {
				if (status == kCGDisplayStreamFrameStatusFrameComplete) complete++;
				else if (status == kCGDisplayStreamFrameStatusFrameIdle) idle++;
				else if (status == kCGDisplayStreamFrameStatusStopped) stopped++;
			});
		if (!stream) { printf("round %d: no stream\n", round); return 1; }
		CGError error = CGDisplayStreamStart(stream);
		for (int i = 0; i < 30; i++) {
			if (changing) {
				window.backgroundColor = i & 1 ? [NSColor redColor] : [NSColor blueColor];
				[window display];
			}
			run(0.1);
		}
		CGDisplayStreamStop(stream);
		run(0.1);
		printf("round %d: start %d, complete %d, idle %d, stopped %d\n", round, error, complete, idle, stopped);
		if (error != 0 || complete == 0)
			failures++;
		CFRelease(stream);
	}
	printf(failures ? "FAILED\n" : "PASSED\n");
	[pool drain];
	return failures != 0;
}
