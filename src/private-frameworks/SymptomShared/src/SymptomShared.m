/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SymptomShared/SymptomShared.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "SymptomShared.m must be compiled with MRC (-fno-objc-arc)"
#endif

SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelAnalytics = @"analytics";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonDecayRate = @"kEpsilonDecayRate";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonDecayedMinimumValue = @"kEpsilonDecayedMinimumValue";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonValue = @"kEpsilonValue";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyLastRewardsRetained = @"kEpsilonLastRewards";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyResetAtNthPull = @"kEpsilonResetAt";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelUpperConfidenceBoundConfidenceValue = @"kUCBConfidenceValue";
SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelUpperConfidenceBoundResetAtNthPull = @"kUCBResetAt";

/* GUESS: Rung 4 probe reported NON_OBJC_OR_FAULT; zero-initialized placeholders. */
SYMPTOMSHARED_EXPORT const int kDarwinNotificationHasAlternateAdvice = 0;
SYMPTOMSHARED_EXPORT const int kDarwinNotificationMaterialLinkQualityChange = 0;

#define SYMPTOMSHARED_FWD_CLASS(Cls) \
	SYMPTOMSHARED_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

SYMPTOMSHARED_FWD_CLASS(FunctionalInterfaceUtils)
SYMPTOMSHARED_FWD_CLASS(NWAppAdvice)
SYMPTOMSHARED_FWD_CLASS(NWNetworkAdviceUpdate)
SYMPTOMSHARED_FWD_CLASS(NWNetworkOfInterest)
SYMPTOMSHARED_FWD_CLASS(NWNetworkPredictions)
SYMPTOMSHARED_FWD_CLASS(NWPVar)
SYMPTOMSHARED_FWD_CLASS(NWPVarBandit)
SYMPTOMSHARED_FWD_CLASS(NWPVarValueItem)
SYMPTOMSHARED_FWD_CLASS(SFCache)
