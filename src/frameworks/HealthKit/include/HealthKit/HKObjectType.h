// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <HealthKit/HKTypeIdentifiers.h>

NS_ASSUME_NONNULL_BEGIN

@class HKCategoryType, HKStateOfMindType;

// The types are unique: asking for a type twice gives the same object.
@interface HKObjectType : NSObject <NSSecureCoding, NSCopying>

@property(readonly, strong) NSString *identifier;

- (instancetype)init NS_UNAVAILABLE;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;

+ (nullable HKCategoryType *)categoryTypeForIdentifier:(HKCategoryTypeIdentifier)identifier;
+ (HKStateOfMindType *)stateOfMindType;

- (BOOL)requiresPerObjectAuthorization;

@end

@interface HKSampleType : HKObjectType

@property(readonly) BOOL isMinimumDurationRestricted;
@property(readonly) BOOL isMaximumDurationRestricted;
@property(readonly) NSTimeInterval minimumAllowedDuration;
// Raises NSInvalidArgumentException if the duration is not restricted.
@property(readonly) NSTimeInterval maximumAllowedDuration;
@property(readonly) BOOL allowsRecalibrationForEstimates;

@end

@interface HKCategoryType : HKSampleType
@end

@interface HKStateOfMindType : HKSampleType
@end

NS_ASSUME_NONNULL_END
