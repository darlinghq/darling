/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <FaceTimeNameUtility/FaceTimeNameUtility.h>
#import <darling-stub-forwarding.h>

/* GUESS (Rung 6): exact upstream version values are UNKNOWN; 1.0 follows
   the Rung 5 current version (1.0.0) and the string follows the CoreSpotlight
   array convention. */
__attribute__((visibility("default")))
double FaceTimeNameUtilityVersionNumber = 1.0;

__attribute__((visibility("default")))
const unsigned char FaceTimeNameUtilityVersionString[] = "@(#)PROGRAM:FaceTimeNameUtility\n";

/* Clean-room Objective-C forwarding stub for FTNUServiceNames.
   Superclass (NSObject) is a GUESS; ivars, instance size, selectors, and
   runtime behavior are UNKNOWN, so no _reserved padding or domain selectors
   are invented.

   Forwarding caveats (<darling-stub-forwarding.h>):
   - Every forwarded call logs "Stub called: %@ in %@" via NSLog.
   - Synthesized signatures type all arguments as objects (capped at 60) and
     write a zero/NULL return value; safe only for void, object, pointer, and
     integer-sized scalar returns, not floating-point, struct returns, or
     out-parameters. */

@implementation FTNUServiceNames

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
