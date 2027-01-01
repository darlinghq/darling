// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSString *const HKErrorDomain;

typedef NS_ERROR_ENUM(HKErrorDomain, HKErrorCode) {
	HKUnknownError = 0,
	HKErrorHealthDataUnavailable = 1,
	HKErrorHealthDataRestricted = 2,
	HKErrorInvalidArgument = 3,
	HKErrorAuthorizationDenied = 4,
	HKErrorAuthorizationNotDetermined = 5,
	HKErrorDatabaseInaccessible = 6,
	HKErrorUserCanceled = 7,
	HKErrorAnotherWorkoutSessionStarted = 8,
	HKErrorUserExitedWorkoutSession = 9,
	HKErrorRequiredAuthorizationDenied = 10,
	HKErrorNoData = 11,
	HKErrorWorkoutActivityNotAllowed = 12,
	HKErrorDataSizeExceeded = 13,
	HKErrorBackgroundWorkoutSessionNotAllowed = 14,
	HKErrorNotPermissibleForGuestUserMode = 15,
	HKNoError = 0,
};

// The value is a BOOL. A sample of the type menstrual flow needs it.
FOUNDATION_EXPORT NSString *const HKMetadataKeyMenstrualCycleStart;

typedef NS_ENUM(NSInteger, HKAuthorizationStatus) {
	HKAuthorizationStatusNotDetermined = 0,
	HKAuthorizationStatusSharingDenied = 1,
	HKAuthorizationStatusSharingAuthorized = 2,
};

typedef NS_ENUM(NSInteger, HKAuthorizationRequestStatus) {
	HKAuthorizationRequestStatusUnknown = 0,
	HKAuthorizationRequestStatusShouldRequest = 1,
	HKAuthorizationRequestStatusUnnecessary = 2,
};

typedef NS_ENUM(NSInteger, HKCategoryValue) {
	HKCategoryValueNotApplicable = 0,
};

NS_ASSUME_NONNULL_END
