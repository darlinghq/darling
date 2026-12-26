// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls):
// LSOpenWithMenuConstructor -> NSObject (instanceSize=56 omitted, NSSecureCoding=0, NSCopying=0).
@interface LSOpenWithMenuConstructor : NSObject
@end

@implementation LSOpenWithMenuConstructor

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
