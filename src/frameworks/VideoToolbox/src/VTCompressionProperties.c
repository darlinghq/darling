/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <VideoToolbox/VTCompressionProperties.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/videotoolbox_key_constants.m
const CFStringRef kVTCompressionPreset_Balanced = CFSTR("Balanced");
const CFStringRef kVTCompressionPreset_HighQuality = CFSTR("HighQuality");
const CFStringRef kVTCompressionPreset_HighSpeed = CFSTR("HighSpeed");
const CFStringRef kVTCompressionPreset_VideoConferencing = CFSTR("VideoConferencing");
const CFStringRef kVTCompressionPropertyKey_AllowOpenGOP = CFSTR("AllowOpenGOP");
const CFStringRef kVTCompressionPropertyKey_AlphaChannelMode = CFSTR("AlphaChannelMode");
const CFStringRef kVTCompressionPropertyKey_AspectRatio16x9 = CFSTR("AspectRatio16x9");
const CFStringRef kVTCompressionPropertyKey_BaseLayerBitRateFraction = CFSTR("BaseLayerBitRateFraction");
const CFStringRef kVTCompressionPropertyKey_BaseLayerFrameRate = CFSTR("BaseLayerFrameRate");
const CFStringRef kVTCompressionPropertyKey_CalculateMeanSquaredError = CFSTR("CalculateMeanSquaredError");
const CFStringRef kVTCompressionPropertyKey_CleanAperture = CFSTR("CleanAperture");
const CFStringRef kVTCompressionPropertyKey_ConstantQualityFactor = CFSTR("ConstantQualityFactor");
const CFStringRef kVTCompressionPropertyKey_Depth = CFSTR("Depth");
const CFStringRef kVTCompressionPropertyKey_EnableLTR = CFSTR("EnableLTR");
const CFStringRef kVTCompressionPropertyKey_EstimatedAverageBytesPerFrame = CFSTR("kVTProCodecPropertyKey_AverageBytesPerFrame");
const CFStringRef kVTCompressionPropertyKey_ExpectedDuration = CFSTR("ExpectedDuration");
const CFStringRef kVTCompressionPropertyKey_GammaLevel = CFSTR("GammaLevel");
const CFStringRef kVTCompressionPropertyKey_HasLeftStereoEyeView = CFSTR("HasLeftStereoEyeView");
const CFStringRef kVTCompressionPropertyKey_HasRightStereoEyeView = CFSTR("HasRightStereoEyeView");
const CFStringRef kVTCompressionPropertyKey_HeroEye = CFSTR("HeroEye");
const CFStringRef kVTCompressionPropertyKey_HorizontalDisparityAdjustment = CFSTR("HorizontalDisparityAdjustment");
const CFStringRef kVTCompressionPropertyKey_ICCProfile = CFSTR("ICCProfile");
const CFStringRef kVTCompressionPropertyKey_MVHEVCLeftAndRightViewIDs = CFSTR("MVHEVCLeftAndRightViewIDs");
const CFStringRef kVTCompressionPropertyKey_MVHEVCVideoLayerIDs = CFSTR("MVHEVCVideoLayerIDs");
const CFStringRef kVTCompressionPropertyKey_MVHEVCViewIDs = CFSTR("MVHEVCViewIDs");
const CFStringRef kVTCompressionPropertyKey_MaximizePowerEfficiency = CFSTR("MaximizePowerEfficiency");
const CFStringRef kVTCompressionPropertyKey_MaximumRealTimeFrameRate = CFSTR("MaximumRealTimeFrameRate");
const CFStringRef kVTCompressionPropertyKey_MultiPassStorage = CFSTR("MultiPassStorage");
const CFStringRef kVTCompressionPropertyKey_NumberOfPendingFrames = CFSTR("NumberOfPendingFrames");
const CFStringRef kVTCompressionPropertyKey_OutputBitDepth = CFSTR("OutputBitDepth");
const CFStringRef kVTCompressionPropertyKey_PixelBufferPoolIsShared = CFSTR("PixelBufferPoolIsShared");
const CFStringRef kVTCompressionPropertyKey_PixelTransferProperties = CFSTR("PixelTransferProperties");
const CFStringRef kVTCompressionPropertyKey_PreserveAlphaChannel = CFSTR("kVTCodecPropertyKey_PreserveAlphaChannel");
const CFStringRef kVTCompressionPropertyKey_ProgressiveScan = CFSTR("ProgressiveScan");
const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizationLimit = CFSTR("RecommendedParallelizationLimit");
const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumDuration = CFSTR("RecommendedParallelizedSubdivisionMinimumDuration");
const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumFrameCount = CFSTR("RecommendedParallelizedSubdivisionMinimumFrameCount");
const CFStringRef kVTCompressionPropertyKey_SourceFrameCount = CFSTR("SourceFrameCount");
const CFStringRef kVTCompressionPropertyKey_StereoCameraBaseline = CFSTR("StereoCameraBaseline");
const CFStringRef kVTCompressionPropertyKey_SupportedPresetDictionaries = CFSTR("SupportedPresetDictionaries");
const CFStringRef kVTCompressionPropertyKey_SupportsBaseFrameQP = CFSTR("SupportsBaseFrameQP");
const CFStringRef kVTCompressionPropertyKey_TargetQualityForAlpha = CFSTR("TargetQualityForAlpha");
const CFStringRef kVTCompressionPropertyKey_UsingGPURegistryID = CFSTR("UsingMetalRegistryID");
const CFStringRef kVTCompressionPropertyKey_VideoEncoderPixelBufferAttributes = CFSTR("VideoEncoderPixelBufferAttributes");
const CFStringRef kVTCompressionPropertyKey_ViewPackingKind = CFSTR("ViewPackingKind");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOrientationQuaternion = CFSTR("ExtrinsicOrientationQuaternion");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOriginSource = CFSTR("ExtrinsicOriginSource");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrix = CFSTR("IntrinsicMatrix");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixProjectionOffset = CFSTR("IntrinsicMatrixProjectionOffset");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixReferenceDimensions = CFSTR("IntrinsicMatrixReferenceDimensions");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensAlgorithmKind = CFSTR("LensAlgorithmKind");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensDistortions = CFSTR("LensDistortions");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensDomain = CFSTR("LensDomain");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialX = CFSTR("LensFrameAdjustmentsPolynomialX");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialY = CFSTR("LensFrameAdjustmentsPolynomialY");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensIdentifier = CFSTR("LensIdentifier");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensRole = CFSTR("LensRole");
const CFStringRef kVTCompressionPropertyCameraCalibrationKey_RadialAngleLimit = CFSTR("RadialAngleLimit");
const CFStringRef kVTAlphaChannelMode_PremultipliedAlpha = CFSTR("PremultipliedAlpha");
const CFStringRef kVTAlphaChannelMode_StraightAlpha = CFSTR("StraightAlpha");
const CFStringRef kVTCameraCalibrationExtrinsicOriginSource_StereoCameraSystemBaseline = CFSTR("StereoCameraSystemBaseline");
const CFStringRef kVTCameraCalibrationLensAlgorithmKind_ParametricLens = CFSTR("ParametricLens");
const CFStringRef kVTCameraCalibrationLensDomain_Color = CFSTR("Color");
const CFStringRef kVTCameraCalibrationLensRole_Left = CFSTR("Left");
const CFStringRef kVTCameraCalibrationLensRole_Mono = CFSTR("Mono");
const CFStringRef kVTCameraCalibrationLensRole_Right = CFSTR("Right");
const CFStringRef kVTHDRMetadataInsertionMode_Auto = CFSTR("HDRMetadataInsertionMode_Auto");
const CFStringRef kVTHDRMetadataInsertionMode_RequestSDRRangePreservation = CFSTR("HDRMetadataInsertionMode_RequestSDRRangePreservation");
const CFStringRef kVTHeroEye_Left = CFSTR("Left");
const CFStringRef kVTHeroEye_Right = CFSTR("Right");
const CFStringRef kVTProjectionKind_HalfEquirectangular = CFSTR("HalfEquirectangular");
const CFStringRef kVTProjectionKind_ParametricImmersive = CFSTR("ParametricImmersive");
const CFStringRef kVTProjectionKind_Rectilinear = CFSTR("Rectilinear");
const CFStringRef kVTViewPackingKind_OverUnder = CFSTR("OverUnder");
const CFStringRef kVTViewPackingKind_SideBySide = CFSTR("SideBySide");
const CFStringRef kVTProfileLevel_H263_Profile0_Level10 = CFSTR("H263_Profile0_Level10");
const CFStringRef kVTProfileLevel_H263_Profile0_Level45 = CFSTR("H263_Profile0_Level45");
const CFStringRef kVTProfileLevel_H263_Profile3_Level45 = CFSTR("H263_Profile3_Level45");
const CFStringRef kVTProfileLevel_H264_ConstrainedBaseline_AutoLevel = CFSTR("H264_ConstrainedBaseline_AutoLevel");
const CFStringRef kVTProfileLevel_H264_ConstrainedHigh_AutoLevel = CFSTR("H264_ConstrainedHigh_AutoLevel");
const CFStringRef kVTProfileLevel_H264_Extended_AutoLevel = CFSTR("H264_Extended_AutoLevel");
const CFStringRef kVTProfileLevel_HEVC_Main42210_AutoLevel = CFSTR("HEVC_Main42210_AutoLevel");
const CFStringRef kVTProfileLevel_HEVC_Monochrome10_AutoLevel = CFSTR("HEVC_Monochrome10_AutoLevel");
const CFStringRef kVTProfileLevel_HEVC_Monochrome_AutoLevel = CFSTR("HEVC_Monochrome_AutoLevel");
const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L0 = CFSTR("MP4V_AdvancedSimple_L0");
const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L1 = CFSTR("MP4V_AdvancedSimple_L1");
const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L2 = CFSTR("MP4V_AdvancedSimple_L2");
const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L3 = CFSTR("MP4V_AdvancedSimple_L3");
const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L4 = CFSTR("MP4V_AdvancedSimple_L4");
const CFStringRef kVTProfileLevel_MP4V_Main_L2 = CFSTR("MP4V_Main_L2");
const CFStringRef kVTProfileLevel_MP4V_Main_L3 = CFSTR("MP4V_Main_L3");
const CFStringRef kVTProfileLevel_MP4V_Main_L4 = CFSTR("MP4V_Main_L4");
const CFStringRef kVTProfileLevel_MP4V_Simple_L0 = CFSTR("MP4V_Simple_L0");
const CFStringRef kVTProfileLevel_MP4V_Simple_L1 = CFSTR("MP4V_Simple_L1");
const CFStringRef kVTProfileLevel_MP4V_Simple_L2 = CFSTR("MP4V_Simple_L2");
const CFStringRef kVTProfileLevel_MP4V_Simple_L3 = CFSTR("_MP4V_Simple_L3");
const CFStringRef kVTEncodeFrameOptionKey_AcknowledgedLTRTokens = CFSTR("AcknowledgedLTRTokens");
const CFStringRef kVTEncodeFrameOptionKey_ForceLTRRefresh = CFSTR("ForceLTRRefresh");
const CFStringRef kVTSampleAttachmentKey_QualityMetrics = CFSTR("QualityMetrics");
const CFStringRef kVTSampleAttachmentKey_RequireLTRAcknowledgementToken = CFSTR("RequireLTRAcknowledgementToken");
const CFStringRef kVTSampleAttachmentQualityMetricsKey_ChromaBlueMeanSquaredError = CFSTR("ChromaBlueMeanSquaredError");
const CFStringRef kVTSampleAttachmentQualityMetricsKey_ChromaRedMeanSquaredError = CFSTR("ChromaRedMeanSquaredError");
const CFStringRef kVTSampleAttachmentQualityMetricsKey_LumaMeanSquaredError = CFSTR("LumaMeanSquaredError");
const CFStringRef kVTVideoEncoderSpecification_EncoderID = CFSTR("EncoderID");
const CFStringRef kVTVideoEncoderSpecification_PreferredEncoderGPURegistryID = CFSTR("PreferredEncoderGPURegistryID");
VTHDRPerFrameMetadataGenerationHDRFormatType const kVTHDRPerFrameMetadataGenerationHDRFormatType_DolbyVision = CFSTR("DolbyVision");
const CFStringRef kVTHDRPerFrameMetadataGenerationOptionsKey_HDRFormats = CFSTR("HDRFormats");
const CFStringRef kVTMotionEstimationSessionCreationOption_Label = CFSTR("Label");
const CFStringRef kVTMotionEstimationSessionCreationOption_MotionVectorSize = CFSTR("MotionVectorSize");
const CFStringRef kVTMotionEstimationSessionCreationOption_UseMultiPassSearch = CFSTR("UseMultiPassSearch");
const CFStringRef kVTMultiPassStorageCreationOption_DoNotDelete = CFSTR("DoNotDelete");

