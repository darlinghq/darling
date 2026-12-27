/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Hydra/Hydra.h>
#import <darling-stub-forwarding.h>

#define FORWARDING_CLASS(name) \
	@implementation name \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		NSMethodSignature *signature = [super methodSignatureForSelector:selector]; \
		return signature ? signature : DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		NSMethodSignature *signature = [super methodSignatureForSelector:selector]; \
		return signature ? signature : DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	@end

FORWARDING_CLASS(HYDExportParams)
FORWARDING_CLASS(HYDRenderer)
FORWARDING_CLASS(HYDSceneNode)
FORWARDING_CLASS(HYDStageTransformParams)
