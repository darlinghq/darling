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
