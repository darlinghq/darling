// CFLAGS: -framework Foundation -framework VideoToolbox
// Copyright (C) 2026 Darling developers
//
// VideoToolbox string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define CF_ROW(constant, expected) #constant, &constant, CFSTR(expected)

static const struct {
	const char *name;
	const CFStringRef *constant;
	CFStringRef expected;
} cfRows[] = {
	{CF_ROW(kVTCompressionPreset_Balanced, "Balanced")},
	{CF_ROW(kVTCompressionPreset_HighQuality, "HighQuality")},
	{CF_ROW(kVTCompressionPreset_HighSpeed, "HighSpeed")},
	{CF_ROW(kVTCompressionPreset_VideoConferencing, "VideoConferencing")},
	{CF_ROW(kVTCompressionPropertyKey_AllowOpenGOP, "AllowOpenGOP")},
	{CF_ROW(kVTCompressionPropertyKey_AlphaChannelMode, "AlphaChannelMode")},
	{CF_ROW(kVTCompressionPropertyKey_AspectRatio16x9, "AspectRatio16x9")},
	{CF_ROW(kVTCompressionPropertyKey_BaseLayerBitRateFraction, "BaseLayerBitRateFraction")},
	{CF_ROW(kVTCompressionPropertyKey_BaseLayerFrameRate, "BaseLayerFrameRate")},
	{CF_ROW(kVTCompressionPropertyKey_CalculateMeanSquaredError, "CalculateMeanSquaredError")},
	{CF_ROW(kVTCompressionPropertyKey_CleanAperture, "CleanAperture")},
	{CF_ROW(kVTCompressionPropertyKey_ConstantQualityFactor, "ConstantQualityFactor")},
	{CF_ROW(kVTCompressionPropertyKey_Depth, "Depth")},
	{CF_ROW(kVTCompressionPropertyKey_EnableLTR, "EnableLTR")},
	{CF_ROW(kVTCompressionPropertyKey_EstimatedAverageBytesPerFrame, "kVTProCodecPropertyKey_AverageBytesPerFrame")},
	{CF_ROW(kVTCompressionPropertyKey_ExpectedDuration, "ExpectedDuration")},
	{CF_ROW(kVTCompressionPropertyKey_GammaLevel, "GammaLevel")},
	{CF_ROW(kVTCompressionPropertyKey_HasLeftStereoEyeView, "HasLeftStereoEyeView")},
	{CF_ROW(kVTCompressionPropertyKey_HasRightStereoEyeView, "HasRightStereoEyeView")},
	{CF_ROW(kVTCompressionPropertyKey_HeroEye, "HeroEye")},
	{CF_ROW(kVTCompressionPropertyKey_HorizontalDisparityAdjustment, "HorizontalDisparityAdjustment")},
	{CF_ROW(kVTCompressionPropertyKey_ICCProfile, "ICCProfile")},
	{CF_ROW(kVTCompressionPropertyKey_MVHEVCLeftAndRightViewIDs, "MVHEVCLeftAndRightViewIDs")},
	{CF_ROW(kVTCompressionPropertyKey_MVHEVCVideoLayerIDs, "MVHEVCVideoLayerIDs")},
	{CF_ROW(kVTCompressionPropertyKey_MVHEVCViewIDs, "MVHEVCViewIDs")},
	{CF_ROW(kVTCompressionPropertyKey_MaximizePowerEfficiency, "MaximizePowerEfficiency")},
	{CF_ROW(kVTCompressionPropertyKey_MaximumRealTimeFrameRate, "MaximumRealTimeFrameRate")},
	{CF_ROW(kVTCompressionPropertyKey_MultiPassStorage, "MultiPassStorage")},
	{CF_ROW(kVTCompressionPropertyKey_NumberOfPendingFrames, "NumberOfPendingFrames")},
	{CF_ROW(kVTCompressionPropertyKey_OutputBitDepth, "OutputBitDepth")},
	{CF_ROW(kVTCompressionPropertyKey_PixelBufferPoolIsShared, "PixelBufferPoolIsShared")},
	{CF_ROW(kVTCompressionPropertyKey_PixelTransferProperties, "PixelTransferProperties")},
	{CF_ROW(kVTCompressionPropertyKey_PreserveAlphaChannel, "kVTCodecPropertyKey_PreserveAlphaChannel")},
	{CF_ROW(kVTCompressionPropertyKey_ProgressiveScan, "ProgressiveScan")},
	{CF_ROW(kVTCompressionPropertyKey_RecommendedParallelizationLimit, "RecommendedParallelizationLimit")},
	{CF_ROW(kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumDuration, "RecommendedParallelizedSubdivisionMinimumDuration")},
	{CF_ROW(kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumFrameCount, "RecommendedParallelizedSubdivisionMinimumFrameCount")},
	{CF_ROW(kVTCompressionPropertyKey_SourceFrameCount, "SourceFrameCount")},
	{CF_ROW(kVTCompressionPropertyKey_StereoCameraBaseline, "StereoCameraBaseline")},
	{CF_ROW(kVTCompressionPropertyKey_SupportedPresetDictionaries, "SupportedPresetDictionaries")},
	{CF_ROW(kVTCompressionPropertyKey_SupportsBaseFrameQP, "SupportsBaseFrameQP")},
	{CF_ROW(kVTCompressionPropertyKey_TargetQualityForAlpha, "TargetQualityForAlpha")},
	{CF_ROW(kVTCompressionPropertyKey_UsingGPURegistryID, "UsingMetalRegistryID")},
	{CF_ROW(kVTCompressionPropertyKey_VideoEncoderPixelBufferAttributes, "VideoEncoderPixelBufferAttributes")},
	{CF_ROW(kVTCompressionPropertyKey_ViewPackingKind, "ViewPackingKind")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOrientationQuaternion, "ExtrinsicOrientationQuaternion")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOriginSource, "ExtrinsicOriginSource")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrix, "IntrinsicMatrix")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixProjectionOffset, "IntrinsicMatrixProjectionOffset")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixReferenceDimensions, "IntrinsicMatrixReferenceDimensions")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensAlgorithmKind, "LensAlgorithmKind")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensDistortions, "LensDistortions")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensDomain, "LensDomain")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialX, "LensFrameAdjustmentsPolynomialX")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialY, "LensFrameAdjustmentsPolynomialY")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensIdentifier, "LensIdentifier")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_LensRole, "LensRole")},
	{CF_ROW(kVTCompressionPropertyCameraCalibrationKey_RadialAngleLimit, "RadialAngleLimit")},
	{CF_ROW(kVTAlphaChannelMode_PremultipliedAlpha, "PremultipliedAlpha")},
	{CF_ROW(kVTAlphaChannelMode_StraightAlpha, "StraightAlpha")},
	{CF_ROW(kVTCameraCalibrationExtrinsicOriginSource_StereoCameraSystemBaseline, "StereoCameraSystemBaseline")},
	{CF_ROW(kVTCameraCalibrationLensAlgorithmKind_ParametricLens, "ParametricLens")},
	{CF_ROW(kVTCameraCalibrationLensDomain_Color, "Color")},
	{CF_ROW(kVTCameraCalibrationLensRole_Left, "Left")},
	{CF_ROW(kVTCameraCalibrationLensRole_Mono, "Mono")},
	{CF_ROW(kVTCameraCalibrationLensRole_Right, "Right")},
	{CF_ROW(kVTHDRMetadataInsertionMode_Auto, "HDRMetadataInsertionMode_Auto")},
	{CF_ROW(kVTHDRMetadataInsertionMode_RequestSDRRangePreservation, "HDRMetadataInsertionMode_RequestSDRRangePreservation")},
	{CF_ROW(kVTHeroEye_Left, "Left")},
	{CF_ROW(kVTHeroEye_Right, "Right")},
	{CF_ROW(kVTProjectionKind_HalfEquirectangular, "HalfEquirectangular")},
	{CF_ROW(kVTProjectionKind_ParametricImmersive, "ParametricImmersive")},
	{CF_ROW(kVTProjectionKind_Rectilinear, "Rectilinear")},
	{CF_ROW(kVTViewPackingKind_OverUnder, "OverUnder")},
	{CF_ROW(kVTViewPackingKind_SideBySide, "SideBySide")},
	{CF_ROW(kVTProfileLevel_H263_Profile0_Level10, "H263_Profile0_Level10")},
	{CF_ROW(kVTProfileLevel_H263_Profile0_Level45, "H263_Profile0_Level45")},
	{CF_ROW(kVTProfileLevel_H263_Profile3_Level45, "H263_Profile3_Level45")},
	{CF_ROW(kVTProfileLevel_H264_ConstrainedBaseline_AutoLevel, "H264_ConstrainedBaseline_AutoLevel")},
	{CF_ROW(kVTProfileLevel_H264_ConstrainedHigh_AutoLevel, "H264_ConstrainedHigh_AutoLevel")},
	{CF_ROW(kVTProfileLevel_H264_Extended_AutoLevel, "H264_Extended_AutoLevel")},
	{CF_ROW(kVTProfileLevel_HEVC_Main42210_AutoLevel, "HEVC_Main42210_AutoLevel")},
	{CF_ROW(kVTProfileLevel_HEVC_Monochrome10_AutoLevel, "HEVC_Monochrome10_AutoLevel")},
	{CF_ROW(kVTProfileLevel_HEVC_Monochrome_AutoLevel, "HEVC_Monochrome_AutoLevel")},
	{CF_ROW(kVTProfileLevel_MP4V_AdvancedSimple_L0, "MP4V_AdvancedSimple_L0")},
	{CF_ROW(kVTProfileLevel_MP4V_AdvancedSimple_L1, "MP4V_AdvancedSimple_L1")},
	{CF_ROW(kVTProfileLevel_MP4V_AdvancedSimple_L2, "MP4V_AdvancedSimple_L2")},
	{CF_ROW(kVTProfileLevel_MP4V_AdvancedSimple_L3, "MP4V_AdvancedSimple_L3")},
	{CF_ROW(kVTProfileLevel_MP4V_AdvancedSimple_L4, "MP4V_AdvancedSimple_L4")},
	{CF_ROW(kVTProfileLevel_MP4V_Main_L2, "MP4V_Main_L2")},
	{CF_ROW(kVTProfileLevel_MP4V_Main_L3, "MP4V_Main_L3")},
	{CF_ROW(kVTProfileLevel_MP4V_Main_L4, "MP4V_Main_L4")},
	{CF_ROW(kVTProfileLevel_MP4V_Simple_L0, "MP4V_Simple_L0")},
	{CF_ROW(kVTProfileLevel_MP4V_Simple_L1, "MP4V_Simple_L1")},
	{CF_ROW(kVTProfileLevel_MP4V_Simple_L2, "MP4V_Simple_L2")},
	{CF_ROW(kVTProfileLevel_MP4V_Simple_L3, "_MP4V_Simple_L3")},
	{CF_ROW(kVTEncodeFrameOptionKey_AcknowledgedLTRTokens, "AcknowledgedLTRTokens")},
	{CF_ROW(kVTEncodeFrameOptionKey_ForceLTRRefresh, "ForceLTRRefresh")},
	{CF_ROW(kVTSampleAttachmentKey_QualityMetrics, "QualityMetrics")},
	{CF_ROW(kVTSampleAttachmentKey_RequireLTRAcknowledgementToken, "RequireLTRAcknowledgementToken")},
	{CF_ROW(kVTSampleAttachmentQualityMetricsKey_ChromaBlueMeanSquaredError, "ChromaBlueMeanSquaredError")},
	{CF_ROW(kVTSampleAttachmentQualityMetricsKey_ChromaRedMeanSquaredError, "ChromaRedMeanSquaredError")},
	{CF_ROW(kVTSampleAttachmentQualityMetricsKey_LumaMeanSquaredError, "LumaMeanSquaredError")},
	{CF_ROW(kVTVideoEncoderSpecification_EncoderID, "EncoderID")},
	{CF_ROW(kVTVideoEncoderSpecification_PreferredEncoderGPURegistryID, "PreferredEncoderGPURegistryID")},
	{CF_ROW(kVTDecodeFrameOptionKey_ContentAnalyzerCropRectangle, "ContentAnalyzerCropRectangle")},
	{CF_ROW(kVTDecodeFrameOptionKey_ContentAnalyzerRotation, "ContentAnalyzerRotation")},
	{CF_ROW(kVTDecompressionPropertyKey_AllowBitstreamToChangeFrameDimensions, "AllowBitstreamToChangeFrameDimensions")},
	{CF_ROW(kVTDecompressionPropertyKey_DecoderProducesRAWOutput, "DecoderProducesRAWOutput")},
	{CF_ROW(kVTDecompressionPropertyKey_GeneratePerFrameHDRDisplayMetadata, "GeneratePerFrameHDRDisplayMetadata")},
	{CF_ROW(kVTDecompressionPropertyKey_MaximizePowerEfficiency, "MaximizePowerEfficiency")},
	{CF_ROW(kVTDecompressionPropertyKey_OnlyTheseFrames, "OnlyTheseFrames")},
	{CF_ROW(kVTDecompressionPropertyKey_PixelBufferPoolIsShared, "PixelBufferPoolIsShared")},
	{CF_ROW(kVTDecompressionPropertyKey_PixelFormatsWithReducedResolutionSupport, "PixelFormatsWithReducedResolutionSupport")},
	{CF_ROW(kVTDecompressionPropertyKey_PixelTransferProperties, "PixelTransferProperties")},
	{CF_ROW(kVTDecompressionPropertyKey_PropagatePerFrameHDRDisplayMetadata, "PropagatePerFrameHDRDisplayMetadata")},
	{CF_ROW(kVTDecompressionPropertyKey_ReducedCoefficientDecode, "ReducedCoefficientDecode")},
	{CF_ROW(kVTDecompressionPropertyKey_ReducedFrameDelivery, "ReducedFrameDelivery")},
	{CF_ROW(kVTDecompressionPropertyKey_ReducedResolutionDecode, "ReducedResolutionDecode")},
	{CF_ROW(kVTDecompressionPropertyKey_RequestRAWOutput, "RequestRAWOutput")},
	{CF_ROW(kVTDecompressionPropertyKey_RequestedMVHEVCVideoLayerIDs, "RequestedMVHEVCVideoLayerIDs")},
	{CF_ROW(kVTDecompressionPropertyKey_SuggestedQualityOfServiceTiers, "SuggestedQualityOfServiceTiers")},
	{CF_ROW(kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByPerformance, "SupportedPixelFormatsOrderedByPerformance")},
	{CF_ROW(kVTDecompressionPropertyKey_SupportedPixelFormatsOrderedByQuality, "SupportedPixelFormatsOrderedByQuality")},
	{CF_ROW(kVTDecompressionPropertyKey_UsingGPURegistryID, "UsingMetalRegistryID")},
	{CF_ROW(kVTDecompressionResolutionKey_Height, "Height")},
	{CF_ROW(kVTDecompressionResolutionKey_Width, "Width")},
	{CF_ROW(kVTVideoDecoderSpecification_PreferredDecoderGPURegistryID, "PreferredDecoderGPURegistryID")},
	{CF_ROW(kVTVideoDecoderSpecification_RequiredDecoderGPURegistryID, "RequiredDecoderGPURegistryID")},
	{CF_ROW(kVTDecompressionProperty_DeinterlaceMode_VerticalFilter, "VerticalFilter")},
	{CF_ROW(kVTDecompressionProperty_FieldMode_BothFields, "BothFields")},
	{CF_ROW(kVTDecompressionProperty_FieldMode_BottomFieldOnly, "BottomFieldOnly")},
	{CF_ROW(kVTDecompressionProperty_FieldMode_SingleField, "SingleField")},
	{CF_ROW(kVTDecompressionProperty_FieldMode_TopFieldOnly, "TopFieldOnly")},
	{CF_ROW(kVTDecompressionProperty_OnlyTheseFrames_AllFrames, "AllFrames")},
	{CF_ROW(kVTDecompressionProperty_OnlyTheseFrames_IFrames, "IFrames")},
	{CF_ROW(kVTDecompressionProperty_OnlyTheseFrames_KeyFrames, "KeyFrames")},
	{CF_ROW(kVTDecompressionProperty_OnlyTheseFrames_NonDroppableFrames, "NonDroppableFrames")},
	{CF_ROW(kVTDecompressionProperty_TemporalLevelLimit, "TemporalLevelLimit")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(cfRows) / sizeof(cfRows[0]); i++) {
			CFStringRef value = *cfRows[i].constant;
			if (value == NULL || !CFEqual(value, cfRows[i].expected)) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", cfRows[i].name,
				    value ? [(NSString *)value UTF8String] : "(null)", [(NSString *)cfRows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
