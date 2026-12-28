// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <HealthKit/HKSample.h>

NS_ASSUME_NONNULL_BEGIN

// A value, a duration, dates or metadata that are not allowed raise an exception.
@interface HKCategorySample : HKSample

@property(readonly, strong) HKCategoryType *categoryType;
@property(readonly) NSInteger value;

+ (instancetype)categorySampleWithType:(HKCategoryType *)type
                                 value:(NSInteger)value
                             startDate:(NSDate *)startDate
                               endDate:(NSDate *)endDate;
+ (instancetype)categorySampleWithType:(HKCategoryType *)type
                                 value:(NSInteger)value
                             startDate:(NSDate *)startDate
                               endDate:(NSDate *)endDate
                              metadata:(nullable NSDictionary<NSString *, id> *)metadata;

@end

NS_ASSUME_NONNULL_END
