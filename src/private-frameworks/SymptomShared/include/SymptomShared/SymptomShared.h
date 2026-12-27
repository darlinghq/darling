/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SYMPTOMSHARED_H
#define SYMPTOMSHARED_H

#import <Foundation/Foundation.h>

#ifndef SYMPTOMSHARED_EXPORT
#define SYMPTOMSHARED_EXPORT __attribute__((visibility("default")))
#endif

extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelAnalytics;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonDecayRate;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonDecayedMinimumValue;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyEpsilonValue;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyLastRewardsRetained;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelEpsilonGreedyResetAtNthPull;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelUpperConfidenceBoundConfidenceValue;
extern SYMPTOMSHARED_EXPORT NSString * const kNWPVarModelUpperConfidenceBoundResetAtNthPull;

/* GUESS: Rung 4 probe reported NON_OBJC_OR_FAULT; zero-initialized placeholders. */
extern SYMPTOMSHARED_EXPORT const int kDarwinNotificationHasAlternateAdvice;
extern SYMPTOMSHARED_EXPORT const int kDarwinNotificationMaterialLinkQualityChange;

SYMPTOMSHARED_EXPORT
@interface FunctionalInterfaceUtils : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface NWAppAdvice : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface NWNetworkAdviceUpdate : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface NWNetworkOfInterest : NSObject {
@protected
	/* GUESS: types, order, layout, offsets, and @protected access unknown.
	   Probed LP64 instanceSize 152 (144 above NSObject) < 21 * 8 = 168. */
	int _considerAlternate;
	int _considerAlternateUpdate;
	int _customSignature;
	int _discretionaryTrafficInvited;
	int _flags;
	int _functionalInterfaceType;
	int _interface;
	int _interfaceClass;
	int _interfaceSubtype;
	int _isAny;
	int _isBuiltin;
	int _isThinnedOut;
	int _isTrafficEligible;
	int _linkQuality;
	int _powerCostDL;
	int _powerCostUL;
	int _predictions;
	int _predictionsGeneratedAt;
	int _scopedToLOI;
	int _version;
	int _willGetDiscretionaryTrafficInvites;
}
@end

SYMPTOMSHARED_EXPORT
@interface NWNetworkPredictions : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface NWPVar : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface NWPVarBandit : NWPVar
@end

SYMPTOMSHARED_EXPORT
@interface NWPVarValueItem : NSObject
@end

SYMPTOMSHARED_EXPORT
@interface SFCache : NSObject
@end

#endif
