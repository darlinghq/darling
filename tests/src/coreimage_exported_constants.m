// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// Every CoreImage constant exported by Darling for darlinghq/darling#1788 has the value observed on macOS 26.1
// (Build 25B78). A missing export makes dyld abort an app that binds it (Intaglio stopped at kCIAttributeIdentity),
// so linking this test proves each symbol is exported, and running it checks each value.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

static void checkString(const char *name, NSString *actual, const char *expected)
{
	if (![actual isKindOfClass:[NSString class]] || strcmp([actual UTF8String], expected) != 0) {
		printf("FAIL: %s is '%s' (expected '%s')\n", name, actual ? [[actual description] UTF8String] : "(null)", expected);
		g_failures++;
	}
}

static void checkInt(const char *name, int actual, int expected)
{
	if (actual != expected) {
		printf("FAIL: %s is %d (expected %d)\n", name, actual, expected);
		g_failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		checkString("kCIApplyOptionColorSpace", kCIApplyOptionColorSpace, "color_space");
		checkString("kCIApplyOptionExtent", kCIApplyOptionExtent, "extent");
		checkString("kCIApplyOptionUserInfo", kCIApplyOptionUserInfo, "user_info");
		checkString("kCIAttributeDescription", kCIAttributeDescription, "CIAttributeDescription");
		checkString("kCIAttributeFilterAvailable_iOS", kCIAttributeFilterAvailable_iOS, "CIAttributeFilterAvailable_iOS");
		checkString("kCIAttributeFilterAvailable_Mac", kCIAttributeFilterAvailable_Mac, "CIAttributeFilterAvailable_Mac");
		checkString("kCIAttributeName", kCIAttributeName, "CIAttributeName");
		checkString("kCIAttributeReferenceDocumentation", kCIAttributeReferenceDocumentation, "CIAttributeReferenceDocumentation");
		checkString("kCIAttributeTypeColor", kCIAttributeTypeColor, "CIAttributeTypeColor");
		checkString("kCIAttributeTypeCount", kCIAttributeTypeCount, "CIAttributeTypeCount");
		checkString("kCIAttributeTypeGradient", kCIAttributeTypeGradient, "CIAttributeTypeGradient");
		checkString("kCIAttributeTypeImage", kCIAttributeTypeImage, "CIAttributeTypeImage");
		checkString("kCIAttributeTypeInteger", kCIAttributeTypeInteger, "CIAttributeTypeInteger");
		checkString("kCIAttributeTypeOpaqueColor", kCIAttributeTypeOpaqueColor, "CIAttributeTypeOpaqueColor");
		checkString("kCIAttributeTypeTransform", kCIAttributeTypeTransform, "CIAttributeTypeTransform");
		checkString("kCICategoryBlur", kCICategoryBlur, "CICategoryBlur");
		checkString("kCICategoryBuiltIn", kCICategoryBuiltIn, "CICategoryBuiltIn");
		checkString("kCICategoryColorAdjustment", kCICategoryColorAdjustment, "CICategoryColorAdjustment");
		checkString("kCICategoryDistortionEffect", kCICategoryDistortionEffect, "CICategoryDistortionEffect");
		checkString("kCICategoryFilterGenerator", kCICategoryFilterGenerator, "CICategoryFilterGenerator");
		checkString("kCICategoryGeometryAdjustment", kCICategoryGeometryAdjustment, "CICategoryGeometryAdjustment");
		checkString("kCICategoryHalftoneEffect", kCICategoryHalftoneEffect, "CICategoryHalftoneEffect");
		checkString("kCICategoryHighDynamicRange", kCICategoryHighDynamicRange, "CICategoryHighDynamicRange");
		checkString("kCICategorySharpen", kCICategorySharpen, "CICategorySharpen");
		checkString("kCICategoryStylize", kCICategoryStylize, "CICategoryStylize");
		checkString("kCICategoryTileEffect", kCICategoryTileEffect, "CICategoryTileEffect");
		checkString("kCIContextAllowLowPower", kCIContextAllowLowPower, "kCIContextAllowLowPower");
		checkString("kCIContextCacheIntermediates", kCIContextCacheIntermediates, "kCIContextCacheIntermediates");
		checkString("kCIContextCVMetalTextureCache", kCIContextCVMetalTextureCache, "kCIContextCVMetalTextureCache");
		checkString("kCIContextHighQualityDownsample", kCIContextHighQualityDownsample, "high_quality_downsample");
		checkString("kCIContextMemoryLimit", kCIContextMemoryLimit, "kCIContextMemoryLimit");
		checkString("kCIContextName", kCIContextName, "kCIContextName");
		checkString("kCIContextPriorityRequestLow", kCIContextPriorityRequestLow, "priority_request_low");
		checkString("kCIContextWorkingFormat", kCIContextWorkingFormat, "working_format");
		checkString("kCIDynamicRangeConstrainedHigh", kCIDynamicRangeConstrainedHigh, "kCIDynamicRangeConstrainedHigh");
		checkString("kCIDynamicRangeHigh", kCIDynamicRangeHigh, "kCIDynamicRangeHigh");
		checkString("kCIDynamicRangeStandard", kCIDynamicRangeStandard, "kCIDynamicRangeStandard");
		checkString("kCIFilterGeneratorExportedKey", kCIFilterGeneratorExportedKey, "CIFilterGeneratorExportedKey");
		checkString("kCIFilterGeneratorExportedKeyName", kCIFilterGeneratorExportedKeyName, "CIFilterGeneratorExportedKeyName");
		checkString("kCIFilterGeneratorExportedKeyTargetObject", kCIFilterGeneratorExportedKeyTargetObject, "CIFilterGeneratorExportedKeyTargetObject");
		checkString("kCIImageApplyCleanAperture", kCIImageApplyCleanAperture, "kCIImageApplyCleanAperture");
		checkString("kCIImageApplyOrientationProperty", kCIImageApplyOrientationProperty, "kCIImageApplyOrientationProperty");
		checkString("kCIImageAutoAdjustCrop", kCIImageAutoAdjustCrop, "kCIImageAutoAdjustCrop");
		checkString("kCIImageAutoAdjustEnhance", kCIImageAutoAdjustEnhance, "kCIImageAutoAdjustEnhance");
		checkString("kCIImageAutoAdjustFeatures", kCIImageAutoAdjustFeatures, "kCIImageAutoAdjustFeatures");
		checkString("kCIImageAutoAdjustLevel", kCIImageAutoAdjustLevel, "kCIImageAutoAdjustLevel");
		checkString("kCIImageAutoAdjustRedEye", kCIImageAutoAdjustRedEye, "kCIImageAutoAdjustRedEye");
		checkString("kCIImageAuxiliaryDepth", kCIImageAuxiliaryDepth, "kCIImageAuxiliaryDepth");
		checkString("kCIImageAuxiliaryDisparity", kCIImageAuxiliaryDisparity, "kCIImageAuxiliaryDisparity");
		checkString("kCIImageAuxiliaryHDRGainMap", kCIImageAuxiliaryHDRGainMap, "kCIImageAuxiliaryHDRGainMap");
		checkString("kCIImageAuxiliaryPortraitEffectsMatte", kCIImageAuxiliaryPortraitEffectsMatte, "kCIImageAuxiliaryPortraitEffectsMatte");
		checkString("kCIImageAuxiliarySemanticSegmentationGlassesMatte", kCIImageAuxiliarySemanticSegmentationGlassesMatte, "kCIImageAuxiliarySemanticSegmentationGlassesMatte");
		checkString("kCIImageAuxiliarySemanticSegmentationHairMatte", kCIImageAuxiliarySemanticSegmentationHairMatte, "kCIImageAuxiliarySemanticSegmentationHairMatte");
		checkString("kCIImageAuxiliarySemanticSegmentationSkinMatte", kCIImageAuxiliarySemanticSegmentationSkinMatte, "kCIImageAuxiliarySemanticSegmentationSkinMatte");
		checkString("kCIImageAuxiliarySemanticSegmentationSkyMatte", kCIImageAuxiliarySemanticSegmentationSkyMatte, "kCIImageAuxiliarySemanticSegmentationSkyMatte");
		checkString("kCIImageAuxiliarySemanticSegmentationTeethMatte", kCIImageAuxiliarySemanticSegmentationTeethMatte, "kCIImageAuxiliarySemanticSegmentationTeethMatte");
		checkString("kCIImageCacheImmediately", kCIImageCacheImmediately, "kCIImageCacheImmediately");
		checkString("kCIImageContentAverageLightLevel", kCIImageContentAverageLightLevel, "kCIImageContentAverageLightLevel");
		checkString("kCIImageContentHeadroom", kCIImageContentHeadroom, "kCIImageContentHeadroom");
		checkString("kCIImageExpandToHDR", kCIImageExpandToHDR, "kCIImageExpandToHDR");
		checkString("kCIImageGenerateFlexGTC", kCIImageGenerateFlexGTC, "kCIImageGenerateFlexGTC");
		checkString("kCIImageNearestSampling", kCIImageNearestSampling, "CIImageNearestSampling");
		checkString("kCIImageProperties", kCIImageProperties, "CIImageProperties");
		checkString("kCIImageProviderTileSize", kCIImageProviderTileSize, "tile_size");
		checkString("kCIImageProviderUserInfo", kCIImageProviderUserInfo, "user_info");
		checkString("kCIImageRepresentationAVDepthData", kCIImageRepresentationAVDepthData, "kCIImageRepresentationAVDepthData");
		checkString("kCIImageRepresentationAVPortraitEffectsMatte", kCIImageRepresentationAVPortraitEffectsMatte, "kCIImageRepresentationAVPortraitEffectsMatte");
		checkString("kCIImageRepresentationAVSemanticSegmentationMattes", kCIImageRepresentationAVSemanticSegmentationMattes, "kCIImageRepresentationAVSemanticSegmentationMattes");
		checkString("kCIImageRepresentationDepthImage", kCIImageRepresentationDepthImage, "kCIImageRepresentationDepthImage");
		checkString("kCIImageRepresentationDisparityImage", kCIImageRepresentationDisparityImage, "kCIImageRepresentationDisparityImage");
		checkString("kCIImageRepresentationHDRGainMapAsRGB", kCIImageRepresentationHDRGainMapAsRGB, "kCIImageRepresentationHDRGainMapAsRGB");
		checkString("kCIImageRepresentationHDRGainMapImage", kCIImageRepresentationHDRGainMapImage, "kCIImageRepresentationHDRGainMapImage");
		checkString("kCIImageRepresentationHDRImage", kCIImageRepresentationHDRImage, "kCIImageRepresentationHDRImage");
		checkString("kCIImageRepresentationPortraitEffectsMatteImage", kCIImageRepresentationPortraitEffectsMatteImage, "kCIImageRepresentationPortraitEffectsMatteImage");
		checkString("kCIImageRepresentationSemanticSegmentationGlassesMatteImage", kCIImageRepresentationSemanticSegmentationGlassesMatteImage, "kCIImageRepresentationSemanticSegmentationGlassesMatteImage");
		checkString("kCIImageRepresentationSemanticSegmentationHairMatteImage", kCIImageRepresentationSemanticSegmentationHairMatteImage, "kCIImageRepresentationSemanticSegmentationHairMatteImage");
		checkString("kCIImageRepresentationSemanticSegmentationSkinMatteImage", kCIImageRepresentationSemanticSegmentationSkinMatteImage, "kCIImageRepresentationSemanticSegmentationSkinMatteImage");
		checkString("kCIImageRepresentationSemanticSegmentationSkyMatteImage", kCIImageRepresentationSemanticSegmentationSkyMatteImage, "kCIImageRepresentationSemanticSegmentationSkyMatteImage");
		checkString("kCIImageRepresentationSemanticSegmentationTeethMatteImage", kCIImageRepresentationSemanticSegmentationTeethMatteImage, "kCIImageRepresentationSemanticSegmentationTeethMatteImage");
		checkString("kCIImageTextureFormat", kCIImageTextureFormat, "kCIImageTextureFormat");
		checkString("kCIImageTextureTarget", kCIImageTextureTarget, "kCIImageTextureTarget");
		checkString("kCIImageToneMapHDRtoSDR", kCIImageToneMapHDRtoSDR, "kCIImageToneMapHDRtoSDR");
		checkString("kCIInputAllowDraftModeKey", kCIInputAllowDraftModeKey, "inputDraftMode");
		checkString("kCIInputAmountKey", kCIInputAmountKey, "inputAmount");
		checkString("kCIInputBacksideImageKey", kCIInputBacksideImageKey, "inputBacksideImage");
		checkString("kCIInputBaselineExposureKey", kCIInputBaselineExposureKey, "inputBaselineExposure");
		checkString("kCIInputBiasKey", kCIInputBiasKey, "inputBias");
		checkString("kCIInputBiasVectorKey", kCIInputBiasVectorKey, "inputBiasVector");
		checkString("kCIInputBoostKey", kCIInputBoostKey, "inputBoost");
		checkString("kCIInputBoostShadowAmountKey", kCIInputBoostShadowAmountKey, "inputBoostShadowAmount");
		checkString("kCIInputCenterKey", kCIInputCenterKey, "inputCenter");
		checkString("kCIInputColor0Key", kCIInputColor0Key, "inputColor0");
		checkString("kCIInputColor1Key", kCIInputColor1Key, "inputColor1");
		checkString("kCIInputColorNoiseReductionAmountKey", kCIInputColorNoiseReductionAmountKey, "inputColorNoiseReductionAmount");
		checkString("kCIInputColorSpaceKey", kCIInputColorSpaceKey, "inputColorSpace");
		checkString("kCIInputCountKey", kCIInputCountKey, "inputCount");
		checkString("kCIInputDecoderVersionKey", kCIInputDecoderVersionKey, "inputDecoderVersion");
		checkString("kCIInputDepthImageKey", kCIInputDepthImageKey, "inputDepthImage");
		checkString("kCIInputDisableGamutMapKey", kCIInputDisableGamutMapKey, "inputDisableGamutMap");
		checkString("kCIInputDisparityImageKey", kCIInputDisparityImageKey, "inputDisparityImage");
		checkString("kCIInputEnableChromaticNoiseTrackingKey", kCIInputEnableChromaticNoiseTrackingKey, "inputEnableNoiseTracking");
		checkString("kCIInputEnableEDRModeKey", kCIInputEnableEDRModeKey, "inputEnableEDRMode");
		checkString("kCIInputEnableSharpeningKey", kCIInputEnableSharpeningKey, "inputEnableSharpening");
		checkString("kCIInputEnableVendorLensCorrectionKey", kCIInputEnableVendorLensCorrectionKey, "inputEnableVendorLensCorrection");
		checkString("kCIInputExtrapolateKey", kCIInputExtrapolateKey, "inputExtrapolate");
		checkString("kCIInputGradientImageKey", kCIInputGradientImageKey, "inputGradientImage");
		checkString("kCIInputIgnoreImageOrientationKey", kCIInputIgnoreImageOrientationKey, "inputIgnoreOrientation");
		checkString("kCIInputImageOrientationKey", kCIInputImageOrientationKey, "inputImageOrientation");
		checkString("kCIInputLinearSpaceFilter", kCIInputLinearSpaceFilter, "inputLinearSpaceFilter");
		checkString("kCIInputLocalToneMapAmountKey", kCIInputLocalToneMapAmountKey, "inputLocalToneMapAmount");
		checkString("kCIInputLuminanceNoiseReductionAmountKey", kCIInputLuminanceNoiseReductionAmountKey, "inputLuminanceNoiseReductionAmount");
		checkString("kCIInputMaskImageKey", kCIInputMaskImageKey, "inputMaskImage");
		checkString("kCIInputMatteImageKey", kCIInputMatteImageKey, "inputMatteImage");
		checkString("kCIInputMoireAmountKey", kCIInputMoireAmountKey, "inputMoireAmount");
		checkString("kCIInputNeutralChromaticityXKey", kCIInputNeutralChromaticityXKey, "inputNeutralChromaticityX");
		checkString("kCIInputNeutralChromaticityYKey", kCIInputNeutralChromaticityYKey, "inputNeutralChromaticityY");
		checkString("kCIInputNeutralLocationKey", kCIInputNeutralLocationKey, "inputNeutralLocation");
		checkString("kCIInputNeutralTemperatureKey", kCIInputNeutralTemperatureKey, "inputNeutralTemperature");
		checkString("kCIInputNeutralTintKey", kCIInputNeutralTintKey, "inputNeutralTint");
		checkString("kCIInputNoiseReductionAmountKey", kCIInputNoiseReductionAmountKey, "inputNoiseReductionAmount");
		checkString("kCIInputNoiseReductionContrastAmountKey", kCIInputNoiseReductionContrastAmountKey, "inputNoiseReductionContrastAmount");
		checkString("kCIInputNoiseReductionDetailAmountKey", kCIInputNoiseReductionDetailAmountKey, "inputNoiseReductionDetailAmount");
		checkString("kCIInputNoiseReductionSharpnessAmountKey", kCIInputNoiseReductionSharpnessAmountKey, "inputNoiseReductionSharpnessAmount");
		checkString("kCIInputPaletteImageKey", kCIInputPaletteImageKey, "inputPaletteImage");
		checkString("kCIInputPerceptualKey", kCIInputPerceptualKey, "inputPerceptual");
		checkString("kCIInputPoint0Key", kCIInputPoint0Key, "inputPoint0");
		checkString("kCIInputPoint1Key", kCIInputPoint1Key, "inputPoint1");
		checkString("kCIInputRadius0Key", kCIInputRadius0Key, "inputRadius0");
		checkString("kCIInputRadius1Key", kCIInputRadius1Key, "inputRadius1");
		checkString("kCIInputRefractionKey", kCIInputRefractionKey, "inputRefraction");
		checkString("kCIInputScaleFactorKey", kCIInputScaleFactorKey, "inputScaleFactor");
		checkString("kCIInputShadingImageKey", kCIInputShadingImageKey, "inputShadingImage");
		checkString("kCIInputSharpnessKey", kCIInputSharpnessKey, "inputSharpness");
		checkString("kCIInputTargetImageKey", kCIInputTargetImageKey, "inputTargetImage");
		checkString("kCIInputThresholdKey", kCIInputThresholdKey, "inputThreshold");
		checkString("kCIInputTimeKey", kCIInputTimeKey, "inputTime");
		checkString("kCIInputTransformKey", kCIInputTransformKey, "inputTransform");
		checkString("kCIInputVersionKey", kCIInputVersionKey, "__inputVersion");
		checkString("kCIInputWeightsKey", kCIInputWeightsKey, "inputWeights");
		checkString("kCIInputWidthKey", kCIInputWidthKey, "inputWidth");
		checkString("kCIOutputNativeSizeKey", kCIOutputNativeSizeKey, "outputNativeSize");
		checkString("kCIPropertiesKey", kCIPropertiesKey, "properties");
		checkString("kCISamplerAffineMatrix", kCISamplerAffineMatrix, "affine_matrix");
		checkString("kCISamplerColorSpace", kCISamplerColorSpace, "color_space");
		checkString("kCISamplerFilterLinear", kCISamplerFilterLinear, "linear");
		checkString("kCISamplerFilterMode", kCISamplerFilterMode, "filter_mode");
		checkString("kCISamplerFilterNearest", kCISamplerFilterNearest, "nearest");
		checkString("kCISamplerWrapBlack", kCISamplerWrapBlack, "black");
		checkString("kCISamplerWrapClamp", kCISamplerWrapClamp, "clamp");
		checkString("kCISamplerWrapMode", kCISamplerWrapMode, "wrap_mode");
		checkString("kCISupportedDecoderVersionsKey", kCISupportedDecoderVersionsKey, "supportedDecoderVersions");
		checkString("kCIUIParameterSet", kCIUIParameterSet, "CIUIParameterSet");
		checkString("kCIUISetAdvanced", kCIUISetAdvanced, "CIUISetAdvanced");
		checkString("kCIUISetBasic", kCIUISetBasic, "CIUISetBasic");
		checkString("kCIUISetDevelopment", kCIUISetDevelopment, "CIUISetDevelopment");
		checkString("kCIUISetIntermediate", kCIUISetIntermediate, "CIUISetIntermediate");
		checkInt("kCIFormatA16", kCIFormatA16, 1793);
		checkInt("kCIFormatA8", kCIFormatA8, 257);
		checkInt("kCIFormatAf", kCIFormatAf, 2305);
		checkInt("kCIFormatAh", kCIFormatAh, 2049);
		checkInt("kCIFormatL16", kCIFormatL16, 1795);
		checkInt("kCIFormatL8", kCIFormatL8, 259);
		checkInt("kCIFormatLA16", kCIFormatLA16, 1796);
		checkInt("kCIFormatLA8", kCIFormatLA8, 260);
		checkInt("kCIFormatLAf", kCIFormatLAf, 2308);
		checkInt("kCIFormatLAh", kCIFormatLAh, 2052);
		checkInt("kCIFormatLf", kCIFormatLf, 2307);
		checkInt("kCIFormatLh", kCIFormatLh, 2051);
		checkInt("kCIFormatR16", kCIFormatR16, 1797);
		checkInt("kCIFormatR8", kCIFormatR8, 261);
		checkInt("kCIFormatRf", kCIFormatRf, 2309);
		checkInt("kCIFormatRG16", kCIFormatRG16, 1798);
		checkInt("kCIFormatRG8", kCIFormatRG8, 262);
		checkInt("kCIFormatRGB10", kCIFormatRGB10, 775);
		checkInt("kCIFormatRGBX16", kCIFormatRGBX16, 1804);
		checkInt("kCIFormatRGBX8", kCIFormatRGBX8, 268);
		checkInt("kCIFormatRGBXf", kCIFormatRGBXf, 2316);
		checkInt("kCIFormatRGBXh", kCIFormatRGBXh, 2060);
		checkInt("kCIFormatRGf", kCIFormatRGf, 2310);
		checkInt("kCIFormatRGh", kCIFormatRGh, 2054);
		checkInt("kCIFormatRh", kCIFormatRh, 2053);
	}
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("OK: 180 constants\n");
	return 0;
}
