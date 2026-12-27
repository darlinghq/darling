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

NS_ASSUME_NONNULL_END
