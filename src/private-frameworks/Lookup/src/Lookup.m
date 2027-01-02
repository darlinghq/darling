/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Lookup/Lookup.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Lookup.m must be compiled with MRC (-fno-objc-arc)"
#endif

LOOKUP_EXPORT NSString * const LUNotificationPopoverWillClose = @"LUNotificationPopoverWillClose";
LOOKUP_EXPORT NSString * const LUTermOptionDisableSearchTermIndicator = @"LUTermOptionDisableSearchTermIndicator";
LOOKUP_EXPORT NSString * const LUTermOptionKeyClippingRect = @"LUTermOptionKeyClippingRect";
LOOKUP_EXPORT NSString * const LUTermOptionKeyLanguage = @"LUTermOptionKeyLanguage";
LOOKUP_EXPORT NSString * const LUTermOptionKeyPartOfSpeech = @"LUTermOptionKeyPartOfSpeech";
LOOKUP_EXPORT NSString * const LUTermOptionKeyScaleFactor = @"LUTermOptionKeyScaleFactor";
LOOKUP_EXPORT NSString * const LUTermOptionKeySearchContext = @"LUTermOptionKeySearchContext";
LOOKUP_EXPORT NSString * const LUTermOptionKeySearchDomain = @"LUTermOptionKeySearchDomain";
LOOKUP_EXPORT NSString * const LUTermOptionKeySelectionType = @"LUTermOptionKeySelectionType";
LOOKUP_EXPORT NSString * const LUTermOptionKeyTriggerType = @"LUTermOptionKeyTriggerType";

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and values unknown. */
LOOKUP_EXPORT void *LUCanConnectToService(void) { return NULL; }
LOOKUP_EXPORT const double LULookupVersionNumber = 0.0;
LOOKUP_EXPORT const unsigned char LULookupVersionString[] = "";

static inline void LookupForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define LU_FWD_CLASS(Cls) \
	LOOKUP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { LookupForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { LookupForwardInvocation(self, inv); } \
	@end

LU_FWD_CLASS(LULookupDefinitionModule)
LU_FWD_CLASS(LULookupRemoteViewController)
LU_FWD_CLASS(LUPresenter)
LU_FWD_CLASS(LUTextAccessor)

#undef LU_FWD_CLASS
