/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWHighlightCenter.h>

/* Highlights are links shared in Messages. Darling has no Messages account to take them from, so the list is empty (as
   documented for a user without highlights), lookups fail with an error, and there is no conversation to post to. */
@implementation SWHighlightCenter

+ (NSString *)highlightCollectionTitle
{
	return @"Links from others";
}

+ (BOOL)isSystemCollaborationSupportAvailable
{
	return NO;
}

- (NSArray<SWHighlight *> *)highlights
{
	return @[];
}

API_AVAILABLE(macos(13.0))
static NSError *not_found(void)
{
	return [NSError errorWithDomain: @"com.apple.SharedWithYou.SWHighlightErrorDomain" code: SWHighlightCenterErrorCodeInvalidURL userInfo: nil];
}

- (void)getHighlightForURL: (NSURL *)URL completionHandler: (void (^)(SWHighlight *, NSError *))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(nil, not_found()); });
}

- (void)getCollaborationHighlightForURL: (NSURL *)URL completionHandler: (void (^)(SWCollaborationHighlight *, NSError *))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(nil, not_found()); });
}

- (SWCollaborationHighlight *)collaborationHighlightForIdentifier: (NSString *)collaborationIdentifier error: (NSError **)error
{
	/* QUIRK: no error is set for an identifier that is not known, although the method is documented to throw.
	   Evidence: black-box observation on macOS 26.7.3 x86_64.
	   Test: tests/src/sharedwithyou_highlights.m */
	return nil;
}

- (void)postNoticeForHighlightEvent: (id<SWHighlightEvent>)event
{
	NSLog(@"SharedWithYou: no conversation to post a notice for %@ to", event.highlightURL);
}

- (void)clearNoticesForHighlight: (SWCollaborationHighlight *)highlight
{
}

@end
