// Copyright (C) 2026 Darling developers
// CoreImage constants that apps bind by name: a missing export makes dyld abort the app at launch.
// Values: black-box observation on macOS 26.1 (Build 25B78). A program printed each constant that the
// public CoreImage SDK headers export. No Apple binary or private source was read.
// Test: tests/src/coreimage_exported_constants.m
#import <Foundation/Foundation.h>

// CIContext.h
NSString *const kCIContextAllowLowPower = @"kCIContextAllowLowPower";
NSString *const kCIContextCacheIntermediates = @"kCIContextCacheIntermediates";
NSString *const kCIContextCVMetalTextureCache = @"kCIContextCVMetalTextureCache";
NSString *const kCIContextHighQualityDownsample = @"high_quality_downsample";
NSString *const kCIContextMemoryLimit = @"kCIContextMemoryLimit";
NSString *const kCIContextName = @"kCIContextName";
NSString *const kCIContextPriorityRequestLow = @"priority_request_low";
NSString *const kCIContextWorkingFormat = @"working_format";
NSString *const kCIImageRepresentationAVDepthData = @"kCIImageRepresentationAVDepthData";
NSString *const kCIImageRepresentationAVPortraitEffectsMatte = @"kCIImageRepresentationAVPortraitEffectsMatte";
NSString *const kCIImageRepresentationAVSemanticSegmentationMattes = @"kCIImageRepresentationAVSemanticSegmentationMattes";
NSString *const kCIImageRepresentationDepthImage = @"kCIImageRepresentationDepthImage";
NSString *const kCIImageRepresentationDisparityImage = @"kCIImageRepresentationDisparityImage";
NSString *const kCIImageRepresentationHDRGainMapAsRGB = @"kCIImageRepresentationHDRGainMapAsRGB";
NSString *const kCIImageRepresentationHDRGainMapImage = @"kCIImageRepresentationHDRGainMapImage";
NSString *const kCIImageRepresentationHDRImage = @"kCIImageRepresentationHDRImage";
NSString *const kCIImageRepresentationPortraitEffectsMatteImage = @"kCIImageRepresentationPortraitEffectsMatteImage";
NSString *const kCIImageRepresentationSemanticSegmentationGlassesMatteImage = @"kCIImageRepresentationSemanticSegmentationGlassesMatteImage";
NSString *const kCIImageRepresentationSemanticSegmentationHairMatteImage = @"kCIImageRepresentationSemanticSegmentationHairMatteImage";
NSString *const kCIImageRepresentationSemanticSegmentationSkinMatteImage = @"kCIImageRepresentationSemanticSegmentationSkinMatteImage";
NSString *const kCIImageRepresentationSemanticSegmentationSkyMatteImage = @"kCIImageRepresentationSemanticSegmentationSkyMatteImage";
NSString *const kCIImageRepresentationSemanticSegmentationTeethMatteImage = @"kCIImageRepresentationSemanticSegmentationTeethMatteImage";

