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

#ifndef _VTCOMPRESSIONPROPERTIES_H_
#define _VTCOMPRESSIONPROPERTIES_H_

#include <CoreFoundation/CoreFoundation.h>
#include <VideoToolbox/VTBase.h>

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MaxKeyFrameIntervalDuration;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_AllowFrameReordering;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_AverageBitRate;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MaxKeyFrameInterval;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ProfileLevel;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_RealTime;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder;
VT_EXPORT CFStringRef const kVTEncodeFrameOptionKey_ForceKeyFrame;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_AutoLevel;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_AutoLevel;
VT_EXPORT CFStringRef const kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_DataRateLimits;

VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_AutoLevel;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MaxFrameDelayCount;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ExpectedFrameRate;

VT_EXPORT CFStringRef const kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ColorPrimaries;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_TransferFunction;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_YCbCrMatrix;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_BaseLayerFrameRateFraction;
VT_EXPORT CFStringRef const kVTVideoEncoderSpecification_EnableLowLatencyRateControl;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_PixelAspectRatio;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_Quality;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MoreFramesAfterEnd;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MoreFramesBeforeStart;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MaxH264SliceBytes;

VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_AutoLevel;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_AutoLevel;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_1_3;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_3_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_3_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_3_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_4_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_4_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_4_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_5_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_5_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Baseline_5_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Extended_5_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_3_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_3_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_3_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_4_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_4_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_4_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_5_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_5_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_High_5_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_3_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_3_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_3_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_4_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_4_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_4_2;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_5_0;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_5_1;
VT_EXPORT CFStringRef const kVTProfileLevel_H264_Main_5_2;

VT_EXPORT CFStringRef const kVTEncodeFrameOptionKey_ForceKeyFrame;
VT_EXPORT CFStringRef const kVTEncodeFrameOptionKey_BaseFrameQP;

VT_EXPORT CFStringRef const kVTCompressionPropertyKey_EncoderID;
VT_EXPORT CFStringRef const kVTProfileLevel_HEVC_Main_AutoLevel;
VT_EXPORT CFStringRef const kVTProfileLevel_HEVC_Main10_AutoLevel;

// CFData, 24 bytes (the layout of the mastering display colour volume format description extension).
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MasteringDisplayColorVolume;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_CameraCalibrationDataLensCollection;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_HDRMetadataInsertionMode;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_HorizontalFieldOfView;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ProjectionKind;
VT_EXPORT CFStringRef const kVTHDRMetadataInsertionMode_None;
VT_EXPORT CFStringRef const kVTProjectionKind_Equirectangular;

// CFNumber, bits per second. Valid only for encoders that support constant bit rate.
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ConstantBitRate;

// CFNumber, spatial QP adaptation level.
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_SpatialAdaptiveQPLevel;

enum
{
	kVTQPModulationLevel_Default = -1,
	kVTQPModulationLevel_Disable = 0,
};

// CFData, the content light level information from the format description.
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ContentLightLevelInfo;

// Encoder controls. Darling's encoder honours AllowTemporalCompression, H264EntropyMode, MinAllowedFrameQP,
// MaxAllowedFrameQP, VBVMaxBitRate and VBVBufferDuration; setting any other of them fails with
// kVTPropertyNotSupportedErr, the documented answer for a property the encoder does not support.
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_AllowTemporalCompression;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_FieldCount;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_FieldDetail;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_H264EntropyMode;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MaxAllowedFrameQP;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_MinAllowedFrameQP;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_PreserveDynamicHDRMetadata;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_PrioritizeEncodingSpeedOverQuality;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_ReferenceBufferCount;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_SuggestedLookAheadFrameCount;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_VBVBufferDuration;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_VBVMaxBitRate;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_VBVInitialDelayPercentage;
VT_EXPORT CFStringRef const kVTCompressionPropertyKey_VariableBitRate;

VT_EXPORT CFStringRef const kVTH264EntropyMode_CABAC;
VT_EXPORT CFStringRef const kVTH264EntropyMode_CAVLC;
VT_EXPORT CFStringRef const kVTVideoEncoderSpecification_RequiredEncoderGPURegistryID;

// Key of the supported-value array in a supported-property dictionary.
VT_EXPORT CFStringRef const kVTPropertySupportedValueListKey;

