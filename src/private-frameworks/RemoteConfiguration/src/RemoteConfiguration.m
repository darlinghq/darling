// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

#import <RemoteConfiguration/RemoteConfiguration.h>
#import <darling-stub-class.h>

// DARLING_STUB_CLASS declares the class itself, so it cannot implement the ones in the header.
#define DARLING_RC_STUB_IMPLEMENTATION(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	@end

DARLING_RC_STUB_IMPLEMENTATION(RCConfigurationManager)
DARLING_RC_STUB_IMPLEMENTATION(RCConfigurationSettings)
DARLING_RC_STUB_IMPLEMENTATION(RCNetworkActivity)

DARLING_STUB_CLASS(RCCachePolicy)
DARLING_STUB_CLASS(RCDebugOverrides)
DARLING_STUB_CLASS(RCDeviceInfo)
DARLING_STUB_CLASS(RCEndpointConfig)
DARLING_STUB_CLASS(RCRequestInfo)
