/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <InAppMessagesCore/InAppMessagesCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "InAppMessagesCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

INAPPMESSAGESCORE_EXPORT NSString * const IAMApplicationDidBecomeActiveEventName = @"applicationDidBecomeActive";
INAPPMESSAGESCORE_EXPORT NSString * const IAMWebProcessShouldDismissPresentationBeforeOpen = @"IAMWebProcessShouldDismissPresentationBeforeOpen";
INAPPMESSAGESCORE_EXPORT NSString * const IAMWebProcessShouldDismissPresentationBeforePerformingAction = @"IAMWebProcessShouldDismissPresentationBeforePerformingAction";

/* GUESS: presence-only in Rung 4 probe; true types, constness, and values unknown. */
INAPPMESSAGESCORE_EXPORT const void * const IAMLogCategoryDefault = NULL;
INAPPMESSAGESCORE_EXPORT const void * const IAMLogCategoryDefault_Oversize = NULL;
INAPPMESSAGESCORE_EXPORT const double InAppMessagesCoreVersionNumber = 1.0;
INAPPMESSAGESCORE_EXPORT const unsigned char InAppMessagesCoreVersionString[] = "@(#)PROGRAM:InAppMessagesCore  PROJECT:InAppMessagesCore-1\n";

static inline void InAppMessagesCoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define IAMC_FWD_CLASS(Cls) \
	INAPPMESSAGESCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { InAppMessagesCoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { InAppMessagesCoreForwardInvocation(self, inv); } \
	@end

IAMC_FWD_CLASS(IAMAction)
IAMC_FWD_CLASS(IAMContent)
IAMC_FWD_CLASS(IAMEvent)
IAMC_FWD_CLASS(IAMFigaroEvent)
IAMC_FWD_CLASS(IAMImage)
IAMC_FWD_CLASS(IAMImpression)
IAMC_FWD_CLASS(IAMMessage)
IAMC_FWD_CLASS(IAMPresentationPolicy)
IAMC_FWD_CLASS(IAMTempTestMessages)
IAMC_FWD_CLASS(IAMCountableEvent)
IAMC_FWD_CLASS(IAMValueEvent)
IAMC_FWD_CLASS(IAMApplicationDidBecomeActiveEvent)

#undef IAMC_FWD_CLASS
