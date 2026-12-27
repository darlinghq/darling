/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <UIKit/UIKit.h>

/*
 * An interaction for handwriting with a pencil. A Mac has none, so it only knows its view. This class is not public API: that
 * it is an NSObject and a UIInteraction was observed on macOS 26.7.3 by asking the runtime for it by name (tier 2). Test:
 * tests/src/pencilkit_toolpicker.m.
 */
@interface PKScribbleInteraction : NSObject <UIInteraction>
@end

@implementation PKScribbleInteraction

@synthesize view = _view;

- (void)willMoveToView:(UIView *)view
{
}

- (void)didMoveToView:(UIView *)view
{
	_view = view;
}

@end
