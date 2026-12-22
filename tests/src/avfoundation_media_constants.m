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
