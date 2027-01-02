/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <UserSafety/UserSafety.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "UserSafety.m must be compiled with MRC (-fno-objc-arc)"
#endif

USERSAFETY_EXPORT NSString * const USErrorDomain = @"com.apple.UserSafety";
USERSAFETY_EXPORT NSString * const kUserSafetyServiceEntitlement = @"com.apple.usersafety.service";

/* GUESS: observed as TAGGED_OR_NON_OBJC (not NSString) in Rung 4 probe; placeholder only. */
USERSAFETY_EXPORT const void * const kUSLogSubsystem = NULL;

/* GUESS: presence-only in Rung 4 probe; types/values unknown. */
USERSAFETY_EXPORT double UserSafetyVersionNumber = 1.0;
USERSAFETY_EXPORT const unsigned char UserSafetyVersionString[] = "@(#)PROGRAM:UserSafety  PROJECT:UserSafety-1\n";

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
USERSAFETY_EXPORT void *USError(void)
{
	return NULL;
}

USERSAFETY_EXPORT void *USErrorCausedBy(void)
{
	return NULL;
}

static inline void UserSafetyForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define US_FWD_CLASS(Cls) \
	USERSAFETY_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { UserSafetyForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { UserSafetyForwardInvocation(self, inv); } \
	@end

US_FWD_CLASS(USAnalysisEnablementSubscription)
US_FWD_CLASS(USEntitlements)
US_FWD_CLASS(USLog)
US_FWD_CLASS(USManagedSettingsReader)
US_FWD_CLASS(USSensitivityAnalyzer)

#undef US_FWD_CLASS
