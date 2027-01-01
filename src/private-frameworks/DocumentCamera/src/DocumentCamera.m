/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DocumentCamera/DocumentCamera.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "DocumentCamera.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define FORWARDING_CLASS(Cls) \
	@implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
	- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
	@end

FORWARDING_CLASS(ICDocCamImageFilters)
FORWARDING_CLASS(ICDocCamImageQuad)
