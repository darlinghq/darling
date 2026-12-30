// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From NeutrinoCore
@interface NURenderRequest : NSObject
@end
@interface NUAutoCalculator : NURenderRequest
@end
@interface NUColorSampler : NSObject
@end
@interface NUBrushStroke : NSObject
@end
@interface NUMutableBrushStroke : NUBrushStroke
@end
@interface NUTagColorSampler : NUColorSampler
@end

// Stubs: the methods of these classes are not known, so no picture is edited or exported.
DARLING_STUB_CLASS(PIAdjustmentController)
DARLING_STUB_SUBCLASS(PIAutoLoopAutoCalculator, NUAutoCalculator)
DARLING_STUB_CLASS(PIBrushStrokeHistory)
DARLING_STUB_CLASS(PIBrushStrokeHistoryEntry)
DARLING_STUB_SUBCLASS(PICinematicAudioAdjustmentController, PIAdjustmentController)
DARLING_STUB_CLASS(PICleanupAvailability)
DARLING_STUB_CLASS(PICompositionController)
DARLING_STUB_CLASS(PICompositionExporter)
DARLING_STUB_CLASS(PICompositionExporterOptions)
DARLING_STUB_SUBCLASS(PICompositionExporterAuxiliaryOptions, PICompositionExporterOptions)
DARLING_STUB_SUBCLASS(PICompositionExporterImageOptions, PICompositionExporterOptions)
DARLING_STUB_SUBCLASS(PICompositionExporterVideoOptions, PICompositionExporterOptions)
DARLING_STUB_SUBCLASS(PIDefinitionAdjustmentController, PIAdjustmentController)
DARLING_STUB_CLASS(PIFaceObservationCache)
DARLING_STUB_CLASS(PIGlobalSettings)
DARLING_STUB_SUBCLASS(PILongExposureFusionAutoCalculator, NUAutoCalculator)
DARLING_STUB_SUBCLASS(PIRedEyeAutoCalculator, NUAutoCalculator)
DARLING_STUB_SUBCLASS(PIManualRedEyeAutoCalculator, PIRedEyeAutoCalculator)
DARLING_STUB_SUBCLASS(PINoiseReductionAdjustmentController, PIAdjustmentController)
DARLING_STUB_CLASS(PIObjectRemoval)
DARLING_STUB_CLASS(PIPhotoEditHelper)
DARLING_STUB_CLASS(PIPipelineFilters)
DARLING_STUB_SUBCLASS(PIPortraitAutoCalculator, NUAutoCalculator)
DARLING_STUB_SUBCLASS(PIRAWTempTintSampler, NUTagColorSampler)
DARLING_STUB_SUBCLASS(PIRawNoiseReductionAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PIRepairOffsetAutoCalculator, NUAutoCalculator)
DARLING_STUB_SUBCLASS(PIRetouchBrushStroke, NUMutableBrushStroke)
DARLING_STUB_CLASS(PISegmentationHelper)
DARLING_STUB_SUBCLASS(PISemanticStyleAutoCalculator, NUAutoCalculator)
DARLING_STUB_SUBCLASS(PISensitiveContentAnalysisRequest, NURenderRequest)
DARLING_STUB_SUBCLASS(PISharpenAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PISmartBlackAndWhiteAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PISmartColorAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PISmartToneAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PISourceSampler, NUColorSampler)
DARLING_STUB_CLASS(PIThumbnailGenerator)
DARLING_STUB_SUBCLASS(PIVignetteAdjustmentController, PIAdjustmentController)
DARLING_STUB_SUBCLASS(PIWhiteBalanceAdjustmentController, PIAdjustmentController)

