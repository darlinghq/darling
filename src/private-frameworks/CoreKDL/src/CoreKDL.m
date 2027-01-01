/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreKDL/CoreKDL.h>
#import <darling-stub-forwarding.h>

/* Clean-room Objective-C forwarding stubs for CoreKDL and CoreKDLKext.
   Superclass (NSObject) is a GUESS; ivars, instance sizes, selectors, and
   runtime behavior are UNKNOWN, so no _reserved padding or domain selectors
   are invented.

   Forwarding caveats (<darling-stub-forwarding.h>):
   - Every forwarded call logs "Stub called: %@ in %@" via NSLog.
   - Synthesized signatures type all arguments as objects (capped at 60) and
     write a zero/NULL return value; safe only for void, object, pointer, and
     integer-sized scalar returns, not floating-point, struct returns, or
     out-parameters. */

@implementation CoreKDL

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

@implementation CoreKDLKext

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