VT_EXPORT const CFStringRef kVTCompressionPreset_Balanced API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPreset_HighQuality API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPreset_HighSpeed API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPreset_VideoConferencing API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_AllowOpenGOP API_AVAILABLE(macos(10.14));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_AlphaChannelMode API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_AspectRatio16x9 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_BaseLayerBitRateFraction API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_BaseLayerFrameRate API_AVAILABLE(macos(10.13));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_CalculateMeanSquaredError API_AVAILABLE(macos(14.4));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_CleanAperture API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_ConstantQualityFactor API_AVAILABLE(macos(27.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_Depth API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_EnableLTR API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_EstimatedAverageBytesPerFrame API_AVAILABLE(macos(13.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_ExpectedDuration API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_GammaLevel API_AVAILABLE(macos(10.9));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_HasLeftStereoEyeView API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_HasRightStereoEyeView API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_HeroEye API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_HorizontalDisparityAdjustment API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_ICCProfile API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MVHEVCLeftAndRightViewIDs API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MVHEVCVideoLayerIDs API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MVHEVCViewIDs API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MaximizePowerEfficiency API_AVAILABLE(macos(10.14));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MaximumRealTimeFrameRate API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_MultiPassStorage API_AVAILABLE(macos(10.10));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_NumberOfPendingFrames API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_OutputBitDepth API_AVAILABLE(macos(12.3));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_PixelBufferPoolIsShared API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_PixelTransferProperties API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_PreserveAlphaChannel API_AVAILABLE(macos(13.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_ProgressiveScan API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizationLimit API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumDuration API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_RecommendedParallelizedSubdivisionMinimumFrameCount API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_SourceFrameCount API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_StereoCameraBaseline API_AVAILABLE(macos(14.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_SupportedPresetDictionaries API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_SupportsBaseFrameQP API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_TargetQualityForAlpha API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_UsingGPURegistryID API_AVAILABLE(macos(10.14));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_VideoEncoderPixelBufferAttributes API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTCompressionPropertyKey_ViewPackingKind API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOrientationQuaternion API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_ExtrinsicOriginSource API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrix API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixProjectionOffset API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_IntrinsicMatrixReferenceDimensions API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensAlgorithmKind API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensDistortions API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensDomain API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialX API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensFrameAdjustmentsPolynomialY API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensIdentifier API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_LensRole API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCompressionPropertyCameraCalibrationKey_RadialAngleLimit API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTAlphaChannelMode_PremultipliedAlpha API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTAlphaChannelMode_StraightAlpha API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTCameraCalibrationExtrinsicOriginSource_StereoCameraSystemBaseline API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCameraCalibrationLensAlgorithmKind_ParametricLens API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCameraCalibrationLensDomain_Color API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCameraCalibrationLensRole_Left API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCameraCalibrationLensRole_Mono API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTCameraCalibrationLensRole_Right API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTHDRMetadataInsertionMode_Auto API_AVAILABLE(macos(11.0));
VT_EXPORT const CFStringRef kVTHDRMetadataInsertionMode_RequestSDRRangePreservation API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTHeroEye_Left API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTHeroEye_Right API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTProjectionKind_HalfEquirectangular API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTProjectionKind_ParametricImmersive API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTProjectionKind_Rectilinear API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTViewPackingKind_OverUnder API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTViewPackingKind_SideBySide API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTProfileLevel_H263_Profile0_Level10 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_H263_Profile0_Level45 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_H263_Profile3_Level45 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_H264_ConstrainedBaseline_AutoLevel API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTProfileLevel_H264_ConstrainedHigh_AutoLevel API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTProfileLevel_H264_Extended_AutoLevel API_AVAILABLE(macos(10.9));
VT_EXPORT const CFStringRef kVTProfileLevel_HEVC_Main42210_AutoLevel API_AVAILABLE(macos(12.3));
VT_EXPORT const CFStringRef kVTProfileLevel_HEVC_Monochrome10_AutoLevel API_AVAILABLE(macos(10.15));
VT_EXPORT const CFStringRef kVTProfileLevel_HEVC_Monochrome_AutoLevel API_AVAILABLE(macos(10.13));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L0 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L1 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L2 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L3 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_AdvancedSimple_L4 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Main_L2 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Main_L3 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Main_L4 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Simple_L0 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Simple_L1 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Simple_L2 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTProfileLevel_MP4V_Simple_L3 API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTEncodeFrameOptionKey_AcknowledgedLTRTokens API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTEncodeFrameOptionKey_ForceLTRRefresh API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTSampleAttachmentKey_QualityMetrics API_AVAILABLE(macos(14.4));
VT_EXPORT const CFStringRef kVTSampleAttachmentKey_RequireLTRAcknowledgementToken API_AVAILABLE(macos(12.0));
VT_EXPORT const CFStringRef kVTSampleAttachmentQualityMetricsKey_ChromaBlueMeanSquaredError API_AVAILABLE(macos(14.4));
VT_EXPORT const CFStringRef kVTSampleAttachmentQualityMetricsKey_ChromaRedMeanSquaredError API_AVAILABLE(macos(14.4));
VT_EXPORT const CFStringRef kVTSampleAttachmentQualityMetricsKey_LumaMeanSquaredError API_AVAILABLE(macos(14.4));
VT_EXPORT const CFStringRef kVTVideoEncoderSpecification_EncoderID API_AVAILABLE(macos(10.8));
VT_EXPORT const CFStringRef kVTVideoEncoderSpecification_PreferredEncoderGPURegistryID API_AVAILABLE(macos(10.14));

typedef CFStringRef VTHDRPerFrameMetadataGenerationHDRFormatType;

VT_EXPORT VTHDRPerFrameMetadataGenerationHDRFormatType const kVTHDRPerFrameMetadataGenerationHDRFormatType_DolbyVision API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTHDRPerFrameMetadataGenerationOptionsKey_HDRFormats API_AVAILABLE(macos(15.0));
VT_EXPORT const CFStringRef kVTMotionEstimationSessionCreationOption_Label API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTMotionEstimationSessionCreationOption_MotionVectorSize API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTMotionEstimationSessionCreationOption_UseMultiPassSearch API_AVAILABLE(macos(26.0));
VT_EXPORT const CFStringRef kVTMultiPassStorageCreationOption_DoNotDelete API_AVAILABLE(macos(10.10));

enum
{
	kVTUnlimitedFrameDelayCount = -1,
};

#endif
