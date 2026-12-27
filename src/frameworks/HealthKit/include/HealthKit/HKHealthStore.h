// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <HealthKit/HKDefines.h>
#import <HealthKit/HKObject.h>
#import <HealthKit/HKObjectType.h>

NS_ASSUME_NONNULL_BEGIN

// Darling keeps no health data. +isHealthDataAvailable says so, and requests fail with HKErrorHealthDataUnavailable.
@interface HKHealthStore : NSObject

+ (BOOL)isHealthDataAvailable;
- (BOOL)supportsHealthRecords;
- (NSDate *)earliestPermittedSampleDate;

- (HKAuthorizationStatus)authorizationStatusForType:(HKObjectType *)type;
- (void)requestAuthorizationToShareTypes:(nullable NSSet<HKSampleType *> *)typesToShare
                               readTypes:(nullable NSSet<HKObjectType *> *)typesToRead
                              completion:(void (^)(BOOL success, NSError *_Nullable error))completion
    NS_SWIFT_DISABLE_ASYNC;
- (void)getRequestStatusForAuthorizationToShareTypes:(NSSet<HKSampleType *> *)typesToShare
                                           readTypes:(NSSet<HKObjectType *> *)typesToRead
                                          completion:(void (^)(HKAuthorizationRequestStatus requestStatus,
                                                         NSError *_Nullable error))completion
    NS_SWIFT_ASYNC_NAME(statusForAuthorizationRequest(toShare:read:));

- (void)saveObject:(HKObject *)object withCompletion:(void (^)(BOOL success, NSError *_Nullable error))completion;
- (void)saveObjects:(NSArray<HKObject *> *)objects
     withCompletion:(void (^)(BOOL success, NSError *_Nullable error))completion;
- (void)deleteObject:(HKObject *)object withCompletion:(void (^)(BOOL success, NSError *_Nullable error))completion;
- (void)deleteObjects:(NSArray<HKObject *> *)objects
       withCompletion:(void (^)(BOOL success, NSError *_Nullable error))completion;

@end

NS_ASSUME_NONNULL_END
