// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <HealthKit/HealthKit.h>

NS_ASSUME_NONNULL_BEGIN

// What a category type allows. No maximum duration is 0.
struct HKCategoryLimits {
	int minimumValue;
	int maximumValue;
	NSTimeInterval maximumDuration;
};

@interface HKCategoryType ()
@property struct HKCategoryLimits limits;
@end

@interface HKObject ()
- (instancetype)initWithMetadata:(nullable NSDictionary<NSString *, id> *)metadata;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
// Why the object is not allowed, or nil.
- (nullable NSString *)validationFailure;
// Raises if the object is not allowed.
- (instancetype)validated;
@end

@interface HKSample ()
- (instancetype)initWithType:(HKSampleType *)type
                   startDate:(NSDate *)startDate
                     endDate:(NSDate *)endDate
                    metadata:(nullable NSDictionary<NSString *, id> *)metadata;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
@end

NS_ASSUME_NONNULL_END
