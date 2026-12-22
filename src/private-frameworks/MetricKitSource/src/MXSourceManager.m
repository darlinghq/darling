/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MetricKitSource/MetricKitSource.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>

@implementation MXSourceManager

+ (instancetype)sharedManager
{
	static MXSourceManager *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[MXSourceManager alloc] init];
	});
	return shared;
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
