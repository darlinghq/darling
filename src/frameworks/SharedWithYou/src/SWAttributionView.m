/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWAttributionView.h>

/* The names and avatars of the senders come from Messages, which Darling does not have, so the view draws nothing. */
@implementation SWAttributionView

- (NSSize)intrinsicContentSize
{
	return NSZeroSize;
}

- (NSMenu *)highlightMenu
{
	return [NSMenu new];
}

@end