const CFStringRef kVTCompressionPropertyKey_MaxKeyFrameIntervalDuration = CFSTR("MaxKeyFrameIntervalDuration");

const CFStringRef kVTCompressionPropertyKey_DataRateLimits = CFSTR("DataRateLimits");

const CFStringRef kVTProfileLevel_H264_High_AutoLevel = CFSTR("H264_High_AutoLevel");

const CFStringRef kVTCompressionPropertyKey_MaxFrameDelayCount = CFSTR("MaxFrameDelayCount");

const CFStringRef kVTCompressionPropertyKey_ExpectedFrameRate = CFSTR("ExpectedFrameRate");

const CFStringRef kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder = CFSTR("RequireHardwareAcceleratedVideoEncoder");

// Values observed on macOS by printing the public constants.
const CFStringRef kVTCompressionPropertyKey_ColorPrimaries = CFSTR("ColorPrimaries");
const CFStringRef kVTCompressionPropertyKey_TransferFunction = CFSTR("TransferFunction");
const CFStringRef kVTCompressionPropertyKey_YCbCrMatrix = CFSTR("YCbCrMatrix");
const CFStringRef kVTCompressionPropertyKey_BaseLayerFrameRateFraction = CFSTR("BaseLayerFrameRateFraction");
const CFStringRef kVTVideoEncoderSpecification_EnableLowLatencyRateControl = CFSTR("EnableLowLatencyRateControl");

