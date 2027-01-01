// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVFoundation string constants: the strings are the ones Apple's library holds
// (macOS 26.6.2, 25G83, read with dlsym inside Darling).
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(AVFileTypeProfileMPEG4AppleHLS, @"MPEG4AppleHLS")},
	{ROW(AVFileTypeProfileMPEG4CMAFCompliant, @"MPEG4CMAFCompliant")},
	{ROW(AVMediaCharacteristicCarriesVideoStereoMetadata, @"com.apple.quicktime.video.stereo-metadata")},
	{ROW(AVMediaCharacteristicContainsAlphaChannel, @"public.contains-alpha-channel")},
	{ROW(AVMediaCharacteristicContainsHDRVideo, @"public.contains-hdr-video")},
	{ROW(AVMediaCharacteristicContainsOnlyForcedSubtitles, @"public.subtitles.forced-only")},
	{ROW(AVMediaCharacteristicContainsStereoMultiviewVideo, @"public.contains-stereo-multiview-video")},
	{ROW(AVMediaCharacteristicDescribesMusicAndSoundForAccessibility, @"public.accessibility.describes-music-and-sound")},
	{ROW(AVMediaCharacteristicDescribesVideoForAccessibility, @"public.accessibility.describes-video")},
	{ROW(AVMediaCharacteristicDubbedTranslation, @"public.translation.dubbed")},
	{ROW(AVMediaCharacteristicEasyToRead, @"public.easy-to-read")},
	{ROW(AVMediaCharacteristicEnhancesSpeechIntelligibility, @"public.accessibility.enhances-speech-intelligibility")},
	{ROW(AVMediaCharacteristicFrameBased, @"AVMediaCharacteristicFrameBased")},
	{ROW(AVMediaCharacteristicIndicatesHorizontalFieldOfView, @"public.indicates-horizontal-field-of-view")},
	{ROW(AVMediaCharacteristicIndicatesNonRectilinearProjection, @"public.indicates-non-rectilinear-projection")},
	{ROW(AVMediaCharacteristicIsAuxiliaryContent, @"public.auxiliary-content")},
	{ROW(AVMediaCharacteristicIsMainProgramContent, @"public.main-program-content")},
	{ROW(AVMediaCharacteristicIsOriginalContent, @"public.original-content")},
	{ROW(AVMediaCharacteristicLanguageTranslation, @"public.translation")},
	{ROW(AVMediaCharacteristicLegible, @"AVMediaCharacteristicLegible")},
	{ROW(AVMediaCharacteristicMachineGenerated, @"public.machine-generated")},
	{ROW(AVMediaCharacteristicTactileMinimal, @"public.haptics.minimal")},
	{ROW(AVMediaCharacteristicTranscribesSpokenDialogForAccessibility, @"public.accessibility.transcribes-spoken-dialog")},
	{ROW(AVMediaCharacteristicUsesWideGamutColorSpace, @"public.uses-wide-gamut-color-space")},
	{ROW(AVMediaCharacteristicVoiceOverTranslation, @"public.translation.voice-over")},
	{ROW(AVMediaTypeAuxiliaryPicture, @"auxv")},
	{ROW(AVMediaTypeClosedCaption, @"clcp")},
	{ROW(AVMediaTypeDepthData, @"dpth")},
	{ROW(AVMediaTypeHaptic, @"hapt")},
	{ROW(AVMediaTypeSubtitle, @"sbtl")},
	{ROW(AVMediaTypeText, @"text")},
	{ROW(AVSemanticSegmentationMatteTypeGlasses, @"AVSemanticSegmentationMatteTypeGlasses")},
	{ROW(AVSemanticSegmentationMatteTypeHair, @"AVSemanticSegmentationMatteTypeHair")},
	{ROW(AVSemanticSegmentationMatteTypeSkin, @"AVSemanticSegmentationMatteTypeSkin")},
	{ROW(AVSemanticSegmentationMatteTypeTeeth, @"AVSemanticSegmentationMatteTypeTeeth")},
	{ROW(AVVideoAllowWideColorKey, @"AVVideoAllowWideColorKey")},
	{ROW(AVVideoApertureModeCleanAperture, @"CleanAperture")},
	{ROW(AVVideoApertureModeEncodedPixels, @"EncodedPixels")},
	{ROW(AVVideoApertureModeProductionAperture, @"ProductionAperture")},
	{ROW(AVVideoAppleProRAWBitDepthKey, @"AppleProRAWBitDepthKey")},
	{ROW(AVVideoAverageNonDroppableFrameRateKey, @"AverageNonDroppableFrameRate")},
	{ROW(AVVideoCodecTypeAppleProRes4444XQ, @"ap4x")},
	{ROW(AVVideoCodecTypeAppleProResRAW, @"aprn")},
	{ROW(AVVideoCodecTypeAppleProResRAWHQ, @"aprh")},
	{ROW(AVVideoCodecTypeHEVCWithAlpha, @"muxa")},
	{ROW(AVVideoCodecTypeJPEGXL, @"jxlc")},
	{ROW(AVVideoCompositionPerFrameHDRDisplayMetadataPolicyGenerate, @"PerFrameHDRDisplayMetadataPolicy_Generate")},
	{ROW(AVVideoCompositionPerFrameHDRDisplayMetadataPolicyPropagate, @"PerFrameHDRDisplayMetadataPolicy_Propagate")},
	{ROW(AVVideoDecompressionPropertiesKey, @"AVVideoDecompressionPropertiesKey")},
	{ROW(AVVideoEncoderSpecificationKey, @"AVVideoEncoderSpecificationKey")},
	{ROW(AVVideoH264EntropyModeCABAC, @"CABAC")},
	{ROW(AVVideoH264EntropyModeCAVLC, @"CAVLC")},
	{ROW(AVVideoH264EntropyModeKey, @"H264EntropyMode")},
	{ROW(AVVideoMaxKeyFrameIntervalDurationKey, @"MaxKeyFrameIntervalDuration")},
	{ROW(AVVideoProfileLevelH264Baseline30, @"H264_Baseline_3_0")},
	{ROW(AVVideoProfileLevelH264Baseline31, @"H264_Baseline_3_1")},
	{ROW(AVVideoProfileLevelH264Baseline41, @"H264_Baseline_4_1")},
	{ROW(AVVideoProfileLevelH264BaselineAutoLevel, @"H264_Baseline_AutoLevel")},
	{ROW(AVVideoProfileLevelH264High40, @"H264_High_4_0")},
	{ROW(AVVideoProfileLevelH264High41, @"H264_High_4_1")},
	{ROW(AVVideoProfileLevelH264Main30, @"H264_Main_3_0")},
	{ROW(AVVideoProfileLevelH264Main31, @"H264_Main_3_1")},
	{ROW(AVVideoProfileLevelH264Main32, @"H264_Main_3_2")},
	{ROW(AVVideoProfileLevelH264Main41, @"H264_Main_4_1")},
	{ROW(AVVideoProfileLevelH264MainAutoLevel, @"H264_Main_AutoLevel")},
	{ROW(AVVideoQualityKey, @"Quality")},
	{ROW(AVVideoRangeHLG, @"AVVideoRangeHLG")},
	{ROW(AVVideoRangePQ, @"AVVideoRangePQ")},
	{ROW(AVVideoRangeSDR, @"AVVideoRangeSDR")},
	{ROW(AVVideoScalingModeFit, @"AVVideoScalingModeFit")},
	{ROW(AVVideoScalingModeResize, @"AVVideoScalingModeResize")},
	{ROW(AVVideoScalingModeResizeAspect, @"AVVideoScalingModeResizeAspect")},
	{ROW(AVAssetExportPreset1280x720, @"AVAssetExportPreset1280x720")},
	{ROW(AVAssetExportPreset1920x1080, @"AVAssetExportPreset1920x1080")},
	{ROW(AVAssetExportPreset3840x2160, @"AVAssetExportPreset3840x2160")},
	{ROW(AVAssetExportPreset640x480, @"AVAssetExportPreset640x480")},
	{ROW(AVAssetExportPreset960x540, @"AVAssetExportPreset960x540")},
	{ROW(AVAssetExportPresetAppleM4V1080pHD, @"AVAssetExportPresetAppleM4V1080pHD")},
	{ROW(AVAssetExportPresetAppleM4V480pSD, @"AVAssetExportPresetAppleM4V480pSD")},
	{ROW(AVAssetExportPresetAppleM4VAppleTV, @"AVAssetExportPresetAppleM4VAppleTV")},
	{ROW(AVAssetExportPresetAppleM4VCellular, @"AVAssetExportPresetAppleM4VCellular")},
	{ROW(AVAssetExportPresetAppleM4VWiFi, @"AVAssetExportPresetAppleM4VWiFi")},
	{ROW(AVAssetExportPresetAppleM4ViPod, @"AVAssetExportPresetAppleM4ViPod")},
	{ROW(AVAssetExportPresetAppleProRes422LPCM, @"AVAssetExportPresetAppleProRes422LPCM")},
	{ROW(AVAssetExportPresetAppleProRes4444LPCM, @"AVAssetExportPresetAppleProRes4444LPCM")},
	{ROW(AVAssetExportPresetHEVC1920x1080, @"AVAssetExportPresetHEVC1920x1080")},
	{ROW(AVAssetExportPresetHEVC1920x1080WithAlpha, @"AVAssetExportPresetHEVC1920x1080WithAlpha")},
	{ROW(AVAssetExportPresetHEVC3840x2160, @"AVAssetExportPresetHEVC3840x2160")},
	{ROW(AVAssetExportPresetHEVC3840x2160WithAlpha, @"AVAssetExportPresetHEVC3840x2160WithAlpha")},
	{ROW(AVAssetExportPresetHEVC4320x2160, @"AVAssetExportPresetHEVC4320x2160")},
	{ROW(AVAssetExportPresetHEVC7680x4320, @"AVAssetExportPresetHEVC7680x4320")},
	{ROW(AVAssetExportPresetHEVCHighestQuality, @"AVAssetExportPresetHEVCHighestQuality")},
	{ROW(AVAssetExportPresetHEVCHighestQualityWithAlpha, @"AVAssetExportPresetHEVCHighestQualityWithAlpha")},
	{ROW(AVAssetExportPresetMVHEVC1440x1440, @"AVAssetExportPresetMVHEVC1440x1440")},
	{ROW(AVAssetExportPresetMVHEVC4320x4320, @"AVAssetExportPresetMVHEVC4320x4320")},
	{ROW(AVAssetExportPresetMVHEVC7680x7680, @"AVAssetExportPresetMVHEVC7680x7680")},
	{ROW(AVAssetExportPresetMVHEVC960x960, @"AVAssetExportPresetMVHEVC960x960")},
	{ROW(AVOutputSettingsPreset1280x720, @"AVOutputSettingsPreset1280x720")},
	{ROW(AVOutputSettingsPreset1920x1080, @"AVOutputSettingsPreset1920x1080")},
	{ROW(AVOutputSettingsPreset3840x2160, @"AVOutputSettingsPreset3840x2160")},
	{ROW(AVOutputSettingsPreset640x480, @"AVOutputSettingsPreset640x480")},
	{ROW(AVOutputSettingsPreset960x540, @"AVOutputSettingsPreset960x540")},
	{ROW(AVOutputSettingsPresetHEVC1920x1080, @"AVOutputSettingsPresetHEVC1920x1080")},
	{ROW(AVOutputSettingsPresetHEVC1920x1080WithAlpha, @"AVOutputSettingsPresetHEVC1920x1080WithAlpha")},
	{ROW(AVOutputSettingsPresetHEVC3840x2160, @"AVOutputSettingsPresetHEVC3840x2160")},
	{ROW(AVOutputSettingsPresetHEVC3840x2160WithAlpha, @"AVOutputSettingsPresetHEVC3840x2160WithAlpha")},
	{ROW(AVOutputSettingsPresetHEVC4320x2160, @"AVOutputSettingsPresetHEVC4320x2160")},
	{ROW(AVOutputSettingsPresetHEVC7680x4320, @"AVOutputSettingsPresetHEVC7680x4320")},
	{ROW(AVOutputSettingsPresetMVHEVC1440x1440, @"AVOutputSettingsPresetMVHEVC1440x1440")},
	{ROW(AVOutputSettingsPresetMVHEVC4320x4320, @"AVOutputSettingsPresetMVHEVC4320x4320")},
	{ROW(AVOutputSettingsPresetMVHEVC7680x7680, @"AVOutputSettingsPresetMVHEVC7680x7680")},
	{ROW(AVOutputSettingsPresetMVHEVC960x960, @"AVOutputSettingsPresetMVHEVC960x960")},
	{ROW(AVAssetImageGeneratorDynamicRangePolicyForceSDR, @"ForceSDR")},
	{ROW(AVAssetWriterInputMediaDataLocationBeforeMainMediaDataNotInterleaved, @"AVAssetWriterInputMediaDataLocationBeforeMainMediaDataNotInterleaved")},
	{ROW(AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData, @"AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData")},
	{ROW(AVAssetWriterInputMediaDataLocationSparselyInterleavedWithMainMediaData, @"AVAssetWriterInputMediaDataLocationSparselyInterleavedWithMainMediaData")},
	{ROW(AVCaptionConversionAdjustmentTypeTimeRange, @"AVCaptionConversionAdjustmentTypeTimeRange")},
	{ROW(AVCaptionConversionWarningTypeExcessMediaData, @"AVCaptionConversionWarningTypeExcessMediaData")},
	{ROW(AVCaptionMediaSubTypeKey, @"AVCaptionMediaSubTypeKey")},
	{ROW(AVCaptionMediaTypeKey, @"AVCaptionMediaTypeKey")},
	{ROW(AVCaptionTimeCodeFrameDurationKey, @"AVCaptionTimeCodeFrameDurationKey")},
	{ROW(AVCaptionUseDropFrameTimeCodeKey, @"AVCaptionUseDropFrameTimeCodeKey")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
