/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DistributedSensing/DistributedSensing.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "DistributedSensing.m must be compiled with MRC (-fno-objc-arc)"
#endif

DISTRIBUTEDSENSING_EXPORT NSString * const DSErrorDomain = @"DSErrorDomain";

static inline void DistributedSensingForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define DS_FWD_CLASS(Cls) \
	DISTRIBUTEDSENSING_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { DistributedSensingForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { DistributedSensingForwardInvocation(self, inv); } \
	@end

DS_FWD_CLASS(DSClientMotionDataOptions)
DS_FWD_CLASS(DSCoreAnalyticsEventHandler)
DS_FWD_CLASS(DSKeychainPersistence)
DS_FWD_CLASS(DSListener)
DS_FWD_CLASS(DSLogging)
DS_FWD_CLASS(DSMotionListener)
DS_FWD_CLASS(DSProvider)
DS_FWD_CLASS(DSRapportDevice)
DS_FWD_CLASS(DSSessionMetric)
DS_FWD_CLASS(DSMotionStateListenerProxy)
DS_FWD_CLASS(DSMotionProvider)
DS_FWD_CLASS(DSListenerDevice)
DS_FWD_CLASS(DSProviderDevice)

#undef DS_FWD_CLASS
