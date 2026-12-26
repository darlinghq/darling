/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PassKitMacHelperTemp/PassKitMacHelperTemp.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "PassKitMacHelperTemp.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void PassKitMacHelperTempForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define PKM_FWD_CLASS(Cls) \
	PASSKITMACHELPERTEMP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { PassKitMacHelperTempForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { PassKitMacHelperTempForwardInvocation(self, inv); } \
	@end

PKM_FWD_CLASS(PKCatalystPaymentAuthorizationViewController)
PKM_FWD_CLASS(PKExtensionRemoteViewController)
PKM_FWD_CLASS(PKExtensionServiceViewController)
PKM_FWD_CLASS(PKMacSharedPaymentAuthorizationHostProtocolHandler)
PKM_FWD_CLASS(PKPaymentAuthorizationController)
PKM_FWD_CLASS(PKPaymentAuthorizationViewController)
PKM_FWD_CLASS(PKPaymentButton)
PKM_FWD_CLASS(PassKitMacHelper)

#undef PKM_FWD_CLASS
