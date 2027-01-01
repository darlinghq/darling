// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-forwarding.h>

// Observed on macOS 26 (in6-probe9-20261226, p-appkit-pref):
// UAShortcutPickerWindowController -> NSWindowController -> NSResponder -> NSObject
// (NSSecureCoding=0, NSCopying=0).
@interface UAShortcutPickerWindowController : NSWindowController
@end

@implementation UAShortcutPickerWindowController

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
