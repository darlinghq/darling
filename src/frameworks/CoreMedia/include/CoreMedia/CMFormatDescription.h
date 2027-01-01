/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _CMFORMATDESCRIPTION_H_
#define _CMFORMATDESCRIPTION_H_

#include <CoreMedia/CMBase.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <CoreVideo/CVImageBuffer.h>

CF_IMPLICIT_BRIDGING_ENABLED

enum {
	kCMFormatDescriptionError_InvalidParameter = -12710,
	kCMFormatDescriptionError_AllocationFailed = -12711,
	kCMFormatDescriptionError_ValueNotAvailable = -12718,
	kCMFormatDescriptionBridgeError_InvalidParameter = -12712,
	kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription = -12714,
};

typedef const struct CF_BRIDGED_TYPE(id) opaqueCMFormatDescription *CMFormatDescriptionRef;
typedef CMFormatDescriptionRef CMVideoFormatDescriptionRef;
typedef CMFormatDescriptionRef CMAudioFormatDescriptionRef;

typedef FourCharCode CMMediaType;
typedef FourCharCode CMVideoCodecType;

enum {
	kCMMediaType_Video = 'vide',
	kCMMediaType_Audio = 'soun',
	kCMMediaType_Muxed = 'muxx',
	kCMMediaType_Text = 'text',
	kCMMediaType_ClosedCaption = 'clcp',
	kCMMediaType_Subtitle = 'sbtl',
	kCMMediaType_TimeCode = 'tmcd',
	kCMMediaType_Metadata = 'meta',
	kCMMediaType_TaggedBufferGroup = 'tbgr',
};

enum {
	kCMVideoCodecType_422YpCbCr8 = '2vuy',
	kCMVideoCodecType_Animation = 'rle ',
	kCMVideoCodecType_Cinepak = 'cvid',
	kCMVideoCodecType_JPEG = 'jpeg',
	kCMVideoCodecType_JPEG_OpenDML = 'dmb1',
	kCMVideoCodecType_SorensonVideo = 'SVQ1',
	kCMVideoCodecType_SorensonVideo3 = 'SVQ3',
	kCMVideoCodecType_H263 = 'h263',
	kCMVideoCodecType_H264 = 'avc1',
	kCMVideoCodecType_HEVC = 'hvc1',
	kCMVideoCodecType_HEVCWithAlpha = 'muxa',
	kCMVideoCodecType_DolbyVisionHEVC = 'dvh1',
	kCMVideoCodecType_MPEG4Video = 'mp4v',
	kCMVideoCodecType_MPEG2Video = 'mp2v',
	kCMVideoCodecType_MPEG1Video = 'mp1v',
	kCMVideoCodecType_VP9 = 'vp09',
	kCMVideoCodecType_DVCNTSC = 'dvc ',
	kCMVideoCodecType_DVCPAL = 'dvcp',
	kCMVideoCodecType_DVCProPAL = 'dvpp',
	kCMVideoCodecType_DVCPro50NTSC = 'dv5n',
	kCMVideoCodecType_DVCPro50PAL = 'dv5p',
	kCMVideoCodecType_AppleProRes4444XQ = 'ap4x',
	kCMVideoCodecType_AppleProRes4444 = 'ap4h',
	kCMVideoCodecType_AppleProRes422HQ = 'apch',
	kCMVideoCodecType_AppleProRes422 = 'apcn',
	kCMVideoCodecType_AppleProRes422LT = 'apcs',
	kCMVideoCodecType_AppleProRes422Proxy = 'apco',
	kCMVideoCodecType_AppleProResRAW = 'aprn',
	kCMVideoCodecType_AppleProResRAWHQ = 'aprh',
	kCMVideoCodecType_AV1 = 'av01',
};

typedef struct {
	int32_t width;
	int32_t height;
} CMVideoDimensions;

CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_ITU_R_709_2;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_SMPTE_240M_1995;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_UseGamma;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_ITU_R_2020;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_ITU_R_2100_HLG;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_SMPTE_ST_2084_PQ;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_SMPTE_ST_428_1;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_Linear;
CM_EXPORT const CFStringRef kCMFormatDescriptionTransferFunction_sRGB;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_ITU_R_709_2;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_EBU_3213;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_SMPTE_C;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_ITU_R_2020;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_P22;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_P3_D65;
CM_EXPORT const CFStringRef kCMFormatDescriptionColorPrimaries_DCI_P3;
CM_EXPORT const CFStringRef kCMFormatDescriptionYCbCrMatrix_ITU_R_709_2;
CM_EXPORT const CFStringRef kCMFormatDescriptionYCbCrMatrix_ITU_R_601_4;
CM_EXPORT const CFStringRef kCMFormatDescriptionYCbCrMatrix_SMPTE_240M_1995;
CM_EXPORT const CFStringRef kCMFormatDescriptionYCbCrMatrix_ITU_R_2020;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ContentLightLevelInfo;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_Depth;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ColorPrimaries;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_TransferFunction;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_YCbCrMatrix;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_FormatName;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_FullRangeVideo;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_MasteringDisplayColorVolume;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_BitsPerComponent;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_AmbientViewingEnvironment;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_VerbatimSampleDescription;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ContainsAlphaChannel;
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_VerbatimISOSampleEntry;

// Interlaced video: values of kCMFormatDescriptionExtension_FieldDetail.
CM_EXPORT const CFStringRef kCMFormatDescriptionFieldDetail_TemporalTopFirst;
CM_EXPORT const CFStringRef kCMFormatDescriptionFieldDetail_TemporalBottomFirst;
CM_EXPORT const CFStringRef kCMFormatDescriptionFieldDetail_SpatialFirstLineEarly;
CM_EXPORT const CFStringRef kCMFormatDescriptionFieldDetail_SpatialFirstLineLate;

// Keys of the pixel aspect ratio dictionary extension.
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_PixelAspectRatioHorizontalSpacing;
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_PixelAspectRatioVerticalSpacing;