const CFStringRef kVTProfileLevel_H264_Baseline_1_3 = CFSTR("H264_Baseline_1_3");
const CFStringRef kVTProfileLevel_H264_Baseline_3_0 = CFSTR("H264_Baseline_3_0");
const CFStringRef kVTProfileLevel_H264_Baseline_3_1 = CFSTR("H264_Baseline_3_1");
const CFStringRef kVTProfileLevel_H264_Baseline_3_2 = CFSTR("H264_Baseline_3_2");
const CFStringRef kVTProfileLevel_H264_Baseline_4_0 = CFSTR("H264_Baseline_4_0");
const CFStringRef kVTProfileLevel_H264_Baseline_4_1 = CFSTR("H264_Baseline_4_1");
const CFStringRef kVTProfileLevel_H264_Baseline_4_2 = CFSTR("H264_Baseline_4_2");
const CFStringRef kVTProfileLevel_H264_Baseline_5_0 = CFSTR("H264_Baseline_5_0");
const CFStringRef kVTProfileLevel_H264_Baseline_5_1 = CFSTR("H264_Baseline_5_1");
const CFStringRef kVTProfileLevel_H264_Baseline_5_2 = CFSTR("H264_Baseline_5_2");
const CFStringRef kVTProfileLevel_H264_Extended_5_0 = CFSTR("H264_Extended_5_0");
const CFStringRef kVTProfileLevel_H264_High_3_0 = CFSTR("H264_High_3_0");
const CFStringRef kVTProfileLevel_H264_High_3_1 = CFSTR("H264_High_3_1");
const CFStringRef kVTProfileLevel_H264_High_3_2 = CFSTR("H264_High_3_2");
const CFStringRef kVTProfileLevel_H264_High_4_0 = CFSTR("H264_High_4_0");
const CFStringRef kVTProfileLevel_H264_High_4_1 = CFSTR("H264_High_4_1");
const CFStringRef kVTProfileLevel_H264_High_4_2 = CFSTR("H264_High_4_2");
const CFStringRef kVTProfileLevel_H264_High_5_0 = CFSTR("H264_High_5_0");
const CFStringRef kVTProfileLevel_H264_High_5_1 = CFSTR("H264_High_5_1");
const CFStringRef kVTProfileLevel_H264_High_5_2 = CFSTR("H264_High_5_2");
const CFStringRef kVTProfileLevel_H264_Main_3_0 = CFSTR("H264_Main_3_0");
const CFStringRef kVTProfileLevel_H264_Main_3_1 = CFSTR("H264_Main_3_1");
const CFStringRef kVTProfileLevel_H264_Main_3_2 = CFSTR("H264_Main_3_2");
const CFStringRef kVTProfileLevel_H264_Main_4_0 = CFSTR("H264_Main_4_0");
const CFStringRef kVTProfileLevel_H264_Main_4_1 = CFSTR("H264_Main_4_1");
const CFStringRef kVTProfileLevel_H264_Main_4_2 = CFSTR("H264_Main_4_2");
const CFStringRef kVTProfileLevel_H264_Main_5_0 = CFSTR("H264_Main_5_0");
const CFStringRef kVTProfileLevel_H264_Main_5_1 = CFSTR("H264_Main_5_1");
const CFStringRef kVTProfileLevel_H264_Main_5_2 = CFSTR("H264_Main_5_2");

