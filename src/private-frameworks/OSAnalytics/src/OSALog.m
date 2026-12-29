// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "../include/OSAnalytics/OSAnalytics.h"
#import <darling-stub-forwarding.h>

// Placeholder: the class is in OSAnalytics with superclass NSObject and no
// protocols (seen by a program run in a Darling guest against the shared cache of
// macOS 26.6.2, 25G83). Its methods and behaviour are unknown, so every message
// it does not inherit is logged. The answer is zero only for integer and pointer
// results; see darling-stub-forwarding.h for float and struct results.
@implementation OSALog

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
