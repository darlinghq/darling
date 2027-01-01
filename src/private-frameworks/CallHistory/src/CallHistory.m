// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <stdint.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const kCHCallOccurrenceCallStatusKey = @"kCHCallOccurrenceCallStatusKey";
EXPORT NSString *const kCHCallOccurrenceCallTypeKey = @"kCHCallOccurrenceCallTypeKey";
EXPORT NSString *const kCHCallOccurrenceDataUsageKey = @"kCHCallOccurrenceDataUsageKey";
EXPORT NSString *const kCHCallOccurrenceDateKey = @"kCHCallOccurrenceDateKey";
EXPORT NSString *const kCHCallOccurrenceDurationKey = @"kCHCallOccurrenceDurationKey";
EXPORT NSString *const kCHCallOccurrenceEmergencyImagesCountKey = @"kCHCallOccurrenceEmergencyImagesCountKey";
EXPORT NSString *const kCHCallOccurrenceEmergencyVideosCountKey = @"kCHCallOccurrenceEmergencyVideosCountKey";
EXPORT NSString *const kCHCallOccurrenceUniqueIdKey = @"kCHCallOccurrenceUniqueIdKey";
EXPORT NSString *const kCHCallOccurrenceVerificationStatusKey = @"kCHCallOccurrenceVerificationStatusKey";
EXPORT NSString *const kCHCoalescingStrategyCollapseIfEqual = @"kCHCoalescingStrategyCollapseIfEqual";
EXPORT NSString *const kCHCoalescingStrategyRecents = @"kCHCoalescingStrategyRecents";
EXPORT NSString *const kCHServiceProviderFaceTime = @"com.apple.FaceTime";
EXPORT NSString *const kCHServiceProviderTelephony = @"com.apple.Telephony";

EXPORT const int32_t kCHCallStatusUnknown = 0;
EXPORT const int32_t kCHCallStatusConnectedIncoming = 1;
EXPORT const int32_t kCHCallStatusConnectedOutgoing = 2;
EXPORT const int32_t kCHCallStatusAnsweredElsewhere = 4;
EXPORT const int32_t kCHCallStatusConnected = 7;
EXPORT const int32_t kCHCallStatusMissed = 8;
EXPORT const int32_t kCHCallStatusCancelled = 16;
EXPORT const int32_t kCHCallTypeUnknown = INT32_MIN;
EXPORT const int32_t kCHCallTypeTelephony = 7;
EXPORT const int32_t kCHCallTypeFaceTimeVideo = 8;
EXPORT const int32_t kCHCallTypeFaceTimeAudio = 16;
EXPORT const NSInteger CHCallScreenSharingTypeScreenShareOrRemoteControl = 3;

// Stubs: the methods of these classes are not known. GUESS: there is no history of calls.
DARLING_STUB_CLASS(CHHandle)
DARLING_STUB_CLASS(CHRecentCall)
DARLING_STUB_CLASS(CHSynchronizedLoggable)
DARLING_STUB_SUBCLASS(CHManager, CHSynchronizedLoggable)