const CFStringRef kVTCompressionPropertyKey_PixelAspectRatio = CFSTR("PixelAspectRatio");
const CFStringRef kVTCompressionPropertyKey_Quality = CFSTR("Quality");
const CFStringRef kVTCompressionPropertyKey_MoreFramesAfterEnd = CFSTR("MoreFramesAfterEnd");
const CFStringRef kVTCompressionPropertyKey_MoreFramesBeforeStart = CFSTR("MoreFramesBeforeStart");
const CFStringRef kVTCompressionPropertyKey_MaxH264SliceBytes = CFSTR("MaxH264SliceBytes");
const CFStringRef kVTCompressionPropertyKey_CameraCalibrationDataLensCollection = CFSTR("CameraCalibrationDataLensCollection");
const CFStringRef kVTCompressionPropertyKey_HDRMetadataInsertionMode = CFSTR("HDRMetadataInsertionMode");
const CFStringRef kVTCompressionPropertyKey_HorizontalFieldOfView = CFSTR("HorizontalFieldOfView");
const CFStringRef kVTCompressionPropertyKey_ProjectionKind = CFSTR("ProjectionKind");
const CFStringRef kVTHDRMetadataInsertionMode_None = CFSTR("HDRMetadataInsertionMode_None");
const CFStringRef kVTProjectionKind_Equirectangular = CFSTR("Equirectangular");