// CIFilter.h
NSString *const kCIApplyOptionColorSpace = @"color_space";
NSString *const kCIApplyOptionExtent = @"extent";
NSString *const kCIApplyOptionUserInfo = @"user_info";
NSString *const kCIAttributeDescription = @"CIAttributeDescription";
NSString *const kCIAttributeFilterAvailable_iOS = @"CIAttributeFilterAvailable_iOS";
NSString *const kCIAttributeFilterAvailable_Mac = @"CIAttributeFilterAvailable_Mac";
NSString *const kCIAttributeName = @"CIAttributeName";
NSString *const kCIAttributeReferenceDocumentation = @"CIAttributeReferenceDocumentation";
NSString *const kCIAttributeTypeColor = @"CIAttributeTypeColor";
NSString *const kCIAttributeTypeCount = @"CIAttributeTypeCount";
NSString *const kCIAttributeTypeGradient = @"CIAttributeTypeGradient";
NSString *const kCIAttributeTypeImage = @"CIAttributeTypeImage";
NSString *const kCIAttributeTypeInteger = @"CIAttributeTypeInteger";
NSString *const kCIAttributeTypeOpaqueColor = @"CIAttributeTypeOpaqueColor";
NSString *const kCIAttributeTypeTransform = @"CIAttributeTypeTransform";
NSString *const kCICategoryBlur = @"CICategoryBlur";
NSString *const kCICategoryBuiltIn = @"CICategoryBuiltIn";
NSString *const kCICategoryColorAdjustment = @"CICategoryColorAdjustment";
NSString *const kCICategoryDistortionEffect = @"CICategoryDistortionEffect";
NSString *const kCICategoryFilterGenerator = @"CICategoryFilterGenerator";
NSString *const kCICategoryGeometryAdjustment = @"CICategoryGeometryAdjustment";
NSString *const kCICategoryHalftoneEffect = @"CICategoryHalftoneEffect";
NSString *const kCICategoryHighDynamicRange = @"CICategoryHighDynamicRange";
NSString *const kCICategorySharpen = @"CICategorySharpen";
NSString *const kCICategoryStylize = @"CICategoryStylize";
NSString *const kCICategoryTileEffect = @"CICategoryTileEffect";
NSString *const kCIDynamicRangeConstrainedHigh = @"kCIDynamicRangeConstrainedHigh";
NSString *const kCIDynamicRangeHigh = @"kCIDynamicRangeHigh";
NSString *const kCIDynamicRangeStandard = @"kCIDynamicRangeStandard";
NSString *const kCIInputAmountKey = @"inputAmount";
NSString *const kCIInputBacksideImageKey = @"inputBacksideImage";
NSString *const kCIInputBiasKey = @"inputBias";
NSString *const kCIInputBiasVectorKey = @"inputBiasVector";
NSString *const kCIInputCenterKey = @"inputCenter";
NSString *const kCIInputColor0Key = @"inputColor0";
NSString *const kCIInputColor1Key = @"inputColor1";
NSString *const kCIInputColorSpaceKey = @"inputColorSpace";
NSString *const kCIInputCountKey = @"inputCount";
NSString *const kCIInputDepthImageKey = @"inputDepthImage";
NSString *const kCIInputDisparityImageKey = @"inputDisparityImage";
NSString *const kCIInputExtrapolateKey = @"inputExtrapolate";
NSString *const kCIInputGradientImageKey = @"inputGradientImage";
NSString *const kCIInputMaskImageKey = @"inputMaskImage";
NSString *const kCIInputMatteImageKey = @"inputMatteImage";
NSString *const kCIInputPaletteImageKey = @"inputPaletteImage";
NSString *const kCIInputPerceptualKey = @"inputPerceptual";
NSString *const kCIInputPoint0Key = @"inputPoint0";
NSString *const kCIInputPoint1Key = @"inputPoint1";
NSString *const kCIInputRadius0Key = @"inputRadius0";
NSString *const kCIInputRadius1Key = @"inputRadius1";
NSString *const kCIInputRefractionKey = @"inputRefraction";
NSString *const kCIInputShadingImageKey = @"inputShadingImage";
NSString *const kCIInputSharpnessKey = @"inputSharpness";
NSString *const kCIInputTargetImageKey = @"inputTargetImage";
NSString *const kCIInputThresholdKey = @"inputThreshold";
NSString *const kCIInputTimeKey = @"inputTime";
NSString *const kCIInputTransformKey = @"inputTransform";
NSString *const kCIInputVersionKey = @"__inputVersion";
NSString *const kCIInputWeightsKey = @"inputWeights";
NSString *const kCIInputWidthKey = @"inputWidth";
NSString *const kCIUIParameterSet = @"CIUIParameterSet";
NSString *const kCIUISetAdvanced = @"CIUISetAdvanced";
NSString *const kCIUISetBasic = @"CIUISetBasic";
NSString *const kCIUISetDevelopment = @"CIUISetDevelopment";
NSString *const kCIUISetIntermediate = @"CIUISetIntermediate";

