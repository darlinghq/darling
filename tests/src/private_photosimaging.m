// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of the private frameworks PhotosImagingFoundation and Geode that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_photosimaging.m -framework AppKit

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/Geode.framework/Geode",
		"DGAutoLoopOperation:DGOperation DGBrushCursor:NSObject DGBrushStroke:NSObject "
		"DGCurvesOperation:DGOperation DGImageBuffer:NSObject DGLevelsOperation:DGOperation "
		"DGMutableBrushStroke:DGBrushStroke DGMutableImageBuffer:DGImageBuffer DGOperation:IPAEditOperation "
		"DGOperationMgr:NSObject DGPortraitEffectOperation:DGOperation DGRetouchUtils:NSObject "
		"DGSelectiveColorOperation:DGOperation IPAOperation:DGOperation IPAPhotoEffect:NSObject "
		"IPAPhotoEffectOperation:IPAOperation PACGImage:NSObject PALog:NSObject ",
		"IPAPhotoEffectOperation_Input_EffectIntensity IPAPhotoEffectOperation_Input_EffectNumber "
		"IPAPhotoEffectOperation_Input_EffectVersion kDGAttributeHidden kDGAttributeInterfaceType "
		"kDGAttributeMenuLabelKeys kDGAttributeTypeMaster kDGInterfaceCustomView kDGInterfaceMenu "
		"kDGInterfaceSlider kDGLevelsInputBlackDstBlue kDGLevelsInputBlackDstGreen kDGLevelsInputBlackDstRed "
		"kDGLevelsInputBlackDstRGB kDGLevelsInputBlackSrcBlue kDGLevelsInputBlackSrcGreen "
		"kDGLevelsInputBlackSrcRed kDGLevelsInputBlackSrcRGB kDGLevelsInputHilightDstBlue "
		"kDGLevelsInputHilightDstGreen kDGLevelsInputHilightDstRed kDGLevelsInputHilightDstRGB "
		"kDGLevelsInputHilightSrcBlue kDGLevelsInputHilightSrcGreen kDGLevelsInputHilightSrcRed "
		"kDGLevelsInputHilightSrcRGB kDGLevelsInputMidDstBlue kDGLevelsInputMidDstGreen kDGLevelsInputMidDstRed "
		"kDGLevelsInputMidDstRGB kDGLevelsInputMidSrcBlue kDGLevelsInputMidSrcGreen kDGLevelsInputMidSrcRed "
		"kDGLevelsInputMidSrcRGB kDGLevelsInputMode kDGLevelsInputShadowDstBlue kDGLevelsInputShadowDstGreen "
		"kDGLevelsInputShadowDstRed kDGLevelsInputShadowDstRGB kDGLevelsInputShadowSrcBlue "
		"kDGLevelsInputShadowSrcGreen kDGLevelsInputShadowSrcRed kDGLevelsInputShadowSrcRGB "
		"kDGLevelsInputWhiteDstBlue kDGLevelsInputWhiteDstGreen kDGLevelsInputWhiteDstRed "
		"kDGLevelsInputWhiteDstRGB kDGLevelsInputWhiteSrcBlue kDGLevelsInputWhiteSrcGreen "
		"kDGLevelsInputWhiteSrcRed kDGLevelsInputWhiteSrcRGB kDGOperationIdentifier_Definition2 "
		"kDGOperationIdentifier_RAWReduceNoise kDGOperationIdentifier_VignetteEffect "
		"kDGOperationSmartTone_InputLocalLight kDGOperationWhiteBalance_InputColorType "
		"kDGOperationWhiteBalance_InputFaceWarmth kDGOperationWhiteBalance_InputGrayWarmth "
		"kDGOperationWhiteBalance_InputTemperature kDGOperationWhiteBalance_InputTint "
		"kDGOperationWhiteBalance_WarmTemp kDGOperationWhiteBalance_WarmTint kDGRedEyeInputSizeKey "
		"PAImagingErrorDomain kDGOperationIdentifier_Color kDGOperationIdentifier_Curves "
		"kDGOperationIdentifier_Levels kDGOperationIdentifier_NoiseReduction kDGOperationIdentifier_ProEdgeSharpen "
		"kDGOperationIdentifier_RawDecode kDGOperationIdentifier_RedEye kDGOperationIdentifier_SelectiveColor "
		"PANonLocalizedErrorKey DGZeroRect kDGFormatI8 kDGAttributeMax kDGAttributeMin kDGAttributeSliderMax "
		"kDGAttributeSliderMin CGPointOffset CGRectScale CGVectorScale DGIntersectionRect DG_RGBToTempTint "
		"DGUnionRect DG_XYToTempTint_dng roundDGCurvePoint " },
	{ "/System/Library/PrivateFrameworks/PhotosImagingFoundation.framework/PhotosImagingFoundation",
		"IPAColorProfile:NSObject IPAEditOperation:NSObject IPAImageSizePolicy:NSObject ",
		"IPALivePhotoAdjustment_AutoLoop_Flavor_AutoLoop IPALivePhotoAdjustment_AutoLoop_Flavor_LongExposure "
		"IPALivePhotoAdjustment_AutoLoop_Flavor_Mirror IPALivePhotoAdjustment_AutoLoop_Flavor "
		"IPALivePhotoAdjustment_AutoLoop_Identifier IPALivePhotoAdjustment_AutoLoop_Recipe "
		"IPALivePhotoAdjustment_HighResolutionFusion_Identifier IPALivePhotoAdjustment_KeyFrame_Identifier "
		"IPALivePhotoAdjustment_Mute_Identifier IPAPhotoAdjustment_CinematicDepthEffect_Identifier "
		"IPAPhotoAdjustment_Crop_Identifier IPAPhotoAdjustment_DepthEffect_Aperture "
		"IPAPhotoAdjustment_DepthEffect_DepthInfo IPAPhotoAdjustment_DepthEffect_FocusRect "
		"IPAPhotoAdjustment_DepthEffect_GlassesMatteAllowed IPAPhotoAdjustment_DepthEffect_Identifier "
		"IPAPhotoAdjustment_Effect_Identifier IPAPhotoAdjustment_PortraitEffect_Identifier "
		"IPAPhotoAdjustment_PortraitEffect_PortraitEffectFilterName IPAPhotoAdjustment_PortraitEffect_PortraitInfo "
		"IPAPhotoAdjustment_PortraitEffect_SpillMatteAllowed IPAPhotoAdjustment_PortraitEffect_Strength "
		"IPAPhotoAdjustment_RedEyeBB_Identifier IPAPhotoAdjustment_Retouch_Identifier "
		"IPAPhotoAdjustment_SloMo_Identifier IPAPhotoAdjustment_SmartBlackAndWhite_Identifier "
		"IPAPhotoAdjustment_SmartColor_Identifier IPAPhotoAdjustment_SmartTone_Identifier "
		"IPAPhotoAdjustment_SpatialAudio_Identifier IPAPhotoAdjustment_WhiteBalance_Identifier "
		"IPAVideoAdjustment_Trim_Identifier IPAVideoAdjustment_Trim_Key_EndTime "
		"IPAVideoAdjustment_Trim_Key_StartTime IPAAdjustmentOriginator_iOS_Camera "
		"IPAAdjustmentOriginator_iOS_Photos IPAAdjustmentOriginator_OSX_Legacy IPAAdjustmentOriginator_OSX_Photos "
		"IPAAdjustmentOriginator_Unknown IPADestructiveVideoAdjustmentFormat "
		"IPAPhotoAdjustment_PosterFrame_Identifier IPAUnknownAdjustmentFormat IPAVideoLogComponent "
		"PAAutoCalculator_Identifier_CurvesGrayscale_v2 PAAutoCalculator_Identifier_CurvesSeparateChannels "
		"PAAutoCalculator_Identifier_Default PAAutoCalculator_Identifier_LevelsLuminance "
		"PAAutoCalculator_Identifier_LevelsRGB PFZeroIntSize IPAOrientationConcat "
		"IPAOrientationFromClockwiseRotation IPAOrientationInverse IPAOrientationIsValid "
		"IPAOrientationMakeTransformWithSize IPAOrientationName IPAOrientationTransformImagePoint "
		"IPAOrientationTransformImageSize IPAOrientationTransformVector PAAbsolutePointInRect "
		"PAAspectRatioConformHeight PAAspectRatioConformWidth PAAspectRatioIsEqual PAAspectRatioMake "
		"PAAspectRatioValue PAAspectRatioWithOrientation PANSAffineTransformWithCGAffineTransform "
		"PARectAspectConstrain PARectEnforceMinimumSizeAndAspectRatio PARectRescaleRelativeXY "
		"PARectResizeByMovingRelativePoint PARectResizeToFitInRect PARelativePointInRect PFPointMapToRect "
		"PFRectAlignWithRect PFRectCenteredScaleToContain PFRectCenteredScaleToFillByCropping "
		"PFRectCenteredScaleToFill PFRectCenteredScaleToFit PFRectContainPoint PFRectFromPoints PFRectMapRect "
		"PFRectPoint PFRectScale PFRectScaleToFill PFRectUniformScale " },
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
		{ "IPAPhotoEffectOperation_Input_EffectIntensity", "effectIntensity" },
		{ "IPAPhotoEffectOperation_Input_EffectNumber", "effectNumber" },
		{ "IPAPhotoEffectOperation_Input_EffectVersion", "effectVersion" },
		{ "kDGAttributeHidden", "DGAttributeHidden" },
		{ "kDGAttributeInterfaceType", "DGAttributeInterfaceType" },
		{ "kDGAttributeMenuLabelKeys", "DGAttributeMenuLabelKeys" },
		{ "kDGAttributeTypeMaster", "DGAttributeTypeMaster" },
		{ "kDGInterfaceCustomView", "DGInterfaceCustomView" },
		{ "kDGInterfaceMenu", "DGInterfaceMenu" },
		{ "kDGInterfaceSlider", "DGInterfaceSlider" },
		{ "kDGLevelsInputBlackDstBlue", "inputBlackDstBlue" },
		{ "kDGLevelsInputBlackDstGreen", "inputBlackDstGreen" },
		{ "kDGLevelsInputBlackDstRed", "inputBlackDstRed" },
		{ "kDGLevelsInputBlackDstRGB", "inputBlackDstRGB" },
		{ "kDGLevelsInputBlackSrcBlue", "inputBlackSrcBlue" },
		{ "kDGLevelsInputBlackSrcGreen", "inputBlackSrcGreen" },
		{ "kDGLevelsInputBlackSrcRed", "inputBlackSrcRed" },
		{ "kDGLevelsInputBlackSrcRGB", "inputBlackSrcRGB" },
		{ "kDGLevelsInputHilightDstBlue", "inputHilightDstBlue" },
		{ "kDGLevelsInputHilightDstGreen", "inputHilightDstGreen" },
		{ "kDGLevelsInputHilightDstRed", "inputHilightDstRed" },
		{ "kDGLevelsInputHilightDstRGB", "inputHilightDstRGB" },
		{ "kDGLevelsInputHilightSrcBlue", "inputHilightSrcBlue" },
		{ "kDGLevelsInputHilightSrcGreen", "inputHilightSrcGreen" },
		{ "kDGLevelsInputHilightSrcRed", "inputHilightSrcRed" },
		{ "kDGLevelsInputHilightSrcRGB", "inputHilightSrcRGB" },
		{ "kDGLevelsInputMidDstBlue", "inputMidDstBlue" },
		{ "kDGLevelsInputMidDstGreen", "inputMidDstGreen" },
		{ "kDGLevelsInputMidDstRed", "inputMidDstRed" },
		{ "kDGLevelsInputMidDstRGB", "inputMidDstRGB" },
		{ "kDGLevelsInputMidSrcBlue", "inputMidSrcBlue" },
		{ "kDGLevelsInputMidSrcGreen", "inputMidSrcGreen" },
		{ "kDGLevelsInputMidSrcRed", "inputMidSrcRed" },
		{ "kDGLevelsInputMidSrcRGB", "inputMidSrcRGB" },
		{ "kDGLevelsInputMode", "inputMode" },
		{ "kDGLevelsInputShadowDstBlue", "inputShadowDstBlue" },
		{ "kDGLevelsInputShadowDstGreen", "inputShadowDstGreen" },
		{ "kDGLevelsInputShadowDstRed", "inputShadowDstRed" },
		{ "kDGLevelsInputShadowDstRGB", "inputShadowDstRGB" },
		{ "kDGLevelsInputShadowSrcBlue", "inputShadowSrcBlue" },
		{ "kDGLevelsInputShadowSrcGreen", "inputShadowSrcGreen" },
		{ "kDGLevelsInputShadowSrcRed", "inputShadowSrcRed" },
		{ "kDGLevelsInputShadowSrcRGB", "inputShadowSrcRGB" },
		{ "kDGLevelsInputWhiteDstBlue", "inputWhiteDstBlue" },
		{ "kDGLevelsInputWhiteDstGreen", "inputWhiteDstGreen" },
		{ "kDGLevelsInputWhiteDstRed", "inputWhiteDstRed" },
		{ "kDGLevelsInputWhiteDstRGB", "inputWhiteDstRGB" },
		{ "kDGLevelsInputWhiteSrcBlue", "inputWhiteSrcBlue" },
		{ "kDGLevelsInputWhiteSrcGreen", "inputWhiteSrcGreen" },
		{ "kDGLevelsInputWhiteSrcRed", "inputWhiteSrcRed" },
		{ "kDGLevelsInputWhiteSrcRGB", "inputWhiteSrcRGB" },
		{ "kDGOperationIdentifier_Definition2", "DGDefinition2Operation" },
		{ "kDGOperationIdentifier_RAWReduceNoise", "DGRAWReduceNoiseOperation" },
		{ "kDGOperationIdentifier_VignetteEffect", "DGVignetteEffectOperation" },
		{ "kDGOperationSmartTone_InputLocalLight", "inputLocalLight" },
		{ "kDGOperationWhiteBalance_InputColorType", "inputColorType" },
		{ "kDGOperationWhiteBalance_InputFaceWarmth", "inputFaceWarmth" },
		{ "kDGOperationWhiteBalance_InputGrayWarmth", "inputGrayWarmth" },
		{ "kDGOperationWhiteBalance_InputTemperature", "inputTemperature" },
		{ "kDGOperationWhiteBalance_InputTint", "inputTint" },
		{ "kDGOperationWhiteBalance_WarmTemp", "warmTemp" },
		{ "kDGOperationWhiteBalance_WarmTint", "warmTint" },
		{ "kDGRedEyeInputSizeKey", "inputSize" },
		{ "PAImagingErrorDomain", "PAImagingErrorDomain" },
		{ "IPALivePhotoAdjustment_AutoLoop_Flavor_AutoLoop", "AutoLoop" },
		{ "IPALivePhotoAdjustment_AutoLoop_Flavor_LongExposure", "LongExposure" },
		{ "IPALivePhotoAdjustment_AutoLoop_Flavor_Mirror", "Mirror" },
		{ "IPALivePhotoAdjustment_AutoLoop_Flavor", "flavor" },
		{ "IPALivePhotoAdjustment_AutoLoop_Identifier", "AutoLoop" },
		{ "IPALivePhotoAdjustment_AutoLoop_Recipe", "recipe" },
		{ "IPALivePhotoAdjustment_HighResolutionFusion_Identifier", "HighResolutionFusion" },
		{ "IPALivePhotoAdjustment_KeyFrame_Identifier", "LivePhotoKeyFrame" },
		{ "IPALivePhotoAdjustment_Mute_Identifier", "Mute" },
		{ "IPAPhotoAdjustment_CinematicDepthEffect_Identifier", "CinematicDepthEffect" },
		{ "IPAPhotoAdjustment_Crop_Identifier", "Crop" },
		{ "IPAPhotoAdjustment_DepthEffect_Aperture", "aperture" },
		{ "IPAPhotoAdjustment_DepthEffect_DepthInfo", "depthInfo" },
		{ "IPAPhotoAdjustment_DepthEffect_FocusRect", "focusRect" },
		{ "IPAPhotoAdjustment_DepthEffect_GlassesMatteAllowed", "glassesMatteAllowed" },
		{ "IPAPhotoAdjustment_DepthEffect_Identifier", "DepthEffect" },
		{ "IPAPhotoAdjustment_Effect_Identifier", "Effect" },
		{ "IPAPhotoAdjustment_PortraitEffect_Identifier", "PortraitEffect" },
		{ "IPAPhotoAdjustment_PortraitEffect_PortraitEffectFilterName", "portraitEffectFilterName" },
		{ "IPAPhotoAdjustment_PortraitEffect_PortraitInfo", "portraitInfo" },
		{ "IPAPhotoAdjustment_PortraitEffect_SpillMatteAllowed", "spillMatteAllowed" },
		{ "IPAPhotoAdjustment_PortraitEffect_Strength", "strength" },
		{ "IPAPhotoAdjustment_RedEyeBB_Identifier", "RedEyeBB" },
		{ "IPAPhotoAdjustment_Retouch_Identifier", "Retouch" },
		{ "IPAPhotoAdjustment_SloMo_Identifier", "SlowMotion" },
		{ "IPAPhotoAdjustment_SmartBlackAndWhite_Identifier", "SmartBlackAndWhite" },
		{ "IPAPhotoAdjustment_SmartColor_Identifier", "SmartColor" },
		{ "IPAPhotoAdjustment_SmartTone_Identifier", "SmartTone" },
		{ "IPAPhotoAdjustment_SpatialAudio_Identifier", "SpatialAudio" },
		{ "IPAPhotoAdjustment_WhiteBalance_Identifier", "WhiteBalance" },
		{ "IPAVideoAdjustment_Trim_Identifier", "Trim" },
		{ "IPAVideoAdjustment_Trim_Key_EndTime", "endTime" },
		{ "IPAVideoAdjustment_Trim_Key_StartTime", "startTime" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static BOOL near(const CGFloat *result, const CGFloat *wanted, int count)
{
	for (int i = 0; i < count; i++) {
		if (!(fabs(result[i] - wanted[i]) <= 1e-4 * fmax(1, fabs(wanted[i])))) return NO;
	}
	return YES;
}
#define RECT(name, type, arguments, ...) \
	do { \
		CGRect result = ((CGRect (*)type)find(#name))arguments; \
		expect(near((CGFloat *)&result, (CGFloat[]){ __VA_ARGS__ }, 4), #name #arguments); \
	} while (0)
#define POINT(name, type, arguments, ...) \
	do { \
		CGPoint result = ((CGPoint (*)type)find(#name))arguments; \
		expect(near((CGFloat *)&result, (CGFloat[]){ __VA_ARGS__ }, 2), #name #arguments); \
	} while (0)
#define P CGPointMake
typedef struct {
	NSInteger width, height;
} IntSize;

static const CGRect start = { { 10, 20 }, { 100, 50 } }, tall = { { 10, 20 }, { 50, 100 } }, big = { { 5, 7 }, { 300, 200 } };
static const CGRect small = { { 1, 2 }, { 40, 80 } }, flat = { { 1, 2 }, { 0, 0 } }, corner = { { 0, 0 }, { 60, 60 } };

static void testOrientations(void)
{
	BOOL (*valid)(NSInteger) = find("IPAOrientationIsValid");
	NSInteger (*inverse)(NSInteger) = find("IPAOrientationInverse");
	NSInteger (*concat)(NSInteger, NSInteger) = find("IPAOrientationConcat");
	NSInteger (*rotation)(NSInteger) = find("IPAOrientationFromClockwiseRotation");
	NSString *(*name)(NSInteger) = find("IPAOrientationName");
	CGAffineTransform (*matrix)(NSInteger, CGSize) = find("IPAOrientationMakeTransformWithSize");
	static const int inverses[] = { 0, 1, 2, 3, 4, 5, 8, 7, 6 };
	static const char *const products[] = { "", "12345678", "21438765", "34127856", "43216587", "56781234", "65874321", "78563412", "87652143" };
	static const CGFloat matrices[][6] = { { 1, 0, 0, 1, 0, 0 }, { 1, 0, 0, 1, 0, 0 }, { -1, 0, 0, 1, 100, 0 }, { -1, 0, 0, -1, 100, 50 }, { 1, 0, 0, -1, 0, 50 }, { 0, -1, -1, 0, 50, 100 }, { 0, -1, 1, 0, 0, 100 }, { 0, 1, 1, 0, 0, 0 }, { 0, 1, -1, 0, 50, 0 } };
	static const CGFloat points[][2] = { { 0, 0 }, { 100, 50 }, { -90, 50 }, { -90, -30 }, { 100, -30 }, { -30, -90 }, { 50, -90 }, { 50, 100 }, { -30, 100 } };
	static const CGFloat vectors[][2] = { { 10, 20 }, { 10, 20 }, { -10, 20 }, { -10, -20 }, { 10, -20 }, { -20, -10 }, { 20, -10 }, { 20, 10 }, { -20, 10 } };
	expect(!valid(-1) && !valid(0) && !valid(9), "IPAOrientationIsValid, no orientation");
	for (NSInteger i = 1; i <= 8; i++) {
		expect(valid(i), "IPAOrientationIsValid");
		expect(inverse(i) == inverses[i], "IPAOrientationInverse");
		for (NSInteger j = 1; j <= 8; j++) expect(concat(i, j) == products[i][j - 1] - '0', "IPAOrientationConcat");
		expect([name(i) length] > 0, "IPAOrientationName");
		CGAffineTransform t = matrix(i, CGSizeMake(100, 50));
		expect(near((CGFloat *)&t, matrices[i], 6), "IPAOrientationMakeTransformWithSize");
		POINT(IPAOrientationTransformImagePoint, (NSInteger, CGSize, CGPoint), (i, CGSizeMake(10, 20), P(100, 50)), points[i][0], points[i][1]);
		POINT(IPAOrientationTransformVector, (NSInteger, CGPoint), (i, P(10, 20)), vectors[i][0], vectors[i][1]);
		POINT(IPAOrientationTransformImageSize, (NSInteger, CGPoint), (i, P(100, 50)), i < 5 ? 100 : 50, i < 5 ? 50 : 100);
	}
	static const int turns[][2] = { { 0, 1 }, { 90, 6 }, { 180, 3 }, { 270, 8 }, { 360, 1 }, { -90, 8 }, { 45, 1 }, { 450, 6 }, { -180, 3 }, { -270, 6 }, { 720, 1 }, { 89, 1 }, { 91, 6 }, { 135, 6 }, { 269, 3 }, { -1, 1 }, { -89, 1 }, { -91, 8 }, { -135, 8 }, { -271, 6 }, { -450, 8 } };
	for (int i = 0; i < 21; i++) expect(rotation(turns[i][0]) == turns[i][1], "IPAOrientationFromClockwiseRotation");
}

static void testRatios(void)
{
	IntSize (*make)(NSInteger, NSInteger) = find("PAAspectRatioMake");
	double (*value)(IntSize) = find("PAAspectRatioValue");
	BOOL (*equal)(IntSize, IntSize) = find("PAAspectRatioIsEqual");
	IntSize (*turn)(IntSize, NSInteger) = find("PAAspectRatioWithOrientation");
	IntSize (*width)(IntSize, IntSize) = find("PAAspectRatioConformWidth"), (*height)(IntSize, IntSize) = find("PAAspectRatioConformHeight");
#define SIZE(expression, w, h) \
	do { \
		IntSize result = expression; \
		expect(result.width == w && result.height == h, #expression); \
	} while (0)
	SIZE(make(32, 18), 32, 18);
	SIZE(turn(make(4, 3), 4), 4, 3);
	SIZE(turn(make(4, 3), 5), 3, 4);
	SIZE(turn(make(4, 3), 8), 3, 4);
	SIZE(turn(make(4, 3), 9), 4, 3);
	SIZE(width(make(4, 3), make(200, 300)), 2, 3);
	SIZE(width(make(1000, 700), make(200, 300)), 466, 700);
	SIZE(width(make(1000, 700), make(16, 9)), 1000, 700);
	SIZE(width(make(4, 3), make(0, 0)), 4, 3);
	SIZE(height(make(4, 3), make(200, 300)), 4, 6);
	SIZE(height(make(1000, 700), make(200, 300)), 1000, 1500);
	SIZE(height(make(1000, 700), make(16, 9)), 1000, 700);
	SIZE(height(make(4, 3), make(0, 0)), 4, 3);
	expect(value(make(4, 3)) == 4.0 / 3 && isnan(value(make(0, 0))) && isinf(value(make(4, 0))), "PAAspectRatioValue");
	expect(equal(make(4, 3), make(8, 6)) && !equal(make(4, 3), make(3, 4)) && equal(make(0, 0), make(0, 0)), "PAAspectRatioIsEqual");
	RECT(PARectAspectConstrain, (CGRect, IntSize, CGPoint, CGPoint), (start, make(1, 2), P(0.25, 0.5), P(3, 4)), 204.917, -60.221, 35.0276, 70.0552);
	RECT(PARectAspectConstrain, (CGRect, IntSize, CGPoint, CGPoint), (start, make(1, 1), P(1, 1), P(0, 0)), 10, 20, 75, 75);
	RECT(PARectAspectConstrain, (CGRect, IntSize, CGPoint, CGPoint), (start, make(4, 1), P(0, 0), P(1, 1)), 4.11765, 43.5294, 105.882, 26.4706);
	RECT(PARectEnforceMinimumSizeAndAspectRatio, (CGRect, IntSize, CGSize, CGPoint), (start, make(1, 2), CGSizeMake(0.25, 0.5), P(3, 4)), 10, 20, 299.5, 198.5);
	RECT(PARectEnforceMinimumSizeAndAspectRatio, (CGRect, IntSize, CGSize, CGPoint), (start, make(1, 1), CGSizeMake(200, 100), P(0.5, 0.5)), -40, -55, 200, 200);
	RECT(PARectEnforceMinimumSizeAndAspectRatio, (CGRect, IntSize, CGSize, CGPoint), (start, make(2, 1), CGSizeMake(200, 10), P(1, 1)), -90, -30, 200, 100);
	RECT(PARectEnforceMinimumSizeAndAspectRatio, (CGRect, IntSize, CGSize, CGPoint), (start, make(1, 1), CGSizeMake(0, 0), P(0, 0)), 10, 20, 100, 50);
	RECT(PARectEnforceMinimumSizeAndAspectRatio, (CGRect, IntSize, CGSize, CGPoint), (start, make(0, 0), CGSizeMake(200, 80), P(0, 0)), 10, 20, 200, 80);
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
		if (!failures) testOrientations();
		if (!failures) testRatios();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
