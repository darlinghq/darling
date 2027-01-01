// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

#import <RemoteConfiguration/RemoteConfiguration.h>
#import <darling-stub-forwarding.h>

// DARLING_STUB_CLASS cannot implement the classes in the header, and answers nil to an unknown initializer.
#define DARLING_RC_STUB_IMPLEMENTATION(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
		if (DarlingStubIsInitializer(invocation.selector)) { \
			id made = [super init]; \
			[invocation setReturnValue:&made]; \
		} \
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

#define DARLING_RC_STUB_CLASS(name) \
	__attribute__((visibility("default"))) \
	@interface name : NSObject \
	@end \
	DARLING_RC_STUB_IMPLEMENTATION(name)

DARLING_RC_STUB_CLASS(RCCachePolicy)
DARLING_RC_STUB_CLASS(RCDebugOverrides)
DARLING_RC_STUB_CLASS(RCDeviceInfo)
DARLING_RC_STUB_CLASS(RCEndpointConfig)
DARLING_RC_STUB_CLASS(RCRequestInfo)
