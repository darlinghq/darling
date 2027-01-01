// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no device or item is found.
DARLING_STUB_CLASS(SPBTFindingSession)
DARLING_STUB_CLASS(SPBTFindingSessionConfig)
DARLING_STUB_CLASS(SPBeacon)
DARLING_STUB_CLASS(SPBeaconRole)
DARLING_STUB_CLASS(SPBeaconUpdates)
DARLING_STUB_CLASS(SPOwnerSession)

EXPORT NSString *const SPSeparationAlertUserInfoLocationKey = @"SPSeparationAlertUserInfoLocationKey";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const SPBeaconSharingErrorDomain = @"SPBeaconSharingErrorDomain";
EXPORT NSString *const SPCommandErrorDomain = @"SPCommandErrorDomain";
EXPORT NSString *const SPSeparationAlertLeftBehindDevicesCategoryIdentifier = @"SPSeparationAlertLeftBehindDevicesCategoryIdentifier";
EXPORT NSString *const SPSeparationAlertLeftBehindItemsCategoryIdentifier = @"SPSeparationAlertLeftBehindItemsCategoryIdentifier";
EXPORT NSString *const SPSeparationAlertLeftWhileTravelingDevicesCategoryIdentifier = @"SPSeparationAlertLeftWhileTravelingDevicesCategoryIdentifier";
EXPORT NSString *const SPSeparationAlertLeftWhileTravelingItemsCategoryIdentifier = @"SPSeparationAlertLeftWhileTravelingItemsCategoryIdentifier";
EXPORT NSString *const SPSeparationAlertUserInfoBeaconIdentifiersKey = @"SPSeparationAlertUserInfoBeaconIdentifiersKey";
EXPORT NSString *const SPSeparationAlertUserInfoSafeLocationKey = @"SPSeparationAlertUserInfoSafeLocationKey";

// GUESS: the type
EXPORT const NSInteger SPBeaconRoleIdOther = 999;
