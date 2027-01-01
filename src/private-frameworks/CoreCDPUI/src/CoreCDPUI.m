/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreCDPUI/CoreCDPUI.h>
#import <darling-stub-forwarding.h>

/* Stub: the methods of these classes are undocumented. A message they do not implement is
   logged and returns nil, NO or 0 (floating-point and structure results are not supported);
   a completion block passed to one is never called. */
#define FORWARDING_CLASS(name) \
	@implementation name \
	+ (NSMethodSignature *)methodSignatureForSelector: (SEL)selector { \
		return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation: (NSInvocation *)invocation { \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector: (SEL)selector { \
		return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation: (NSInvocation *)invocation { \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	@end

FORWARDING_CLASS(CDPUIDeviceToDeviceEncryptionFlowContext)
FORWARDING_CLASS(CDPUIDeviceToDeviceEncryptionHelper)
