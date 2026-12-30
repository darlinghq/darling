// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <darling-stub-class.h>
#import <UIKit/UIView.h>

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(NAUITextStyleDescriptor)

// Autolayout debugging instrumentation is not modeled; accept the class
// message as a no-op so callers do not raise an unrecognized selector.
@implementation UIView (NAUIAutolayoutDebugging)
+ (void)_naui_beginDebuggingAutolayout
{
}
@end
