// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From PhotosImagingFoundation
@interface IPAEditOperation : NSObject
@end

// Stubs: the methods of these classes are not known, so no picture is edited.
DARLING_STUB_SUBCLASS(DGOperation, IPAEditOperation)
DARLING_STUB_SUBCLASS(DGAutoLoopOperation, DGOperation)
DARLING_STUB_CLASS(DGBrushCursor)
DARLING_STUB_CLASS(DGBrushStroke)
DARLING_STUB_SUBCLASS(DGCurvesOperation, DGOperation)
DARLING_STUB_CLASS(DGImageBuffer)
DARLING_STUB_SUBCLASS(DGLevelsOperation, DGOperation)
DARLING_STUB_SUBCLASS(DGMutableBrushStroke, DGBrushStroke)
DARLING_STUB_SUBCLASS(DGMutableImageBuffer, DGImageBuffer)
DARLING_STUB_CLASS(DGOperationMgr)
DARLING_STUB_SUBCLASS(DGPortraitEffectOperation, DGOperation)
DARLING_STUB_CLASS(DGRetouchUtils)
DARLING_STUB_SUBCLASS(DGSelectiveColorOperation, DGOperation)
DARLING_STUB_SUBCLASS(IPAOperation, DGOperation)
DARLING_STUB_CLASS(IPAPhotoEffect)
DARLING_STUB_SUBCLASS(IPAPhotoEffectOperation, IPAOperation)
DARLING_STUB_CLASS(PACGImage)
DARLING_STUB_CLASS(PALog)

EXPORT NSString *const IPAPhotoEffectOperation_Input_EffectIntensity = @"effectIntensity";
EXPORT NSString *const IPAPhotoEffectOperation_Input_EffectNumber = @"effectNumber";
EXPORT NSString *const IPAPhotoEffectOperation_Input_EffectVersion = @"effectVersion";
EXPORT NSString *const kDGAttributeHidden = @"DGAttributeHidden";
EXPORT NSString *const kDGAttributeInterfaceType = @"DGAttributeInterfaceType";
EXPORT NSString *const kDGAttributeMenuLabelKeys = @"DGAttributeMenuLabelKeys";
EXPORT NSString *const kDGAttributeTypeMaster = @"DGAttributeTypeMaster";
EXPORT NSString *const kDGInterfaceCustomView = @"DGInterfaceCustomView";
EXPORT NSString *const kDGInterfaceMenu = @"DGInterfaceMenu";
EXPORT NSString *const kDGInterfaceSlider = @"DGInterfaceSlider";
EXPORT NSString *const kDGLevelsInputBlackDstBlue = @"inputBlackDstBlue";
EXPORT NSString *const kDGLevelsInputBlackDstGreen = @"inputBlackDstGreen";
EXPORT NSString *const kDGLevelsInputBlackDstRed = @"inputBlackDstRed";
EXPORT NSString *const kDGLevelsInputBlackDstRGB = @"inputBlackDstRGB";
EXPORT NSString *const kDGLevelsInputBlackSrcBlue = @"inputBlackSrcBlue";
EXPORT NSString *const kDGLevelsInputBlackSrcGreen = @"inputBlackSrcGreen";
EXPORT NSString *const kDGLevelsInputBlackSrcRed = @"inputBlackSrcRed";
EXPORT NSString *const kDGLevelsInputBlackSrcRGB = @"inputBlackSrcRGB";
EXPORT NSString *const kDGLevelsInputHilightDstBlue = @"inputHilightDstBlue";
EXPORT NSString *const kDGLevelsInputHilightDstGreen = @"inputHilightDstGreen";
EXPORT NSString *const kDGLevelsInputHilightDstRed = @"inputHilightDstRed";
EXPORT NSString *const kDGLevelsInputHilightDstRGB = @"inputHilightDstRGB";
EXPORT NSString *const kDGLevelsInputHilightSrcBlue = @"inputHilightSrcBlue";
EXPORT NSString *const kDGLevelsInputHilightSrcGreen = @"inputHilightSrcGreen";
EXPORT NSString *const kDGLevelsInputHilightSrcRed = @"inputHilightSrcRed";
EXPORT NSString *const kDGLevelsInputHilightSrcRGB = @"inputHilightSrcRGB";
EXPORT NSString *const kDGLevelsInputMidDstBlue = @"inputMidDstBlue";
EXPORT NSString *const kDGLevelsInputMidDstGreen = @"inputMidDstGreen";
EXPORT NSString *const kDGLevelsInputMidDstRed = @"inputMidDstRed";
EXPORT NSString *const kDGLevelsInputMidDstRGB = @"inputMidDstRGB";
EXPORT NSString *const kDGLevelsInputMidSrcBlue = @"inputMidSrcBlue";
EXPORT NSString *const kDGLevelsInputMidSrcGreen = @"inputMidSrcGreen";
EXPORT NSString *const kDGLevelsInputMidSrcRed = @"inputMidSrcRed";
EXPORT NSString *const kDGLevelsInputMidSrcRGB = @"inputMidSrcRGB";
EXPORT NSString *const kDGLevelsInputMode = @"inputMode";
EXPORT NSString *const kDGLevelsInputShadowDstBlue = @"inputShadowDstBlue";
EXPORT NSString *const kDGLevelsInputShadowDstGreen = @"inputShadowDstGreen";
EXPORT NSString *const kDGLevelsInputShadowDstRed = @"inputShadowDstRed";
EXPORT NSString *const kDGLevelsInputShadowDstRGB = @"inputShadowDstRGB";
EXPORT NSString *const kDGLevelsInputShadowSrcBlue = @"inputShadowSrcBlue";
EXPORT NSString *const kDGLevelsInputShadowSrcGreen = @"inputShadowSrcGreen";
EXPORT NSString *const kDGLevelsInputShadowSrcRed = @"inputShadowSrcRed";
EXPORT NSString *const kDGLevelsInputShadowSrcRGB = @"inputShadowSrcRGB";
EXPORT NSString *const kDGLevelsInputWhiteDstBlue = @"inputWhiteDstBlue";
EXPORT NSString *const kDGLevelsInputWhiteDstGreen = @"inputWhiteDstGreen";
EXPORT NSString *const kDGLevelsInputWhiteDstRed = @"inputWhiteDstRed";
EXPORT NSString *const kDGLevelsInputWhiteDstRGB = @"inputWhiteDstRGB";
EXPORT NSString *const kDGLevelsInputWhiteSrcBlue = @"inputWhiteSrcBlue";
EXPORT NSString *const kDGLevelsInputWhiteSrcGreen = @"inputWhiteSrcGreen";
EXPORT NSString *const kDGLevelsInputWhiteSrcRed = @"inputWhiteSrcRed";
EXPORT NSString *const kDGLevelsInputWhiteSrcRGB = @"inputWhiteSrcRGB";
EXPORT NSString *const kDGOperationIdentifier_Definition2 = @"DGDefinition2Operation";
EXPORT NSString *const kDGOperationIdentifier_RAWReduceNoise = @"DGRAWReduceNoiseOperation";
EXPORT NSString *const kDGOperationIdentifier_VignetteEffect = @"DGVignetteEffectOperation";
EXPORT NSString *const kDGOperationSmartTone_InputLocalLight = @"inputLocalLight";
EXPORT NSString *const kDGOperationWhiteBalance_InputColorType = @"inputColorType";
EXPORT NSString *const kDGOperationWhiteBalance_InputFaceWarmth = @"inputFaceWarmth";
EXPORT NSString *const kDGOperationWhiteBalance_InputGrayWarmth = @"inputGrayWarmth";
EXPORT NSString *const kDGOperationWhiteBalance_InputTemperature = @"inputTemperature";
EXPORT NSString *const kDGOperationWhiteBalance_InputTint = @"inputTint";
EXPORT NSString *const kDGOperationWhiteBalance_WarmTemp = @"warmTemp";
EXPORT NSString *const kDGOperationWhiteBalance_WarmTint = @"warmTint";
EXPORT NSString *const kDGRedEyeInputSizeKey = @"inputSize";
EXPORT NSString *const PAImagingErrorDomain = @"PAImagingErrorDomain";