// CIFilterGenerator.h
NSString *const kCIFilterGeneratorExportedKey = @"CIFilterGeneratorExportedKey";
NSString *const kCIFilterGeneratorExportedKeyName = @"CIFilterGeneratorExportedKeyName";
NSString *const kCIFilterGeneratorExportedKeyTargetObject = @"CIFilterGeneratorExportedKeyTargetObject";

// CIImage.h
const int kCIFormatA16 = 1793;
const int kCIFormatA8 = 257;
const int kCIFormatAf = 2305;
const int kCIFormatAh = 2049;
const int kCIFormatL16 = 1795;
const int kCIFormatL8 = 259;
const int kCIFormatLA16 = 1796;
const int kCIFormatLA8 = 260;
const int kCIFormatLAf = 2308;
const int kCIFormatLAh = 2052;
const int kCIFormatLf = 2307;
const int kCIFormatLh = 2051;
const int kCIFormatR16 = 1797;
const int kCIFormatR8 = 261;
const int kCIFormatRf = 2309;
const int kCIFormatRG16 = 1798;
const int kCIFormatRG8 = 262;
const int kCIFormatRGB10 = 775;
const int kCIFormatRGBX16 = 1804;
const int kCIFormatRGBX8 = 268;
const int kCIFormatRGBXf = 2316;
const int kCIFormatRGBXh = 2060;
const int kCIFormatRGf = 2310;
const int kCIFormatRGh = 2054;
const int kCIFormatRh = 2053;
NSString *const kCIImageApplyCleanAperture = @"kCIImageApplyCleanAperture";
NSString *const kCIImageApplyOrientationProperty = @"kCIImageApplyOrientationProperty";
NSString *const kCIImageAutoAdjustCrop = @"kCIImageAutoAdjustCrop";
NSString *const kCIImageAutoAdjustEnhance = @"kCIImageAutoAdjustEnhance";
NSString *const kCIImageAutoAdjustFeatures = @"kCIImageAutoAdjustFeatures";
NSString *const kCIImageAutoAdjustLevel = @"kCIImageAutoAdjustLevel";
NSString *const kCIImageAutoAdjustRedEye = @"kCIImageAutoAdjustRedEye";
NSString *const kCIImageAuxiliaryDepth = @"kCIImageAuxiliaryDepth";
NSString *const kCIImageAuxiliaryDisparity = @"kCIImageAuxiliaryDisparity";
NSString *const kCIImageAuxiliaryHDRGainMap = @"kCIImageAuxiliaryHDRGainMap";
NSString *const kCIImageAuxiliaryPortraitEffectsMatte = @"kCIImageAuxiliaryPortraitEffectsMatte";
NSString *const kCIImageAuxiliarySemanticSegmentationGlassesMatte = @"kCIImageAuxiliarySemanticSegmentationGlassesMatte";
NSString *const kCIImageAuxiliarySemanticSegmentationHairMatte = @"kCIImageAuxiliarySemanticSegmentationHairMatte";
NSString *const kCIImageAuxiliarySemanticSegmentationSkinMatte = @"kCIImageAuxiliarySemanticSegmentationSkinMatte";
NSString *const kCIImageAuxiliarySemanticSegmentationSkyMatte = @"kCIImageAuxiliarySemanticSegmentationSkyMatte";
NSString *const kCIImageAuxiliarySemanticSegmentationTeethMatte = @"kCIImageAuxiliarySemanticSegmentationTeethMatte";
NSString *const kCIImageCacheImmediately = @"kCIImageCacheImmediately";
NSString *const kCIImageContentAverageLightLevel = @"kCIImageContentAverageLightLevel";
NSString *const kCIImageContentHeadroom = @"kCIImageContentHeadroom";
NSString *const kCIImageExpandToHDR = @"kCIImageExpandToHDR";
NSString *const kCIImageGenerateFlexGTC = @"kCIImageGenerateFlexGTC";
NSString *const kCIImageNearestSampling = @"CIImageNearestSampling";
NSString *const kCIImageProperties = @"CIImageProperties";
NSString *const kCIImageTextureFormat = @"kCIImageTextureFormat";
NSString *const kCIImageTextureTarget = @"kCIImageTextureTarget";
NSString *const kCIImageToneMapHDRtoSDR = @"kCIImageToneMapHDRtoSDR";

