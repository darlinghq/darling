// CFLAGS: -fobjc-arc -framework Foundation -framework AppKit -framework SharedWithYou -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* SWCollaborationView: initial values, the popover opened with a click and through menuFormRepresentation, and its
   dismissal; and the view of the toolbar item. Of the three delegate calls, macOS 26.7.3 sends only "should" and "did" for
   a click and only "will" for the menu item, so the test asks for no more than that. */

#import <AppKit/AppKit.h>
#import <SharedWithYou/SharedWithYou.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

/* For the class of the toolbar item, which has no public declaration */
@interface NSObject (ToolbarItem)
- (instancetype)initWithItemProvider: (NSItemProvider *)itemProvider;
@end

@interface Recorder : NSObject <SWCollaborationViewDelegate>
@property (nonatomic) BOOL allows;
@property (nonatomic) NSMutableArray<NSString *> *calls;
@end

@implementation Recorder
- (BOOL)collaborationViewShouldPresentPopover: (SWCollaborationView *)view { [_calls addObject: @"should"]; return _allows; }
- (void)collaborationViewWillPresentPopover: (SWCollaborationView *)view { [_calls addObject: @"will"]; }
- (void)collaborationViewDidDismissPopover: (SWCollaborationView *)view { [_calls addObject: @"did"]; }
@end

static BOOL wait_for(BOOL (^condition)(void))
{
	NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 5];
	while (!condition() && limit.timeIntervalSinceNow > 0) {
		NSEvent *event = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05] inMode: NSDefaultRunLoopMode dequeue: YES];
		if (event)
			[NSApp sendEvent: event];
	}
	return condition();
}

static NSEvent *mouse(NSEventType type, NSView *view)
{
	NSPoint center = [view convertPoint: NSMakePoint(NSMidX(view.bounds), NSMidY(view.bounds)) toView: nil];
	return [NSEvent mouseEventWithType: type location: center modifierFlags: 0 timestamp: NSProcessInfo.processInfo.systemUptime
		windowNumber: view.window.windowNumber context: nil eventNumber: 0 clickCount: 1 pressure: 1];
}

static void click(NSView *view)
{
	[NSApp postEvent: mouse(NSEventTypeLeftMouseDown, view) atStart: NO];
	[NSApp postEvent: mouse(NSEventTypeLeftMouseUp, view) atStart: NO];
}

/* One view in a window of its own, as a closed popover may keep the content view. */
static SWCollaborationView *show_view(NSView *content, Recorder *recorder)
{
	NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(200, 200, 400, 300) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO];
	SWCollaborationView *view = [[SWCollaborationView alloc] initWithItemProvider: [NSItemProvider new]];

	window.releasedWhenClosed = NO;
	view.delegate = recorder;
	view.headerTitle = @"Title";
	[view setContentView: content];
	view.frame = NSMakeRect(150, 100, 60, 30);
	[window.contentView addSubview: view];
	[window makeKeyAndOrderFront: nil];
	[NSApp activateIgnoringOtherApps: YES];
	wait_for(^{ return NO; });
	return view;
}

static void dismiss(SWCollaborationView *view, const char *what)
{
	__block BOOL dismissed = NO;
	[view dismissPopover: ^{ dismissed = YES; }];
	expect(wait_for(^{ return dismissed; }), what);
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
		[NSApp finishLaunching];

		SWCollaborationView *plain = [[SWCollaborationView alloc] initWithItemProvider: [NSItemProvider new]];
		expect(!plain.headerTitle && !plain.headerSubtitle && !plain.headerImage && !plain.manageButtonTitle, "the header and the button title start as nil");
		expect(plain.activeParticipantCount == 0, "activeParticipantCount starts at 0");
		expect(NSEqualRects(plain.frame, NSZeroRect) && plain.fittingSize.width > 0, "the frame is empty, the fitting size is not");
		plain.manageButtonTitle = @"Manage";
		expect([plain.manageButtonTitle isEqual: @"Manage"], "manageButtonTitle");
		expect([plain.menuFormRepresentation.title isEqual: @"Collaboration"], "the title of the menu item");
		dismiss(plain, "dismissPopover: without a popover calls the handler");

		Class item_class = NSClassFromString(@"_SWCollaborationToolbarItem");
		NSToolbarItem *item = [(id)[item_class alloc] initWithItemProvider: [NSItemProvider new]];
		expect([item.itemIdentifier isEqual: @"com.apple.SharedWithYou.collaborate"], "the identifier of the toolbar item");
		expect([item.label isEqual: @"Collaborate"], "the label of the toolbar item");
		expect([item.view isKindOfClass: NSClassFromString(@"_SWCollaborationButtonView")] && [item.view isKindOfClass: [SWCollaborationView class]], "the view of the toolbar item");

		Recorder *recorder = [Recorder new];
		recorder.calls = [NSMutableArray new];
		NSView *content = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 100, 20)];
		SWCollaborationView *view = show_view(content, recorder);
		click(view);
		expect(wait_for(^{ return (BOOL)(recorder.calls.count > 0); }) && [recorder.calls isEqual: @[@"should"]], "a click asks the delegate");
		wait_for(^{ return NO; });
		expect(content.window == nil && recorder.calls.count == 1, "a refused popover is not shown");
		dismiss(view, "dismissPopover: after a refusal calls the handler");
		[view.window orderOut: nil];

		recorder.allows = YES;
		[recorder.calls removeAllObjects];
		content = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 100, 20)];
		view = show_view(content, recorder);
		click(view);
		expect(wait_for(^{ return (BOOL)(content.window != nil); }), "a click shows the content view");
		expect([recorder.calls.firstObject isEqual: @"should"], "the delegate was asked first");
		view.headerTitle = @"Other title";
		wait_for(^{ return NO; });
		expect(content.window.isVisible, "the content view stays when the title changes");
		dismiss(view, "dismissPopover: calls the handler");
		expect([recorder.calls.lastObject isEqual: @"did"], "the delegate is told of the dismissal");
		[view.window orderOut: nil];

		[recorder.calls removeAllObjects];
		content = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 100, 20)];
		view = show_view(content, recorder);
		click(view);
		wait_for(^{ return (BOOL)(content.window != nil); });
		click(view);
		expect(wait_for(^{ return [recorder.calls containsObject: @"did"]; }), "a second click closes the popover");
		wait_for(^{ return NO; });
		printf("calls for two clicks: %s\n", [recorder.calls componentsJoinedByString: @" "].UTF8String);
		expect([recorder.calls.lastObject isEqual: @"did"], "a second click does not open the popover again");
		dismiss(view, "dismissPopover: after a second click calls the handler");
		[view.window orderOut: nil];

		[recorder.calls removeAllObjects];
		content = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 100, 20)];
		view = show_view(content, recorder);
		NSMenuItem *menu_item = view.menuFormRepresentation;
		[NSApp sendAction: menu_item.action to: menu_item.target from: menu_item];
		expect(wait_for(^{ return (BOOL)(content.window != nil); }), "the menu item shows the content view");
		expect([recorder.calls containsObject: @"will"], "the delegate is told that the popover opens");
		dismiss(view, "dismissPopover: calls the handler for the menu item");
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