EXPORT NSString *const kDGOperationIdentifier_Color = @"RKColorOperation";
EXPORT NSString *const kDGOperationIdentifier_Curves = @"RKCurvesOperation";
EXPORT NSString *const kDGOperationIdentifier_Levels = @"RKLevelsOperation";
EXPORT NSString *const kDGOperationIdentifier_NoiseReduction = @"RKNoiseReductionOperation";
EXPORT NSString *const kDGOperationIdentifier_ProEdgeSharpen = @"RKProSharpenOperation";
EXPORT NSString *const kDGOperationIdentifier_RawDecode = @"RKRawDecodeOperation";
EXPORT NSString *const kDGOperationIdentifier_RedEye = @"RKRedEyeOperation";
EXPORT NSString *const kDGOperationIdentifier_SelectiveColor = @"RKSelectiveColorOperation";
EXPORT NSString *const PANonLocalizedErrorKey = @"English Error String - Not Localized";

// GUESS: the types.
EXPORT const int kDGFormatI8 = 15;
EXPORT const CGRect DGZeroRect = { { 0, 0 }, { 0, 0 } };

// GUESS: the type. On macOS they are nil, too, when nothing has used the framework yet.
EXPORT NSString *kDGAttributeMax = nil;
EXPORT NSString *kDGAttributeMin = nil;
EXPORT NSString *kDGAttributeSliderMax = nil;
EXPORT NSString *kDGAttributeSliderMin = nil;

EXPORT CGPoint CGPointOffset(CGPoint point, CGPoint offset)
{
	return CGPointMake(point.x + offset.x, point.y + offset.y);
}

EXPORT CGRect CGRectScale(CGRect rect, CGFloat x, CGFloat y)
{
	return CGRectMake(rect.origin.x * x, rect.origin.y * y, rect.size.width * x, rect.size.height * y);
}

EXPORT CGPoint CGVectorScale(CGPoint vector, CGFloat x, CGFloat y)
{
	return CGPointMake(vector.x * x, vector.y * y);
}

// To three decimals.
EXPORT CGPoint roundDGCurvePoint(CGPoint point)
{
	return CGPointMake(round(point.x * 1000) / 1000, round(point.y * 1000) / 1000);
}

// DGIntersectionRect and DGUnionRect are left out: the type of their rectangles is not known, so any declaration
// could read or write the wrong memory in the caller.

// If one of these takes a pointer for a result, nothing is written there.
// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(DG_RGBToTempTint)
STUB(DG_XYToTempTint_dng)
