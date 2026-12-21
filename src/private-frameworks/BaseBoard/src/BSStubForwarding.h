/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <darling-stub-forwarding.h>

// Unknown selectors stay forwarded to DarlingStubForwardInvocation, as for the other BaseBoard classes.
#define BS_STUB_FORWARDING \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
} \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
}
