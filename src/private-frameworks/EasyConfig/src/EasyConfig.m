/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EasyConfig/EasyConfig.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EasyConfig.m must be compiled with MRC (-fno-objc-arc)"
#endif

EASYCONFIG_EXPORT NSString * const EasyConfigDeviceProgressNotification = @"EasyConfigDeviceProgressNotification";
EASYCONFIG_EXPORT NSString * const EasyConfigDeviceStoppedNotification = @"EasyConfigDeviceStoppedNotification";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_Name = @"name";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_PlayPassword = @"playPassword";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_Progress = @"EasyConfigKey_Progress";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_ReasonError = @"EasyConfigKey_ReasonError";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_Response = @"EasyConfigKey_Response";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_WiFiPSK = @"wifiPSK";
EASYCONFIG_EXPORT NSString * const EasyConfigKey_WiFiSSID = @"wifiSSID";

static inline void EasyConfigForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EASYCONFIG_FWD_CLASS(Cls) \
	EASYCONFIG_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EasyConfigForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EasyConfigForwardInvocation(self, inv); } \
	@end

EASYCONFIG_FWD_CLASS(EasyConfigDevice)

#undef EASYCONFIG_FWD_CLASS
