// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <HealthKit/HKSample.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, HKStateOfMindValenceClassification) {
	HKStateOfMindValenceClassificationVeryUnpleasant = 1,
	HKStateOfMindValenceClassificationUnpleasant = 2,
	HKStateOfMindValenceClassificationSlightlyUnpleasant = 3,
	HKStateOfMindValenceClassificationNeutral = 4,
	HKStateOfMindValenceClassificationSlightlyPleasant = 5,
	HKStateOfMindValenceClassificationPleasant = 6,
	HKStateOfMindValenceClassificationVeryPleasant = 7,
} NS_SWIFT_NAME(HKStateOfMind.ValenceClassification);

typedef NS_ENUM(NSInteger, HKStateOfMindLabel) {
	HKStateOfMindLabelAmazed = 1,
	HKStateOfMindLabelAmused = 2,
	HKStateOfMindLabelAngry = 3,
	HKStateOfMindLabelAnxious = 4,
	HKStateOfMindLabelAshamed = 5,
	HKStateOfMindLabelBrave = 6,
	HKStateOfMindLabelCalm = 7,
	HKStateOfMindLabelContent = 8,
	HKStateOfMindLabelDisappointed = 9,
	HKStateOfMindLabelDiscouraged = 10,
	HKStateOfMindLabelDisgusted = 11,
	HKStateOfMindLabelEmbarrassed = 12,
	HKStateOfMindLabelExcited = 13,
	HKStateOfMindLabelFrustrated = 14,
	HKStateOfMindLabelGrateful = 15,
	HKStateOfMindLabelGuilty = 16,
	HKStateOfMindLabelHappy = 17,
	HKStateOfMindLabelHopeless = 18,
	HKStateOfMindLabelIrritated = 19,
	HKStateOfMindLabelJealous = 20,
	HKStateOfMindLabelJoyful = 21,
	HKStateOfMindLabelLonely = 22,
	HKStateOfMindLabelPassionate = 23,
	HKStateOfMindLabelPeaceful = 24,
	HKStateOfMindLabelProud = 25,
	HKStateOfMindLabelRelieved = 26,
	HKStateOfMindLabelSad = 27,
	HKStateOfMindLabelScared = 28,
	HKStateOfMindLabelStressed = 29,
	HKStateOfMindLabelSurprised = 30,
	HKStateOfMindLabelWorried = 31,
	HKStateOfMindLabelAnnoyed = 32,
	HKStateOfMindLabelConfident = 33,
	HKStateOfMindLabelDrained = 34,
	HKStateOfMindLabelHopeful = 35,
	HKStateOfMindLabelIndifferent = 36,
	HKStateOfMindLabelOverwhelmed = 37,
	HKStateOfMindLabelSatisfied = 38,
} NS_SWIFT_NAME(HKStateOfMind.Label);

typedef NS_ENUM(NSInteger, HKStateOfMindAssociation) {
	HKStateOfMindAssociationCommunity = 1,
	HKStateOfMindAssociationCurrentEvents = 2,
	HKStateOfMindAssociationDating = 3,
	HKStateOfMindAssociationEducation = 4,
	HKStateOfMindAssociationFamily = 5,
	HKStateOfMindAssociationFitness = 6,
	HKStateOfMindAssociationFriends = 7,
	HKStateOfMindAssociationHealth = 8,
	HKStateOfMindAssociationHobbies = 9,
	HKStateOfMindAssociationIdentity = 10,
	HKStateOfMindAssociationMoney = 11,
	HKStateOfMindAssociationPartner = 12,
	HKStateOfMindAssociationSelfCare = 13,
	HKStateOfMindAssociationSpirituality = 14,
	HKStateOfMindAssociationTasks = 15,
	HKStateOfMindAssociationTravel = 16,
	HKStateOfMindAssociationWork = 17,
	HKStateOfMindAssociationWeather = 18,
} NS_SWIFT_NAME(HKStateOfMind.Association);

typedef NS_ENUM(NSInteger, HKStateOfMindKind) {
	HKStateOfMindKindMomentaryEmotion = 1,
	HKStateOfMindKindDailyMood = 2,
} NS_SWIFT_NAME(HKStateOfMind.Kind);

@interface HKStateOfMind : HKSample

@property(readonly) HKStateOfMindKind kind;
@property(readonly) double valence; // from -1 to 1
@property(readonly) HKStateOfMindValenceClassification valenceClassification;
@property(readonly, copy) NSArray<NSNumber *> *labels NS_REFINED_FOR_SWIFT;
@property(readonly, copy) NSArray<NSNumber *> *associations NS_REFINED_FOR_SWIFT;

+ (instancetype)stateOfMindWithDate:(NSDate *)date
                               kind:(HKStateOfMindKind)kind
                            valence:(double)valence
                             labels:(NSArray<NSNumber *> *)labels
                       associations:(NSArray<NSNumber *> *)associations NS_REFINED_FOR_SWIFT;
+ (instancetype)stateOfMindWithDate:(NSDate *)date
                               kind:(HKStateOfMindKind)kind
                            valence:(double)valence
                             labels:(NSArray<NSNumber *> *)labels
                       associations:(NSArray<NSNumber *> *)associations
                           metadata:(nullable NSDictionary<NSString *, id> *)metadata NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END
