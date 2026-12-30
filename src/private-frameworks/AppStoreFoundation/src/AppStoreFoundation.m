// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no volume is found.
DARLING_STUB_CLASS(ASFVolume)
DARLING_STUB_CLASS(ASFVolumeMonitor)

EXPORT NSString *const ASFVolumePreferenceKeyIconPath = @"iconPath";
EXPORT NSString *const ASFVolumePreferenceKeyName = @"name";
EXPORT NSString *const ASFVolumePreferenceKeyVolumeID = @"volumeID";