const CFStringRef kVTCompressionPropertyKey_AllowTemporalCompression = CFSTR("AllowTemporalCompression");
const CFStringRef kVTCompressionPropertyKey_FieldCount = CFSTR("FieldCount");
const CFStringRef kVTCompressionPropertyKey_FieldDetail = CFSTR("FieldDetail");
const CFStringRef kVTCompressionPropertyKey_H264EntropyMode = CFSTR("H264EntropyMode");
const CFStringRef kVTCompressionPropertyKey_MaxAllowedFrameQP = CFSTR("MaxAllowedFrameQP");
const CFStringRef kVTCompressionPropertyKey_MinAllowedFrameQP = CFSTR("MinAllowedFrameQP");
const CFStringRef kVTCompressionPropertyKey_PreserveDynamicHDRMetadata = CFSTR("PreserveDynamicHDRMetadata");
const CFStringRef kVTCompressionPropertyKey_PrioritizeEncodingSpeedOverQuality = CFSTR("PrioritizeEncodingSpeedOverQuality");
const CFStringRef kVTCompressionPropertyKey_ReferenceBufferCount = CFSTR("ReferenceBufferCount");
const CFStringRef kVTCompressionPropertyKey_SuggestedLookAheadFrameCount = CFSTR("LookAheadFrames");
const CFStringRef kVTCompressionPropertyKey_VBVBufferDuration = CFSTR("VBVBufferDuration");
const CFStringRef kVTCompressionPropertyKey_VBVMaxBitRate = CFSTR("VBVMaxBitRate");
const CFStringRef kVTCompressionPropertyKey_VBVInitialDelayPercentage = CFSTR("VBVInitialDelayPercentage");
const CFStringRef kVTCompressionPropertyKey_VariableBitRate = CFSTR("VariableBitRate");

const CFStringRef kVTH264EntropyMode_CABAC = CFSTR("CABAC");
const CFStringRef kVTH264EntropyMode_CAVLC = CFSTR("CAVLC");
const CFStringRef kVTVideoEncoderSpecification_RequiredEncoderGPURegistryID = CFSTR("RequiredEncoderGPURegistryID");
const CFStringRef kVTPropertySupportedValueListKey = CFSTR("SupportedValueList");
// Private compression property key. GUESS: follows the kVTCompressionPropertyKey_<Suffix> ->
// "<Suffix>" naming convention; not observed on macOS.
const CFStringRef kVTCompressionPropertyKey_ThrottleForBackground = CFSTR("ThrottleForBackground");