// CIImageProvider.h
NSString *const kCIImageProviderTileSize = @"tile_size";
NSString *const kCIImageProviderUserInfo = @"user_info";

// CIRAWFilter_Deprecated.h
NSString *const kCIInputAllowDraftModeKey = @"inputDraftMode";
NSString *const kCIInputBaselineExposureKey = @"inputBaselineExposure";
NSString *const kCIInputBoostKey = @"inputBoost";
NSString *const kCIInputBoostShadowAmountKey = @"inputBoostShadowAmount";
NSString *const kCIInputColorNoiseReductionAmountKey = @"inputColorNoiseReductionAmount";
NSString *const kCIInputDecoderVersionKey = @"inputDecoderVersion";
NSString *const kCIInputDisableGamutMapKey = @"inputDisableGamutMap";
NSString *const kCIInputEnableChromaticNoiseTrackingKey = @"inputEnableNoiseTracking";
NSString *const kCIInputEnableEDRModeKey = @"inputEnableEDRMode";
NSString *const kCIInputEnableSharpeningKey = @"inputEnableSharpening";
NSString *const kCIInputEnableVendorLensCorrectionKey = @"inputEnableVendorLensCorrection";
NSString *const kCIInputIgnoreImageOrientationKey = @"inputIgnoreOrientation";
NSString *const kCIInputImageOrientationKey = @"inputImageOrientation";
NSString *const kCIInputLinearSpaceFilter = @"inputLinearSpaceFilter";
NSString *const kCIInputLocalToneMapAmountKey = @"inputLocalToneMapAmount";
NSString *const kCIInputLuminanceNoiseReductionAmountKey = @"inputLuminanceNoiseReductionAmount";
NSString *const kCIInputMoireAmountKey = @"inputMoireAmount";
NSString *const kCIInputNeutralChromaticityXKey = @"inputNeutralChromaticityX";
NSString *const kCIInputNeutralChromaticityYKey = @"inputNeutralChromaticityY";
NSString *const kCIInputNeutralLocationKey = @"inputNeutralLocation";
NSString *const kCIInputNeutralTemperatureKey = @"inputNeutralTemperature";
NSString *const kCIInputNeutralTintKey = @"inputNeutralTint";
NSString *const kCIInputNoiseReductionAmountKey = @"inputNoiseReductionAmount";
NSString *const kCIInputNoiseReductionContrastAmountKey = @"inputNoiseReductionContrastAmount";
NSString *const kCIInputNoiseReductionDetailAmountKey = @"inputNoiseReductionDetailAmount";
NSString *const kCIInputNoiseReductionSharpnessAmountKey = @"inputNoiseReductionSharpnessAmount";
NSString *const kCIInputScaleFactorKey = @"inputScaleFactor";
NSString *const kCIOutputNativeSizeKey = @"outputNativeSize";
NSString *const kCIPropertiesKey = @"properties";
NSString *const kCISupportedDecoderVersionsKey = @"supportedDecoderVersions";

// CISampler.h
NSString *const kCISamplerAffineMatrix = @"affine_matrix";
NSString *const kCISamplerColorSpace = @"color_space";
NSString *const kCISamplerFilterLinear = @"linear";
NSString *const kCISamplerFilterMode = @"filter_mode";
NSString *const kCISamplerFilterNearest = @"nearest";
NSString *const kCISamplerWrapBlack = @"black";
NSString *const kCISamplerWrapClamp = @"clamp";
NSString *const kCISamplerWrapMode = @"wrap_mode";
