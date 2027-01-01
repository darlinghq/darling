// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <HealthKit/HKObject.h>
#import <HealthKit/HKObjectType.h>

NS_ASSUME_NONNULL_BEGIN

@interface HKSample : HKObject

@property(readonly, strong) HKSampleType *sampleType;
@property(readonly, strong) NSDate *startDate;
@property(readonly, strong) NSDate *endDate;
@property(readonly) BOOL hasUndeterminedDuration;

@end

NS_ASSUME_NONNULL_END
