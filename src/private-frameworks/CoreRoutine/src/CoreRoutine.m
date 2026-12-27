// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const RTLocationsOfInterestDidChangeNotification = @"RTLocationsOfInterestDidChangeNotification";
