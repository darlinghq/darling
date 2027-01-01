// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no distance or network state is computed.
// FMRelativeDateFormatter formats as a plain NSDateFormatter, not relative to today.
DARLING_STUB_CLASS(FMDistanceCalculator)
DARLING_STUB_CLASS(FMNetworkMonitor)
DARLING_STUB_CLASS_OF(FMRelativeDateFormatter, NSDateFormatter)
DARLING_STUB_CLASS(FMSystemInfo)

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const FMLocalNetworkStatusChangedNotification = @"FMLocalNetworkStatusChangedNotification";
