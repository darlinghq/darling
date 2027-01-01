// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Settings. Their contents are not known, here they are two empty pointers.
#define SETTING(name) EXPORT const void *const name[2] = { NULL, NULL };

SETTING(GeoAnalyticsConfig_AnalyticsPipelineEvalModeEnabled)
SETTING(GeoAnalyticsConfig__debug_KeepUploadFiles)
SETTING(GeoAnalyticsConfig__debug_UploadCountersEnabled)
SETTING(GeoAnalyticsConfig_UseriCloudAccountAvailable)
