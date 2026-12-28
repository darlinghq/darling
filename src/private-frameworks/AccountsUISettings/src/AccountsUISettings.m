/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AccountsUISettings/AccountsUISettings.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AccountsUISettings.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void AccountsUISettingsForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define ACCOUNTSUISETTINGS_FWD_CLASS(Cls) \
	ACCOUNTSUISETTINGS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { AccountsUISettingsForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { AccountsUISettingsForwardInvocation(self, inv); } \
	@end

ACCOUNTSUISETTINGS_FWD_CLASS(ACUISAppAccountSetupController)

#undef ACCOUNTSUISETTINGS_FWD_CLASS
