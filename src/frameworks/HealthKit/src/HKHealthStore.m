// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <HealthKit/HKHealthStore.h>

static NSError *unavailable(void) {
	return [NSError errorWithDomain:HKErrorDomain
	                           code:HKErrorHealthDataUnavailable
	                       userInfo:@{NSLocalizedDescriptionKey : @"Darling keeps no health data."}];
}

// The completion handlers are not called on the main thread.
static void finish(dispatch_block_t block) {
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), block);
}

@implementation HKHealthStore

+ (BOOL)isHealthDataAvailable {
	return NO;
}

- (BOOL)supportsHealthRecords {
	return NO;
}

- (NSDate *)earliestPermittedSampleDate {
	return [NSDate distantPast];
}

- (HKAuthorizationStatus)authorizationStatusForType:(HKObjectType *)type {
	return HKAuthorizationStatusNotDetermined;
}

- (void)requestAuthorizationToShareTypes:(NSSet<HKSampleType *> *)typesToShare
                               readTypes:(NSSet<HKObjectType *> *)typesToRead
                              completion:(void (^)(BOOL, NSError *))completion {
	if (typesToShare.count == 0 && typesToRead.count == 0)
		[NSException raise:NSInvalidArgumentException format:@"There is no type to ask for"];
	finish(^{ completion(NO, unavailable()); });
}

- (void)getRequestStatusForAuthorizationToShareTypes:(NSSet<HKSampleType *> *)typesToShare
                                           readTypes:(NSSet<HKObjectType *> *)typesToRead
                                          completion:(void (^)(HKAuthorizationRequestStatus, NSError *))completion {
	finish(^{ completion(HKAuthorizationRequestStatusUnknown, unavailable()); });
}

- (void)saveObject:(HKObject *)object withCompletion:(void (^)(BOOL, NSError *))completion {
	finish(^{ completion(NO, unavailable()); });
}

- (void)saveObjects:(NSArray<HKObject *> *)objects withCompletion:(void (^)(BOOL, NSError *))completion {
	finish(^{ completion(NO, unavailable()); });
}

- (void)deleteObject:(HKObject *)object withCompletion:(void (^)(BOOL, NSError *))completion {
	finish(^{ completion(NO, unavailable()); });
}

- (void)deleteObjects:(NSArray<HKObject *> *)objects withCompletion:(void (^)(BOOL, NSError *))completion {
	finish(^{ completion(NO, unavailable()); });
}

@end