CM_EXPORT const CFStringRef kCMFormatDescriptionExtensionKey_MetadataKeyTable API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_AlphaChannelMode API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_AlternativeTransferCharacteristics API_AVAILABLE(macos(10.14));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_AuxiliaryTypeInfo API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_BytesPerRow API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_CameraCalibrationDataLensCollection API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ChromaLocationBottomField API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ChromaLocationTopField API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_CleanAperture API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ContentColorVolume API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ConvertedFromExternalSphericalTags API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_FieldCount API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_FieldDetail API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_GammaLevel API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HasAdditionalViews API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HasLeftStereoEyeView API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HasRightStereoEyeView API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HeroEye API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HorizontalDisparityAdjustment API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_HorizontalFieldOfView API_AVAILABLE(macos(12.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ICCProfile API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_LogTransferFunction API_AVAILABLE(macos(14.2));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_OriginalCompressionSettings API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_PixelAspectRatio API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ProjectionKind API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ProtectedContentOriginalFormat API_AVAILABLE(macos(11.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_RevisionLevel API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_SpatialQuality API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_StereoCameraBaseline API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_TemporalQuality API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_Vendor API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_VerbatimImageDescription API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_Version API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionExtension_ViewPackingKind API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationExtrinsicOriginSource_StereoCameraSystemBaseline API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationLensAlgorithmKind_ParametricLens API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationLensDomain_Color API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationLensRole_Left API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationLensRole_Mono API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibrationLensRole_Right API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_ExtrinsicOrientationQuaternion API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_ExtrinsicOriginSource API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_IntrinsicMatrix API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_IntrinsicMatrixProjectionOffset API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_IntrinsicMatrixReferenceDimensions API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensAlgorithmKind API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensDistortions API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensDomain API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensFrameAdjustmentsPolynomialX API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensFrameAdjustmentsPolynomialY API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensIdentifier API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_LensRole API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionCameraCalibration_RadialAngleLimit API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionAlphaChannelMode_PremultipliedAlpha API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMFormatDescriptionAlphaChannelMode_StraightAlpha API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_Bottom API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_BottomLeft API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_Center API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_DV420 API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_Left API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_Top API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionChromaLocation_TopLeft API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionConformsToMPEG2VideoProfile API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionHeroEye_Left API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionHeroEye_Right API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionLogTransferFunction_AppleLog API_AVAILABLE(macos(14.2));
CM_EXPORT const CFStringRef kCMFormatDescriptionProjectionKind_AppleImmersiveVideo API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionProjectionKind_Equirectangular API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionProjectionKind_HalfEquirectangular API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionProjectionKind_ParametricImmersive API_AVAILABLE(macos(26.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionProjectionKind_Rectilinear API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionVendor_Apple API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionViewPackingKind_OverUnder API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionViewPackingKind_SideBySide API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureHeight API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureHeightRational API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureHorizontalOffset API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureHorizontalOffsetRational API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureVerticalOffset API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureVerticalOffsetRational API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureWidth API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMFormatDescriptionKey_CleanApertureWidthRational API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_ConformingDataTypes API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_DataType API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_DataTypeNamespace API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_LanguageTag API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_LocalID API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_Namespace API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_SetupData API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_StructuralDependency API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionKey_Value API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionMetadataSpecificationKey_DataType API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionMetadataSpecificationKey_ExtendedLanguageTag API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionMetadataSpecificationKey_Identifier API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionMetadataSpecificationKey_SetupData API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataFormatDescriptionMetadataSpecificationKey_StructuralDependency API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMMetadataFormatDescription_StructuralDependencyKey_DependencyIsInvalidFlag API_AVAILABLE(macos(10.11));

typedef CFStringRef CMImageDescriptionFlavor;
typedef CFStringRef CMSoundDescriptionFlavor;

CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_ConstraintIndicatorFlags API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_LevelIndex API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_ProfileCompatibilityFlags API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_ProfileIndex API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_ProfileSpace API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_TemporalLevel API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMHEVCTemporalLevelInfoKey_TierFlag API_AVAILABLE(macos(10.13));
CM_EXPORT CMImageDescriptionFlavor const kCMImageDescriptionFlavor_3GPFamily API_AVAILABLE(macos(10.10));
CM_EXPORT CMImageDescriptionFlavor const kCMImageDescriptionFlavor_ISOFamily API_AVAILABLE(macos(10.10));
CM_EXPORT CMImageDescriptionFlavor const kCMImageDescriptionFlavor_ISOFamilyWithAppleExtensions API_AVAILABLE(macos(13.0));
CM_EXPORT CMImageDescriptionFlavor const kCMImageDescriptionFlavor_QuickTimeMovie API_AVAILABLE(macos(10.10));
CM_EXPORT CMSoundDescriptionFlavor const kCMSoundDescriptionFlavor_3GPFamily API_AVAILABLE(macos(10.10));
CM_EXPORT CMSoundDescriptionFlavor const kCMSoundDescriptionFlavor_ISOFamily API_AVAILABLE(macos(10.10));
CM_EXPORT CMSoundDescriptionFlavor const kCMSoundDescriptionFlavor_QuickTimeMovie API_AVAILABLE(macos(10.10));
CM_EXPORT CMSoundDescriptionFlavor const kCMSoundDescriptionFlavor_QuickTimeMovieV2 API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMTagCategoryKey API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMTagCollectionTagsArrayKey API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMTagDataTypeKey API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMTagValueKey API_AVAILABLE(macos(14.0));
CM_EXPORT const CFStringRef kCMTimeCodeFormatDescriptionExtension_SourceReferenceName API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTimeCodeFormatDescriptionKey_LangCode API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTimeCodeFormatDescriptionKey_Value API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionColor_Alpha API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionColor_Blue API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionColor_Green API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionColor_Red API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_BackgroundColor API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_DefaultFontName API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_DefaultStyle API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_DefaultTextBox API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_DisplayFlags API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_FontTable API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_HorizontalJustification API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_TextJustification API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionExtension_VerticalJustification API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionRect_Bottom API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionRect_Left API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionRect_Right API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionRect_Top API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_Ascent API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_EndChar API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_Font API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_FontFace API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_FontSize API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_ForegroundColor API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_Height API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextFormatDescriptionStyle_StartChar API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMTextVerticalLayout_LeftToRight API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextVerticalLayout_RightToLeft API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAlignmentType_End API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAlignmentType_Left API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAlignmentType_Middle API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAlignmentType_Right API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAlignmentType_Start API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_Alignment API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_BackgroundColorARGB API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_BaseFontSizePercentageRelativeToVideoHeight API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_BoldStyle API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_CharacterBackgroundColorARGB API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_CharacterEdgeStyle API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_FontFamilyName API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_FontFamilyNameList API_AVAILABLE(macos(13.0));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_ForegroundColorARGB API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_GenericFontFamilyName API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_ItalicStyle API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_OrthogonalLinePositionPercentageRelativeToWritingDirection API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_RelativeFontSize API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_TextPositionPercentageRelativeToWritingDirection API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_UnderlineStyle API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_VerticalLayout API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupAttribute_WritingDirectionSizePercentage API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupCharacterEdgeStyle_Depressed API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupCharacterEdgeStyle_DropShadow API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupCharacterEdgeStyle_None API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupCharacterEdgeStyle_Raised API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupCharacterEdgeStyle_Uniform API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Casual API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Cursive API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Default API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Fantasy API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Monospace API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_MonospaceSansSerif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_MonospaceSerif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_ProportionalSansSerif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_ProportionalSerif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_SansSerif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_Serif API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMTextMarkupGenericFontName_SmallCapital API_AVAILABLE(macos(10.9));

CM_EXPORT CFTypeID CMFormatDescriptionGetTypeID(void);
CM_EXPORT Boolean CMFormatDescriptionEqual(CMFormatDescriptionRef desc, CMFormatDescriptionRef otherDesc);
CM_EXPORT CMMediaType CMFormatDescriptionGetMediaType(CMFormatDescriptionRef desc);
CM_EXPORT FourCharCode CMFormatDescriptionGetMediaSubType(CMFormatDescriptionRef desc);
CM_EXPORT CFDictionaryRef CMFormatDescriptionGetExtensions(CMFormatDescriptionRef desc);
CM_EXPORT CFPropertyListRef CMFormatDescriptionGetExtension(CMFormatDescriptionRef desc, CFStringRef extensionKey);

CM_EXPORT OSStatus CMVideoFormatDescriptionCreate(CFAllocatorRef allocator, CMVideoCodecType codecType,
	int32_t width, int32_t height, CFDictionaryRef extensions,
	CF_RETURNS_RETAINED CMVideoFormatDescriptionRef *formatDescriptionOut);
CM_EXPORT OSStatus CMVideoFormatDescriptionCreateForImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	CF_RETURNS_RETAINED CMVideoFormatDescriptionRef *formatDescriptionOut);
CM_EXPORT Boolean CMVideoFormatDescriptionMatchesImageBuffer(CMVideoFormatDescriptionRef desc, CVImageBufferRef imageBuffer);
CM_EXPORT CMVideoDimensions CMVideoFormatDescriptionGetDimensions(CMVideoFormatDescriptionRef videoDesc);
CM_EXPORT CMVideoCodecType CMVideoFormatDescriptionGetCodecType(CMVideoFormatDescriptionRef videoDesc);
CM_EXPORT OSStatus CMVideoFormatDescriptionCreateFromH264ParameterSets(CFAllocatorRef allocator, size_t parameterSetCount,
	const uint8_t *const *parameterSetPointers, const size_t *parameterSetSizes, int NALUnitHeaderLength,
	CF_RETURNS_RETAINED CMFormatDescriptionRef *formatDescriptionOut) API_AVAILABLE(macos(10.9));
CM_EXPORT OSStatus CMVideoFormatDescriptionGetH264ParameterSetAtIndex(CMFormatDescriptionRef videoDesc,
	size_t parameterSetIndex, const uint8_t **parameterSetPointerOut, size_t *parameterSetSizeOut,
	size_t *parameterSetCountOut, int *NALUnitHeaderLengthOut);
CM_EXPORT OSStatus CMVideoFormatDescriptionCreateFromHEVCParameterSets(CFAllocatorRef allocator, size_t parameterSetCount,
	const uint8_t *const *parameterSetPointers, const size_t *parameterSetSizes, int NALUnitHeaderLength,
	CFDictionaryRef extensions, CF_RETURNS_RETAINED CMFormatDescriptionRef *formatDescriptionOut)
	API_AVAILABLE(macos(10.13));
CM_EXPORT OSStatus CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(CMFormatDescriptionRef videoDesc,
	size_t parameterSetIndex, const uint8_t **parameterSetPointerOut, size_t *parameterSetSizeOut,
	size_t *parameterSetCountOut, int *NALUnitHeaderLengthOut) API_AVAILABLE(macos(10.13));

CM_EXPORT OSStatus CMAudioFormatDescriptionCreate(CFAllocatorRef allocator, const AudioStreamBasicDescription *asbd,
	size_t layoutSize, const AudioChannelLayout *layout, size_t magicCookieSize, const void *magicCookie,
	CFDictionaryRef extensions, CF_RETURNS_RETAINED CMAudioFormatDescriptionRef *formatDescriptionOut);
CM_EXPORT const AudioStreamBasicDescription *CMAudioFormatDescriptionGetStreamBasicDescription(
	CMAudioFormatDescriptionRef desc);
CM_EXPORT const AudioChannelLayout *CMAudioFormatDescriptionGetChannelLayout(CMAudioFormatDescriptionRef desc,
	size_t *sizeOut);
CM_EXPORT const void *CMAudioFormatDescriptionGetMagicCookie(CMAudioFormatDescriptionRef desc, size_t *sizeOut);

CF_IMPLICIT_BRIDGING_DISABLED

#endif
