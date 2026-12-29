// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVAssetExportPresetAppleM4A, AVAssetExportPresetAppleM4V720pHD and AVMetadataKeySpaceCommon are exported NSString constants. The
// documentation gives no string values, so this test pins the values macOS 26.7.3 and 10.14.4
// report (black-box observation: the preset's symbol name and the four-character code "comn"),
// and checks that each constant is a non-empty NSString that differs from its documented siblings
// (the other export presets; the metadata keys, since a key space string equal to a key would be a
// mistake).
// Prints OK, or the failures with a non-zero exit status.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;

static void checkConstant(const char *name, NSString *value, NSArray<NSString *> *siblings)
{
	if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
		printf("FAIL: %s is nil, not an NSString or empty\n", name);
		g_failures++;
		return;
	}
	for (NSString *sibling in siblings) {
		if ([value isEqualToString:sibling]) {
			printf("FAIL: %s has the same value as a sibling constant (%s)\n", name, [sibling UTF8String]);
			g_failures++;
		}
	}
}

int main(void)
{
	@autoreleasepool {
		checkConstant("AVAssetExportPresetAppleM4A", AVAssetExportPresetAppleM4A, @[
			AVAssetExportPresetHighestQuality,
			AVAssetExportPresetMediumQuality,
			AVAssetExportPresetLowQuality,
		]);
		checkConstant("AVAssetExportPresetAppleM4V720pHD", AVAssetExportPresetAppleM4V720pHD, @[
			AVAssetExportPresetHighestQuality,
			AVAssetExportPresetMediumQuality,
			AVAssetExportPresetLowQuality,
			AVAssetExportPresetAppleM4A,
		]);
		checkConstant("AVMetadataKeySpaceCommon", AVMetadataKeySpaceCommon, @[
			AVMetadataCommonKeyAlbumName,
			AVMetadataCommonKeyArtist,
			AVMetadataCommonKeyArtwork,
			AVMetadataCommonKeyDescription,
			AVMetadataCommonKeyTitle,
			AVMetadataID3MetadataKeyUserURL,
		]);
		if (![AVAssetExportPresetAppleM4A isEqualToString:@"AVAssetExportPresetAppleM4A"]) {
			printf("FAIL: AVAssetExportPresetAppleM4A is '%s'\n", [AVAssetExportPresetAppleM4A UTF8String]);
			g_failures++;
		}
		if (![AVAssetExportPresetAppleM4V720pHD isEqualToString:@"AVAssetExportPresetAppleM4V720pHD"]) {
			printf("FAIL: AVAssetExportPresetAppleM4V720pHD is '%s'\n", [AVAssetExportPresetAppleM4V720pHD UTF8String]);
			g_failures++;
		}
		if (![AVMetadataKeySpaceCommon isEqualToString:@"comn"]) {
			printf("FAIL: AVMetadataKeySpaceCommon is '%s', expected 'comn'\n", [AVMetadataKeySpaceCommon UTF8String]);
			g_failures++;
		}
		if (![AVMetadataKeySpaceQuickTimeUserData isEqualToString:@"udta"] ||
		    ![AVMetadataQuickTimeUserDataKeyTaggedCharacteristic isEqualToString:@"tagc"]) {
			printf("FAIL: QuickTime user data metadata namespace or tagged characteristic key\n");
			g_failures++;
		}
		if (![AVMetadataKeySpaceISOUserData isEqualToString:@"uiso"] ||
		    ![AVMetadataFormatISOUserData isEqualToString:@"org.mp4ra"]) {
			printf("FAIL: ISO user data metadata key space or format\n");
			g_failures++;
		}

		struct {
			const char *name;
			AVFileType value;
			NSString *expected;
		} const fileTypes[] = {
			{ "AVFileTypeQuickTimeMovie", AVFileTypeQuickTimeMovie, @"com.apple.quicktime-movie" },
			{ "AVFileTypeQuickTimeAudio", AVFileTypeQuickTimeAudio, @"com.apple.quicktime-audio" },
			{ "AVFileTypeMPEG4", AVFileTypeMPEG4, @"public.mpeg-4" },
			{ "AVFileTypeAppleM4V", AVFileTypeAppleM4V, @"com.apple.m4v-video" },
			{ "AVFileTypeAppleM4A", AVFileTypeAppleM4A, @"com.apple.m4a-audio" },
			{ "AVFileType3GPP", AVFileType3GPP, @"public.3gpp" },
			{ "AVFileType3GPP2", AVFileType3GPP2, @"public.3gpp2" },
			{ "AVFileTypeCoreAudioFormat", AVFileTypeCoreAudioFormat, @"com.apple.coreaudio-format" },
			{ "AVFileTypeWAVE", AVFileTypeWAVE, @"com.microsoft.waveform-audio" },
			{ "AVFileTypeAIFF", AVFileTypeAIFF, @"public.aiff-audio" },
			{ "AVFileTypeAIFC", AVFileTypeAIFC, @"public.aifc-audio" },
			{ "AVFileTypeAMR", AVFileTypeAMR, @"org.3gpp.adaptive-multi-rate-audio" },
			{ "AVFileTypeMPEGLayer3", AVFileTypeMPEGLayer3, @"public.mp3" },
			{ "AVFileTypeSunAU", AVFileTypeSunAU, @"public.au-audio" },
			{ "AVFileTypeAC3", AVFileTypeAC3, @"public.ac3-audio" },
			{ "AVFileTypeEnhancedAC3", AVFileTypeEnhancedAC3, @"public.enhanced-ac3-audio" },
			{ "AVFileTypeJPEG", AVFileTypeJPEG, @"public.jpeg" },
			{ "AVFileTypeDNG", AVFileTypeDNG, @"com.adobe.raw-image" },
			{ "AVFileTypeHEIC", AVFileTypeHEIC, @"public.heic" },
			{ "AVFileTypeAVCI", AVFileTypeAVCI, @"public.avci" },
			{ "AVFileTypeHEIF", AVFileTypeHEIF, @"public.heif" },
			{ "AVFileTypeTIFF", AVFileTypeTIFF, @"public.tiff" },
			{ "AVFileTypeAppleiTT", AVFileTypeAppleiTT, @"com.apple.itunes-timed-text" },
			{ "AVFileTypeSCC", AVFileTypeSCC, @"com.scenarist.closed-caption" },
			{ "AVFileTypeAHAP", AVFileTypeAHAP, @"public.haptics-content" },
			{ "AVFileTypeDICOM", AVFileTypeDICOM, @"org.nema.dicom" },
		};
		size_t fileTypeCount = sizeof(fileTypes) / sizeof(fileTypes[0]);
		for (size_t i = 0; i < fileTypeCount; i++) {
			NSString *val = fileTypes[i].value;
			if (val == nil || ![val isKindOfClass:[NSString class]] || [val length] == 0) {
				printf("FAIL: %s is nil, not an NSString or empty\n", fileTypes[i].name);
				g_failures++;
				continue;
			}
			if (![val isEqualToString:fileTypes[i].expected]) {
				printf("FAIL: %s is '%s', expected '%s'\n",
				       fileTypes[i].name, [val UTF8String], [fileTypes[i].expected UTF8String]);
				g_failures++;
			}
			for (size_t j = i + 1; j < fileTypeCount; j++) {
				if (fileTypes[j].value != nil && [val isEqualToString:fileTypes[j].value]) {
					printf("FAIL: %s and %s share value '%s'\n",
					       fileTypes[i].name, fileTypes[j].name, [val UTF8String]);
					g_failures++;
				}
			}
		}
	}
	if (![AVPlayerItemFailedToPlayToEndTimeErrorKey isEqualToString:@"AVPlayerItemFailedToPlayToEndTimeErrorKey"]) {
		printf("FAIL: AVPlayerItemFailedToPlayToEndTimeErrorKey\n");
		g_failures++;
	}
	if (![AVRouteDetectorMultipleRoutesDetectedDidChangeNotification isEqualToString:@"AVRouteDetectorMultipleRoutesDetectedDidChangeNotification"]) {
		printf("FAIL: AVRouteDetectorMultipleRoutesDetectedDidChangeNotification\n");
		g_failures++;
	}
	if (![AVMetadataCommonKeyIdentifier isEqualToString:@"identifier"]) {
		printf("FAIL: AVMetadataCommonKeyIdentifier\n");
		g_failures++;
	}
	if (![AVPlayerEligibleForHDRPlaybackDidChangeNotification isEqualToString:@"AVPlayerEligibleForHDRPlaybackDidChangeNotification"]) {
		printf("FAIL: AVPlayerEligibleForHDRPlaybackDidChangeNotification\n");
		g_failures++;
	}
	if (![AVPlayerItemMediaSelectionDidChangeNotification isEqualToString:@"AVPlayerItemMediaSelectionDidChangeNotification"]) {
		printf("FAIL: AVPlayerItemMediaSelectionDidChangeNotification\n");
		g_failures++;
	}
	if (![AVPlayerItemNewAccessLogEntryNotification isEqualToString:@"AVPlayerItemNewAccessLogEntry"]) {
		printf("FAIL: AVPlayerItemNewAccessLogEntryNotification\n");
		g_failures++;
	}
	if (![AVPlayerItemNewErrorLogEntryNotification isEqualToString:@"AVPlayerItemNewErrorLogEntry"]) {
		printf("FAIL: AVPlayerItemNewErrorLogEntryNotification\n");
		g_failures++;
	}
	// macOS 26.7.3, black-box observation
	if (![AVCaptureSessionInterruptionReasonKey isEqualToString:@"AVCaptureSessionInterruptionReasonKey"]) {
		printf("FAIL: AVCaptureSessionInterruptionReasonKey\n");
		g_failures++;
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
