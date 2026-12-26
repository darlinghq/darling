/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#import <darling-stub-forwarding.h>
#include <unistd.h>

// Observed on macOS 26 (in6-probe9-20261226, p-print-ls):
// BSProcessHandle -> NSObject (NSSecureCoding=0, NSCopying=0), +processHandle returns current process info.
// BSSetMainThreadPriorityFixedForUI(0) returned 0x0; the void (BOOL) signature is assumed.

@implementation BSProcessHandle

@synthesize pid = _pid, bundleIdentifier = _bundleIdentifier, name = _name;

+ (instancetype)processHandle
{
	return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
	if ((self = [super init])) {
		_pid = getpid();
		_bundleIdentifier = [[[NSBundle mainBundle] bundleIdentifier] copy];
		_name = [[[NSProcessInfo processInfo] processName] copy];
	}
	return self;
}

- (void)dealloc
{
	[_bundleIdentifier release];
	[_name release];
	[super dealloc];
}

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

void BSSetMainThreadPriorityFixedForUI(BOOL fixed)
{
	(void)fixed;
}