EXPORT NSString *const PIApertureRedEyeAdjustmentKey = @"apertureRedEye";
EXPORT NSString *const PIAutoLoopAdjustmentKey = @"autoLoop";
EXPORT NSString *const PICapturedPortraitMajorVersionKey = @"capturedPortraitMajorVersion";
EXPORT NSString *const PICinematicAudioAdjustmentKey = @"cinematicAudio";
EXPORT NSString *const PICinematicAudioRenderingStyleOriginal = @"original";
EXPORT NSString *const PICropAdjustmentKey = @"cropStraighten";
EXPORT NSString *const PICurvePointsBKey = @"blueCurvePoints";
EXPORT NSString *const PICurvePointsGKey = @"greenCurvePoints";
EXPORT NSString *const PICurvePointsRKey = @"redCurvePoints";
EXPORT NSString *const PICurvesAdjustmentKey = @"curves";
EXPORT NSString *const PIDefinitionAdjustmentKey = @"definition";
EXPORT NSString *const PIDepthAdjustmentKey = @"depthEffect";
EXPORT NSString *const PIDepthApertureKey = @"aperture";
EXPORT NSString *const PIDepthFocusRectKey = @"focusRect";
EXPORT NSString *const PIDepthGlassesMatteAllowedKey = @"glassesMatteAllowed";
EXPORT NSString *const PIDepthInfoKey = @"depthInfo";
EXPORT NSString *const PIEffect3DAdjustmentKey = @"effect3D";
EXPORT NSString *const PIEffectAdjustmentKey = @"effect";
EXPORT NSString *const PIInpaintAdjustmentKey = @"inpaint";
EXPORT NSString *const PIInpaintMasksAdjustmentKey = @"inpaintMasks";
EXPORT NSString *const PILevelsAdjustmentKey = @"levels";
EXPORT NSString *const PILivePhotoKeyFrameAdjustmentKey = @"livePhotoKeyFrame";
EXPORT NSString *const PIMuteAdjustmentKey = @"mute";
EXPORT NSString *const PINoiseReductionAdjustmentKey = @"noiseReduction";
EXPORT NSString *const PIOrientationAdjustmentKey = @"orientation";
EXPORT NSString *const PIPortraitAdjustmentKey = @"portraitEffect";
EXPORT NSString *const PIPortraitDisableStageKey = @"portraitDisableStage";
EXPORT NSString *const PIPortraitInfoKey = @"portraitInfo";
EXPORT NSString *const PIPortraitSpillMatteAllowedKey = @"spillMatteAllowed";
EXPORT NSString *const PIPortraitTapToFocusEnabledKey = @"tapToFocusEnabled";
EXPORT NSString *const PIPortraitVideoAdjustmentKey = @"portraitVideo";
EXPORT NSString *const PIRawAdjustmentKey = @"raw";
EXPORT NSString *const PIRawNoiseReductionAdjustmentKey = @"rawNoiseReduction";
EXPORT NSString *const PIRedEyeAdjustmentKey = @"redEye";
EXPORT NSString *const PIRetouchAdjustmentKey = @"retouch";
EXPORT NSString *const PISelectiveColorAdjustmentKey = @"selectiveColor";
EXPORT NSString *const PISemanticStyleAdjustmentKey = @"semanticStyle";
EXPORT NSString *const PISemanticStyleCastNone = @"None";
EXPORT NSString *const PISemanticStyleCastStandard = @"Standard";
EXPORT NSString *const PISharpenAdjustmentKey = @"sharpen";
EXPORT NSString *const PISlomoAdjustmentKey = @"slomo";
EXPORT NSString *const PISmartBWAdjustmentKey = @"smartBlackAndWhite";
EXPORT NSString *const PISmartColorAdjustmentKey = @"smartColor";
EXPORT NSString *const PISmartToneAdjustmentKey = @"smartTone";
EXPORT NSString *const PISourceAdjustmentKey = @"source";
EXPORT NSString *const PITrimAdjustmentKey = @"trim";
EXPORT NSString *const PIVignetteAdjustmentKey = @"vignette";
EXPORT NSString *const PIWhiteBalanceAdjustmentKey = @"whiteBalance";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const PICurvePointsLKey = @"PICurvePointsLKey";

// GUESS: the names of the flavors are our own.
enum { flavorNone, flavorLoop, flavorMirror, flavorLongExposure };

// GUESS: there are no other texts. These three were found by guessing.
EXPORT NSInteger PIAutoLoopFlavorFromString(NSString *text)
{
	if ([text isEqualToString:@"AutoLoop"]) return flavorLoop;
	if ([text isEqualToString:@"Mirror"]) return flavorMirror;
	if ([text isEqualToString:@"LongExposure"]) return flavorLongExposure;
	return flavorNone;
}

EXPORT BOOL PIAutoLoopFlavorProducesOnlyVideo(NSInteger flavor)
{
	return flavor != flavorNone && flavor != flavorLongExposure;
}

EXPORT BOOL PISemanticStyleCastIsEqual(NSString *cast, NSString *other)
{
	return [cast isEqualToString:other];
}

// GUESS: there are no arguments.
EXPORT BOOL PISemanticStyleIsRenderSupported(void)
{
	return NO;
}

// The name suggests a time range. If it is returned as a structure or through a pointer, nothing is written there.
// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(PIAutoLoopRecipeGetTimeRangeForFlavor)
