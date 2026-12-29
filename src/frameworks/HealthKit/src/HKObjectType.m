// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "HKInternal.h"

static const NSTimeInterval day = 24 * 60 * 60;
static NSString *const stateOfMindIdentifier = @"HKDataTypeStateOfMind";

// The limits are not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/healthkit.m.
static const struct {
	HKCategoryTypeIdentifier __unsafe_unretained const *identifier;
	struct HKCategoryLimits limits;
} categories[] = {
	{&HKCategoryTypeIdentifierAppleStandHour, {0, 1, 4 * day}},
	{&HKCategoryTypeIdentifierAppleWalkingSteadinessEvent, {1, 4, 10 * day}},
	{&HKCategoryTypeIdentifierAudioExposureEvent, {1, 1, 4 * day}},
	{&HKCategoryTypeIdentifierCervicalMucusQuality, {1, 5, 14 * day}},
	{&HKCategoryTypeIdentifierContraceptive, {1, 7, 0}},
	{&HKCategoryTypeIdentifierHandwashingEvent, {0, 0, 4 * day}},
	{&HKCategoryTypeIdentifierHeadphoneAudioExposureEvent, {1, 1, 8 * day}},
	{&HKCategoryTypeIdentifierHighHeartRateEvent, {0, 0, 4 * day}},
	{&HKCategoryTypeIdentifierHypertensionEvent, {0, 0, 31 * day}},
	{&HKCategoryTypeIdentifierInfrequentMenstrualCycles, {0, 0, 365 * day}},
	{&HKCategoryTypeIdentifierIntermenstrualBleeding, {0, 0, 14 * day}},
	{&HKCategoryTypeIdentifierIrregularHeartRhythmEvent, {0, 0, 4 * day}},
	{&HKCategoryTypeIdentifierIrregularMenstrualCycles, {0, 0, 365 * day}},
	{&HKCategoryTypeIdentifierLactation, {0, 0, 0}},
	{&HKCategoryTypeIdentifierLowCardioFitnessEvent, {1, 1, 85 * day}},
	{&HKCategoryTypeIdentifierLowHeartRateEvent, {0, 0, 4 * day}},
	{&HKCategoryTypeIdentifierMenstrualFlow, {1, 5, 0}},
	{&HKCategoryTypeIdentifierMindfulSession, {0, 0, 28 * day}},
	{&HKCategoryTypeIdentifierOvulationTestResult, {1, 4, 14 * day}},
	{&HKCategoryTypeIdentifierPersistentIntermenstrualBleeding, {0, 0, 365 * day}},
	{&HKCategoryTypeIdentifierPregnancy, {0, 0, 0}},
	{&HKCategoryTypeIdentifierPregnancyTestResult, {1, 3, 14 * day}},
	{&HKCategoryTypeIdentifierProgesteroneTestResult, {1, 3, 14 * day}},
	{&HKCategoryTypeIdentifierProlongedMenstrualPeriods, {0, 0, 365 * day}},
	{&HKCategoryTypeIdentifierSexualActivity, {0, 0, 14 * day}},
	{&HKCategoryTypeIdentifierSleepAnalysis, {0, 5, 4 * day}},
	{&HKCategoryTypeIdentifierToothbrushingEvent, {0, 0, 4 * day}},
};

@interface HKObjectType ()
- (instancetype)initWithIdentifier:(NSString *)identifier NS_DESIGNATED_INITIALIZER;
@end

// Every type by its identifier.
static NSDictionary<NSString *, HKObjectType *> *allTypes(void) {
	static NSDictionary *types;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSMutableDictionary *made = [NSMutableDictionary dictionary];
		for (size_t i = 0; i < sizeof(categories) / sizeof(categories[0]); i++) {
			HKCategoryType *type = [[HKCategoryType alloc] initWithIdentifier:*categories[i].identifier];
			type.limits = categories[i].limits;
			made[type.identifier] = type;
		}
		made[stateOfMindIdentifier] = [[HKStateOfMindType alloc] initWithIdentifier:stateOfMindIdentifier];
		types = [made copy];
	});
	return types;
}

@implementation HKObjectType

+ (BOOL)supportsSecureCoding {
	return YES;
}

+ (HKCategoryType *)categoryTypeForIdentifier:(HKCategoryTypeIdentifier)identifier {
	HKObjectType *type = identifier ? allTypes()[identifier] : nil;
	return [type isKindOfClass:[HKCategoryType class]] ? (HKCategoryType *)type : nil;
}

+ (HKStateOfMindType *)stateOfMindType {
	return (HKStateOfMindType *)allTypes()[stateOfMindIdentifier];
}

- (instancetype)initWithIdentifier:(NSString *)identifier {
	if ((self = [super init]))
		_identifier = [identifier copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder {
	NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:@"identifier"];
	HKObjectType *type = [identifier isKindOfClass:[NSString class]] ? allTypes()[identifier] : nil;
	return [type isKindOfClass:[self class]] ? type : nil;
}

- (void)encodeWithCoder:(NSCoder *)coder {
	[coder encodeObject:self.identifier forKey:@"identifier"];
}

- (id)copyWithZone:(NSZone *)zone {
	return self;
}

- (BOOL)requiresPerObjectAuthorization {
	return NO;
}

- (NSString *)description {
	return self.identifier;
}

@end

@implementation HKSampleType

- (BOOL)isMinimumDurationRestricted {
	return NO;
}

- (NSTimeInterval)minimumAllowedDuration {
	return 0;
}

- (BOOL)isMaximumDurationRestricted {
	return NO;
}

- (NSTimeInterval)maximumAllowedDuration {
	[NSException raise:NSInvalidArgumentException format:@"The duration of %@ is not restricted", self];
	return 0;
}

- (BOOL)allowsRecalibrationForEstimates {
	return NO;
}

@end

@implementation HKCategoryType

- (BOOL)isMaximumDurationRestricted {
	return self.limits.maximumDuration > 0;
}

- (NSTimeInterval)maximumAllowedDuration {
	return self.isMaximumDurationRestricted ? self.limits.maximumDuration : [super maximumAllowedDuration];
}

@end

@implementation HKStateOfMindType

- (BOOL)isMaximumDurationRestricted {
	return YES;
}

- (NSTimeInterval)maximumAllowedDuration {
	return 4 * day;
}

@end
