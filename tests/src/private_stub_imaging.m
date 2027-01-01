// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of four private frameworks for image editing that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_imaging.m -framework AppKit

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/NeutrinoKit.framework/NeutrinoKit",
		"NUMaskTransformer:NSObject NUMediaView:NSView ",
		"" },
	{ "/System/Library/PrivateFrameworks/PAImaging.framework/PAImaging",
		"PAAutoCalculatorContext:NSObject PAAutoEnhance:NSObject PACanvasItemView:NSView "
		"PACompositionEditController:PICompositionController PAContentTransform:NSObject PACropController:NSObject "
		"PACropInteractionContext:NSObject PADescriptionSupport:NSObject PAGlobalSettings:NSObject "
		"PAImageContainerLayer:CALayer PAImageItemView:PAItemView PAImageItemViewController:PAItemViewController "
		"PAImageItemViewDefaultMode:PAImageItemViewMode PAImageItemViewMode:NSObject PAImageRenderRequest:NSObject "
		"PAImageType:NSObject PAImaging:NSObject PAItemController:NSObject PAItemView:NSView "
		"PAItemViewConfiguration:NSObject PAItemViewController:NSObject PANeutrinoConversionUtility:NSObject "
		"PANeutrinoImageLayer:CALayer PAOperationEditController:NSObject PAOperationFactory:NSObject "
		"PAOperationFactoryParameters:NSObject PASnapshotLayer:CALayer "
		"PAUnsupportedItemViewController:PAImageItemViewController PAWhiteBalanceController:NSObject ",
		"ImageItemViewControllerDidLoadImageNotificationFinalQualityKey "
		"ImageItemViewControllerDidLoadImageNotificationName "
		"ImageItemViewControllerDidLoadImageNotificationQualityKey "
		"ImageItemViewControllerDidUpdateImageNotificationName "
		"ImageItemViewControllerStatusChangedNotificationName "
		"ImageItemViewControllerStatusChangedNotificationStatusKey kPAImageKeyRender "
		"PAImageItemViewDidChangeDisplayNotification PAImageItemViewOldBackingScaleFactorUserInfoKey "
		"kPAHistogramDefaultCount kPAHistogramExtendedRange PAAnimationDuration OBJC_METACLASS_$_PACanvasItemView "
		"OBJC_METACLASS_$_PACropController OBJC_METACLASS_$_PAItemViewConfiguration " },
	{ "/System/Library/PrivateFrameworks/PAImagingCore.framework/PAImagingCore",
		"PATimer:NSObject RKExportSettings:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/PhotoImaging.framework/PhotoImaging",
		"PIAdjustmentController:NSObject PIAutoLoopAutoCalculator:NUAutoCalculator PIBrushStrokeHistory:NSObject "
		"PIBrushStrokeHistoryEntry:NSObject PICinematicAudioAdjustmentController:PIAdjustmentController "
		"PICleanupAvailability:NSObject PICompositionController:NSObject PICompositionExporter:NSObject "
		"PICompositionExporterAuxiliaryOptions:PICompositionExporterOptions "
		"PICompositionExporterImageOptions:PICompositionExporterOptions PICompositionExporterOptions:NSObject "
		"PICompositionExporterVideoOptions:PICompositionExporterOptions "
		"PIDefinitionAdjustmentController:PIAdjustmentController PIFaceObservationCache:NSObject "
		"PIGlobalSettings:NSObject PILongExposureFusionAutoCalculator:NUAutoCalculator "
		"PIManualRedEyeAutoCalculator:PIRedEyeAutoCalculator "
		"PINoiseReductionAdjustmentController:PIAdjustmentController PIObjectRemoval:NSObject "
		"PIPhotoEditHelper:NSObject PIPipelineFilters:NSObject PIPortraitAutoCalculator:NUAutoCalculator "
		"PIRAWTempTintSampler:NUTagColorSampler PIRawNoiseReductionAdjustmentController:PIAdjustmentController "
		"PIRedEyeAutoCalculator:NUAutoCalculator PIRepairOffsetAutoCalculator:NUAutoCalculator "
		"PIRetouchBrushStroke:NUMutableBrushStroke PISegmentationHelper:NSObject "
		"PISemanticStyleAutoCalculator:NUAutoCalculator PISensitiveContentAnalysisRequest:NURenderRequest "
		"PISharpenAdjustmentController:PIAdjustmentController "
		"PISmartBlackAndWhiteAdjustmentController:PIAdjustmentController "
		"PISmartColorAdjustmentController:PIAdjustmentController "
		"PISmartToneAdjustmentController:PIAdjustmentController PISourceSampler:NUColorSampler "
		"PIThumbnailGenerator:NSObject PIVignetteAdjustmentController:PIAdjustmentController "
		"PIWhiteBalanceAdjustmentController:PIAdjustmentController ",
		"PIApertureRedEyeAdjustmentKey PIAutoLoopAdjustmentKey PICapturedPortraitMajorVersionKey "
		"PICinematicAudioAdjustmentKey PICinematicAudioRenderingStyleOriginal PICropAdjustmentKey "
		"PICurvePointsBKey PICurvePointsGKey PICurvePointsRKey PICurvesAdjustmentKey PIDefinitionAdjustmentKey "
		"PIDepthAdjustmentKey PIDepthApertureKey PIDepthFocusRectKey PIDepthGlassesMatteAllowedKey PIDepthInfoKey "
		"PIEffect3DAdjustmentKey PIEffectAdjustmentKey PIInpaintAdjustmentKey PIInpaintMasksAdjustmentKey "
		"PILevelsAdjustmentKey PILivePhotoKeyFrameAdjustmentKey PIMuteAdjustmentKey PINoiseReductionAdjustmentKey "
		"PIOrientationAdjustmentKey PIPortraitAdjustmentKey PIPortraitDisableStageKey PIPortraitInfoKey "
		"PIPortraitSpillMatteAllowedKey PIPortraitTapToFocusEnabledKey PIPortraitVideoAdjustmentKey "
		"PIRawAdjustmentKey PIRawNoiseReductionAdjustmentKey PIRedEyeAdjustmentKey PIRetouchAdjustmentKey "
		"PISelectiveColorAdjustmentKey PISemanticStyleAdjustmentKey PISemanticStyleCastNone "
		"PISemanticStyleCastStandard PISharpenAdjustmentKey PISlomoAdjustmentKey PISmartBWAdjustmentKey "
		"PISmartColorAdjustmentKey PISmartToneAdjustmentKey PISourceAdjustmentKey PITrimAdjustmentKey "
		"PIVignetteAdjustmentKey PIWhiteBalanceAdjustmentKey PICurvePointsLKey PIAutoLoopFlavorFromString "
		"PIAutoLoopFlavorProducesOnlyVideo PIAutoLoopRecipeGetTimeRangeForFlavor PISemanticStyleCastIsEqual "
		"PISemanticStyleIsRenderSupported " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i][2], wanted)) return dlsym(handles[i], name);
	}
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i][1])) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "ImageItemViewControllerDidLoadImageNotificationFinalQualityKey", "ImageItemViewControllerDidLoadImageNotificationFinalQualityKey" },
		{ "ImageItemViewControllerDidLoadImageNotificationName", "ImageItemViewControllerDidLoadImageNotificationName" },
		{ "ImageItemViewControllerDidLoadImageNotificationQualityKey", "ImageItemViewControllerDidLoadImageNotificationQualityKey" },
		{ "ImageItemViewControllerDidUpdateImageNotificationName", "ImageItemViewControllerDidUpdateImageNotificationName" },
		{ "ImageItemViewControllerStatusChangedNotificationName", "ImageItemViewControllerStatusChangedNotificationName" },
		{ "ImageItemViewControllerStatusChangedNotificationStatusKey", "ImageItemViewControllerStatusChangedNotificationStatusKey" },
		{ "kPAImageKeyRender", "render" },
		{ "PAImageItemViewDidChangeDisplayNotification", "PAImageItemViewDidChangeDisplayNotification" },
		{ "PAImageItemViewOldBackingScaleFactorUserInfoKey", "PAImageItemViewOldBackingScaleFactorUserInfoKey" },
		{ "PIApertureRedEyeAdjustmentKey", "apertureRedEye" },
		{ "PIAutoLoopAdjustmentKey", "autoLoop" },
		{ "PICapturedPortraitMajorVersionKey", "capturedPortraitMajorVersion" },
		{ "PICinematicAudioAdjustmentKey", "cinematicAudio" },
		{ "PICinematicAudioRenderingStyleOriginal", "original" },
		{ "PICropAdjustmentKey", "cropStraighten" },
		{ "PICurvePointsBKey", "blueCurvePoints" },
		{ "PICurvePointsGKey", "greenCurvePoints" },
		{ "PICurvePointsRKey", "redCurvePoints" },
		{ "PICurvesAdjustmentKey", "curves" },
		{ "PIDefinitionAdjustmentKey", "definition" },
		{ "PIDepthAdjustmentKey", "depthEffect" },
		{ "PIDepthApertureKey", "aperture" },
		{ "PIDepthFocusRectKey", "focusRect" },
		{ "PIDepthGlassesMatteAllowedKey", "glassesMatteAllowed" },
		{ "PIDepthInfoKey", "depthInfo" },
		{ "PIEffect3DAdjustmentKey", "effect3D" },
		{ "PIEffectAdjustmentKey", "effect" },
		{ "PIInpaintAdjustmentKey", "inpaint" },
		{ "PIInpaintMasksAdjustmentKey", "inpaintMasks" },
		{ "PILevelsAdjustmentKey", "levels" },
		{ "PILivePhotoKeyFrameAdjustmentKey", "livePhotoKeyFrame" },
		{ "PIMuteAdjustmentKey", "mute" },
		{ "PINoiseReductionAdjustmentKey", "noiseReduction" },
		{ "PIOrientationAdjustmentKey", "orientation" },
		{ "PIPortraitAdjustmentKey", "portraitEffect" },
		{ "PIPortraitDisableStageKey", "portraitDisableStage" },
		{ "PIPortraitInfoKey", "portraitInfo" },
		{ "PIPortraitSpillMatteAllowedKey", "spillMatteAllowed" },
		{ "PIPortraitTapToFocusEnabledKey", "tapToFocusEnabled" },
		{ "PIPortraitVideoAdjustmentKey", "portraitVideo" },
		{ "PIRawAdjustmentKey", "raw" },
		{ "PIRawNoiseReductionAdjustmentKey", "rawNoiseReduction" },
		{ "PIRedEyeAdjustmentKey", "redEye" },
		{ "PIRetouchAdjustmentKey", "retouch" },
		{ "PISelectiveColorAdjustmentKey", "selectiveColor" },
		{ "PISemanticStyleAdjustmentKey", "semanticStyle" },
		{ "PISemanticStyleCastNone", "None" },
		{ "PISemanticStyleCastStandard", "Standard" },
		{ "PISharpenAdjustmentKey", "sharpen" },
		{ "PISlomoAdjustmentKey", "slomo" },
		{ "PISmartBWAdjustmentKey", "smartBlackAndWhite" },
		{ "PISmartColorAdjustmentKey", "smartColor" },
		{ "PISmartToneAdjustmentKey", "smartTone" },
		{ "PISourceAdjustmentKey", "source" },
		{ "PITrimAdjustmentKey", "trim" },
		{ "PIVignetteAdjustmentKey", "vignette" },
		{ "PIWhiteBalanceAdjustmentKey", "whiteBalance" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	NSInteger (*flavor)(NSString *) = find("PIAutoLoopFlavorFromString");
	expect(flavor(@"AutoLoop") == 1 && flavor(@"Mirror") == 2 && flavor(@"LongExposure") == 3, "PIAutoLoopFlavorFromString");
	expect(flavor(@"None") == 0 && flavor(@"Loop") == 0 && flavor(nil) == 0, "PIAutoLoopFlavorFromString, unknown text");
	BOOL (*onlyVideo)(NSInteger) = find("PIAutoLoopFlavorProducesOnlyVideo");
	static const BOOL wanted[] = { NO, YES, YES, NO, YES };
	for (int i = 0; i < 5; i++) expect(onlyVideo(i) == wanted[i], "PIAutoLoopFlavorProducesOnlyVideo");
	BOOL (*equal)(NSString *, NSString *) = find("PISemanticStyleCastIsEqual");
	expect(equal(@"a", [NSMutableString stringWithString:@"a"]) && !equal(@"a", @"b"), "PISemanticStyleCastIsEqual");
	expect(!equal(nil, nil) && !equal(nil, @"a") && !equal(@"a", nil), "PISemanticStyleCastIsEqual(nil)");
	expect(((double (*)(void))find("PAAnimationDuration"))() == 0.25, "PAAnimationDuration");
	expect(*(const NSInteger *)find("kPAHistogramDefaultCount") == 256, "kPAHistogramDefaultCount");
	expect(*(const double *)find("kPAHistogramExtendedRange") == 2, "kPAHistogramExtendedRange");
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
