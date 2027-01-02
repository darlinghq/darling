// CFLAGS: -fobjc-arc -framework Foundation -framework AppKit -framework SharedWithYou -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* SWHighlightCenter without any shared link, and the initial values of SWAttributionView. */

#import <AppKit/AppKit.h>
#import <SharedWithYou/SharedWithYou.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

static BOOL wait_for(BOOL (^condition)(void))
{
	NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
	while (!condition() && limit.timeIntervalSinceNow > 0)
		[NSRunLoop.mainRunLoop runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]];
	return condition();
}

static BOOL is_invalid_url(NSError *error)
{
	return [error.domain isEqual: @"com.apple.SharedWithYou.SWHighlightErrorDomain"] && error.code == SWHighlightCenterErrorCodeInvalidURL;
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		SWHighlightCenter *center = [SWHighlightCenter new];
		NSURL *url = [NSURL URLWithString: @"https://example.com/a"];
		__block NSError *error = nil;
		__block BOOL found = NO, main_thread = NO;

		expect(center.highlights != nil && center.highlights.count == 0, "highlights is empty");
		expect(SWHighlightCenter.highlightCollectionTitle.length > 0, "highlightCollectionTitle");

		[center getHighlightForURL: url completionHandler: ^(SWHighlight *highlight, NSError *e) { found = highlight != nil; main_thread = NSThread.isMainThread; error = e; }];
		expect(wait_for(^{ return (BOOL)(error != nil); }) && !found && is_invalid_url(error), "getHighlightForURL: fails for a URL that is not shared");
		expect(main_thread, "its handler runs on the main thread");

		error = nil;
		[center getCollaborationHighlightForURL: url completionHandler: ^(SWCollaborationHighlight *highlight, NSError *e) { found = highlight != nil; error = e; }];
		expect(wait_for(^{ return (BOOL)(error != nil); }) && !found && is_invalid_url(error), "getCollaborationHighlightForURL: fails for a URL that is not shared");

		NSError *lookup = nil;
		expect([center collaborationHighlightForIdentifier: @"none" error: &lookup] == nil && lookup == nil, "an unknown identifier gives neither a highlight nor an error");

		expect(SWHighlightChangeEventTriggerEdit == 1 && SWHighlightChangeEventTriggerComment == 2, "SWHighlightChangeEventTrigger");

		SWAttributionView *view = [SWAttributionView new];
		expect(!view.highlight && !view.menuTitleForHideAction && !view.supplementalMenu, "SWAttributionView has no highlight, title or menu");
		expect(view.backgroundStyle == SWAttributionViewBackgroundStyleDefault && view.displayContext == SWAttributionViewDisplayContextSummary && view.horizontalAlignment == SWAttributionViewHorizontalAlignmentDefault, "SWAttributionView default styles");
		expect(view.preferredMaxLayoutWidth == 0, "preferredMaxLayoutWidth");
		expect(NSEqualSizes(view.intrinsicContentSize, NSZeroSize), "SWAttributionView without a highlight is empty");
		expect(view.highlightMenu != nil && view.highlightMenu.numberOfItems == 0, "highlightMenu without a highlight is empty");
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
