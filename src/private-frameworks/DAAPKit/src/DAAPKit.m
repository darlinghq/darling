/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DAAPKit/DAAPKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>

/* Clean-room stub for DAAPKit.framework (Rung 5 metadata + Rung 4 guest probe
   G-batch2-consts + Rung 6 conservative stubs).

   String constants (exact values verified by Rung 4 G-batch2-consts;
   NSString *const vs CFStringRef typing is a GUESS, toll-free bridged). */
__attribute__((visibility("default")))
NSString *const DKDAAPParserErrorDomain = @"DKDAAPParserErrorDomain";

__attribute__((visibility("default")))
NSString *const DKDAAPWriterErrorDomain = @"DKDAAPWriterErrorDomain";

/* C function stubs (Rung 6): exact arity, parameter types, return types,
   encoding/formatting behavior, and Copy-ownership rules are UNKNOWN.
   Each preserves errno, logs to stderr, and returns NULL rather than
   fabricating strings or unsafe ownership transfers. */
static void daapkit_log_unimplemented(const char *func)
{
	int saved_errno = errno;
	fprintf(stderr, "DAAPKit: %s is not implemented\n", func);
	errno = saved_errno;
}

__attribute__((visibility("default")))
void *DKParseUtilitiesCopyStringFromBytes(void)
{
	daapkit_log_unimplemented(__func__);
	return NULL;
}

__attribute__((visibility("default")))
void *NSStringFromDAAPCode(void)
{
	daapkit_log_unimplemented(__func__);
	return NULL;
}

__attribute__((visibility("default")))
void *NSStringFromDAAPValueType(void)
{
	daapkit_log_unimplemented(__func__);
	return NULL;
}

/* Objective-C forwarding stubs: superclass NSObject verified by Rung 4
   G-batch2-consts. Observed macOS instanceSize values are 48 (DKDAAPParser)
   and 40 (DKDAAPWriter); ivar names, types, offsets, selectors, and runtime
   behavior are UNKNOWN, so no _reserved padding or invented selectors are
   declared (intentional clean-room gap: instanceSize equals NSObject). */
@implementation DKDAAPParser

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

@implementation DKDAAPWriter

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
