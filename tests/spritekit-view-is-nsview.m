// Copyright (C) 2026 Lubos Dolezel
//
// SKView is an NSView subclass (SpriteKit's documented class hierarchy): an application makes one with a frame, adds it to
// a window's view hierarchy, and NSView's own state (frame, superview, window) works on it; the SpriteKit methods that are
// not implemented yet still answer without raising.
//   guest-cc.sh -o spritekit-view-is-nsview tests/spritekit-view-is-nsview.m -framework Foundation -framework AppKit -framework SpriteKit
// Needs a window server. Exits non-zero on failure.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <SpriteKit/SpriteKit.h>
#include <stdio.h>

static int failures;

static void expect(BOOL condition, const char *what) {
	printf("%s %s\n", condition ? "PASS" : "FAIL", what);
	if (!condition)
		failures++;
}

int main(void) {
	@autoreleasepool {
		[NSApplication sharedApplication];
		expect([SKView isSubclassOfClass: [NSView class]], "SKView is a subclass of NSView");

		NSView *view = [[[SKView alloc] initWithFrame: NSMakeRect(10, 20, 120, 80)] autorelease];
		expect(NSEqualRects([view frame], NSMakeRect(10, 20, 120, 80)), "an SKView has the frame it was made with");

		NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 300, 200)
		                                               styleMask: NSWindowStyleMaskTitled
		                                                 backing: NSBackingStoreBuffered
		                                                   defer: NO];
		NSView *content = [window contentView];
		[content addSubview: view];
		expect([view superview] == content && [view window] == window, "an SKView joins a window's view hierarchy");
		[window makeKeyAndOrderFront: nil];
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
		[view setFrameSize: NSMakeSize(60, 40)];
		expect(NSEqualSizes([view frame].size, NSMakeSize(60, 40)), "an SKView in a window resizes");

		BOOL raised = NO;
		@try {
			[view performSelector: NSSelectorFromString(@"presentScene:") withObject: nil];
		} @catch (NSException *e) {
			raised = YES;
		}
		expect(!raised, "presenting a scene does not raise");

		[view removeFromSuperview];
		expect([view superview] == nil && [view window] == nil, "an SKView leaves the view hierarchy");
		[window close];
	}
	return failures == 0 ? 0 : 1;
}
