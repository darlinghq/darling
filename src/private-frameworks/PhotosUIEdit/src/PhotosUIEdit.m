// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not implemented, so nothing is edited, saved or recorded.
DARLING_STUB_CLASS(PEAdjustmentDataCache)
DARLING_STUB_CLASS(PEEditAction)
DARLING_STUB_SUBCLASS(PEAdjustmentPreset, PEEditAction)
DARLING_STUB_CLASS(PEAdjustmentPresetManager)
DARLING_STUB_CLASS(PEAnalyticsUtility)
DARLING_STUB_CLASS(PEAutoAdjustmentController)
DARLING_STUB_CLASS(PECleanupSegmentAnalyzer)
DARLING_STUB_CLASS(PECopyEditsConfiguration)
DARLING_STUB_CLASS(PEEditActionEventBuilder)
DARLING_STUB_CLASS(PEEditSessionEventBuilder)
DARLING_STUB_CLASS(PEGlobalSettings)
DARLING_STUB_CLASS(PEModelDeliveryManager)
DARLING_STUB_SUBCLASS(PEPasteablePreset, PEAdjustmentPreset)
DARLING_STUB_CLASS(PEPlaybackRateOption)
DARLING_STUB_CLASS(PESCAPReviewManager)
DARLING_STUB_CLASS(PESCAPReviewPayload)
DARLING_STUB_CLASS(PESerializationUtility)
DARLING_STUB_SUBCLASS(PESmartPasteablePreset, PEPasteablePreset)
DARLING_STUB_CLASS(PESpatialAudioMixMode)
DARLING_STUB_CLASS(PESupport)
DARLING_STUB_CLASS(PEValuesCalculator)

EXPORT NSString *const PEAdjustmentApertureErrorDomain = @"PEAdjustmentApertureErrorDomain";
EXPORT NSString *const PEAdjustmentApertureMediaTypeErrorKey = @"PEAdjustmentApertureMediaTypeErrorKey";
EXPORT NSString *const PEAdjustmentDepthErrorDomain = @"PEAdjustmentDepthErrorDomain";
EXPORT NSString *const PEAdjustmentFilterErrorDomain = @"PEAdjustmentFilterErrorDomain";
EXPORT NSString *const PEAdjustmentFilterMediaTypeErrorKey = @"PEAdjustmentFilterMediaTypeErrorKey";
EXPORT NSString *const PEAdjustmentStraightenErrorDomain = @"PEAdjustmentStraightenErrorDomain";
EXPORT NSString *const PEAdjustmentStraightenMediaTypeErrorKey = @"PEAdjustmentStraightenMediaTypeErrorKey";
EXPORT NSString *const PEModelDeliveryErrorDomain = @"PEModelDeliveryError";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const PEAnalyticsEventEditAction = @"PEAnalyticsEventEditAction";
EXPORT NSString *const PEAnalyticsEventEditSession = @"PEAnalyticsEventEditSession";

// Stub: the names of macOS are not known, the text is our own.
EXPORT NSString *PEEditActionTypeString(NSInteger type)
{
	NSLog(@"STUB: PEEditActionTypeString has no name for the type %ld", (long)type);
	return @"unknown";
}

// Stub: there are no translations. As on macOS an unknown key is its own text, and nil gives an empty one.
EXPORT NSString *PELocalizedString(NSString *key)
{
	NSLog(@"STUB: PELocalizedString has no translation for %@", key);
	return key ?: @"";
}

// Stub: the arguments are not known. If one is a pointer for a result, nothing is written there. NULL also reads as NO.
EXPORT void *PEAdjustmentCanApplyAdjustments(void)
{
	NSLog(@"STUB: PEAdjustmentCanApplyAdjustments does nothing");
	return NULL;
}
