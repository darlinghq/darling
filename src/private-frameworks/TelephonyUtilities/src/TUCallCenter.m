// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// A stub: answers every message that it does not implement with nil, NO or 0, and logs it.
__attribute__((visibility("default")))
@interface TUCallCenter : NSObject
@end

@implementation TUCallCenter

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end
