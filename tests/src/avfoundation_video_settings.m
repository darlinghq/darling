// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreMedia
// Copyright (C) 2026 Darling developers
//
// The video output settings constants and AVAssetExportPresetPassthrough are exported NSString constants.
// Apps use them as dictionary keys and values for AVAssetWriterInput settings; a missing export is bound to
// NULL at run time, so a settings dictionary built from them silently loses its keys.
// The test checks that each constant is a non-empty NSString, that the keys of a settings group differ from each
// other, that the codec type constants match the CoreMedia four-character codes (kCMVideoCodecType_H264 and
// kCMVideoCodecType_HEVC are public values), and that the macOS 26.1 (Build 25B78) probed values match.
// Prints OK, or the failures with a non-zero exit status.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;

static void checkGroup(const char *group, NSArray<NSString *> *names, NSArray<NSString *> *values)
{
	for (NSUInteger i = 0; i < values.count; i++) {
		id v = values[i];
		if (![v isKindOfClass:[NSString class]] || [v length] == 0) {
			printf("FAIL: %s %s is nil, not an NSString or empty\n", group, [names[i] UTF8String]);
			g_failures++;
			continue;
		}
		for (NSUInteger j = 0; j < i; j++) {
			if ([values[j] isKindOfClass:[NSString class]] && [v isEqualToString:values[j]]) {
				printf("FAIL: %s %s and %s have the same value '%s'\n", group, [names[i] UTF8String],
					[names[j] UTF8String], [v UTF8String]);
				g_failures++;
			}
		}
	}
}

static void checkValue(const char *name, NSString *actual, NSString *expected)
{
	if (![actual isKindOfClass:[NSString class]] || ![actual isEqualToString:expected]) {
		printf("FAIL: %s is '%s' (expected '%s')\n", name,
			actual ? [[actual description] UTF8String] : "(null)", [expected UTF8String]);
		g_failures++;
	}
}

static NSString *fourCC(FourCharCode code)
{
	char c[5] = { (char)(code >> 24), (char)(code >> 16), (char)(code >> 8), (char)code, 0 };
	return [NSString stringWithUTF8String:c];
}

#define N(x) @#x
#define CHECK_VAL(sym, exp) checkValue(#sym, sym, exp)

int main(void)
{
	@autoreleasepool {
		checkGroup("codec", @[ N(AVVideoCodecTypeH264), N(AVVideoCodecTypeHEVC), N(AVVideoCodecTypeAppleProRes422),
			N(AVVideoCodecTypeAppleProRes4444) ],
			@[ AVVideoCodecTypeH264, AVVideoCodecTypeHEVC, AVVideoCodecTypeAppleProRes422, AVVideoCodecTypeAppleProRes4444 ]);
		checkGroup("key", @[ N(AVVideoProfileLevelKey), N(AVVideoAllowFrameReorderingKey), N(AVVideoColorPropertiesKey),
			N(AVVideoPixelAspectRatioKey), N(AVVideoCleanApertureKey), N(AVVideoCodecKey), N(AVVideoWidthKey),
			N(AVVideoHeightKey), N(AVVideoCompressionPropertiesKey), N(AVVideoAverageBitRateKey) ],
			@[ AVVideoProfileLevelKey, AVVideoAllowFrameReorderingKey, AVVideoColorPropertiesKey,
			AVVideoPixelAspectRatioKey, AVVideoCleanApertureKey, AVVideoCodecKey, AVVideoWidthKey, AVVideoHeightKey,
			AVVideoCompressionPropertiesKey, AVVideoAverageBitRateKey ]);
		checkGroup("color key", @[ N(AVVideoColorPrimariesKey), N(AVVideoTransferFunctionKey), N(AVVideoYCbCrMatrixKey) ],
			@[ AVVideoColorPrimariesKey, AVVideoTransferFunctionKey, AVVideoYCbCrMatrixKey ]);
		checkGroup("primaries", @[ N(AVVideoColorPrimaries_ITU_R_709_2), N(AVVideoColorPrimaries_EBU_3213),
			N(AVVideoColorPrimaries_SMPTE_C), N(AVVideoColorPrimaries_P3_D65), N(AVVideoColorPrimaries_ITU_R_2020) ],
			@[ AVVideoColorPrimaries_ITU_R_709_2, AVVideoColorPrimaries_EBU_3213, AVVideoColorPrimaries_SMPTE_C,
			AVVideoColorPrimaries_P3_D65, AVVideoColorPrimaries_ITU_R_2020 ]);
		checkGroup("transfer", @[ N(AVVideoTransferFunction_ITU_R_709_2), N(AVVideoTransferFunction_SMPTE_240M_1995),
			N(AVVideoTransferFunction_SMPTE_ST_2084_PQ), N(AVVideoTransferFunction_ITU_R_2100_HLG) ],
			@[ AVVideoTransferFunction_ITU_R_709_2, AVVideoTransferFunction_SMPTE_240M_1995,
			AVVideoTransferFunction_SMPTE_ST_2084_PQ, AVVideoTransferFunction_ITU_R_2100_HLG ]);
		checkGroup("matrix", @[ N(AVVideoYCbCrMatrix_ITU_R_709_2), N(AVVideoYCbCrMatrix_ITU_R_601_4),
			N(AVVideoYCbCrMatrix_SMPTE_240M_1995), N(AVVideoYCbCrMatrix_ITU_R_2020) ],
			@[ AVVideoYCbCrMatrix_ITU_R_709_2, AVVideoYCbCrMatrix_ITU_R_601_4, AVVideoYCbCrMatrix_SMPTE_240M_1995,
			AVVideoYCbCrMatrix_ITU_R_2020 ]);
		checkGroup("aspect", @[ N(AVVideoPixelAspectRatioHorizontalSpacingKey), N(AVVideoPixelAspectRatioVerticalSpacingKey) ],
			@[ AVVideoPixelAspectRatioHorizontalSpacingKey, AVVideoPixelAspectRatioVerticalSpacingKey ]);
		checkGroup("aperture", @[ N(AVVideoCleanApertureWidthKey), N(AVVideoCleanApertureHeightKey),
			N(AVVideoCleanApertureHorizontalOffsetKey), N(AVVideoCleanApertureVerticalOffsetKey) ],
			@[ AVVideoCleanApertureWidthKey, AVVideoCleanApertureHeightKey, AVVideoCleanApertureHorizontalOffsetKey,
			AVVideoCleanApertureVerticalOffsetKey ]);
		checkGroup("preset", @[ N(AVAssetExportPresetPassthrough), N(AVAssetExportPresetHighestQuality),
			N(AVAssetExportPresetMediumQuality), N(AVAssetExportPresetLowQuality), N(AVAssetExportPresetAppleM4A) ],
			@[ AVAssetExportPresetPassthrough, AVAssetExportPresetHighestQuality, AVAssetExportPresetMediumQuality,
			AVAssetExportPresetLowQuality, AVAssetExportPresetAppleM4A ]);
		checkGroup("profile", @[ N(AVVideoProfileLevelH264HighAutoLevel), N(AVVideoProfileLevelKey) ],
			@[ AVVideoProfileLevelH264HighAutoLevel, AVVideoProfileLevelKey ]);

		// Exact string values observed on macOS 26.1 (Build 25B78).
		CHECK_VAL(AVAssetExportPresetPassthrough, @"AVAssetExportPresetPassthrough");
		CHECK_VAL(AVVideoAllowFrameReorderingKey, @"AllowFrameReordering");
		CHECK_VAL(AVVideoExpectedSourceFrameRateKey, @"ExpectedFrameRate");
		CHECK_VAL(AVVideoCleanApertureKey, @"AVVideoCleanApertureKey");
		CHECK_VAL(AVVideoCleanApertureWidthKey, @"AVVideoCleanApertureWidthKey");
		CHECK_VAL(AVVideoCleanApertureHeightKey, @"AVVideoCleanApertureHeightKey");
		CHECK_VAL(AVVideoCleanApertureHorizontalOffsetKey, @"AVVideoCleanApertureHorizontalOffsetKey");
		CHECK_VAL(AVVideoCleanApertureVerticalOffsetKey, @"AVVideoCleanApertureVerticalOffsetKey");
		CHECK_VAL(AVVideoCodecTypeAppleProRes422, @"apcn");
		CHECK_VAL(AVVideoCodecTypeAppleProRes4444, @"ap4h");
		CHECK_VAL(AVVideoCodecTypeH264, fourCC(kCMVideoCodecType_H264));
		CHECK_VAL(AVVideoCodecTypeHEVC, fourCC(kCMVideoCodecType_HEVC));
		CHECK_VAL(AVVideoColorPropertiesKey, @"AVVideoColorPropertiesKey");
		CHECK_VAL(AVVideoColorPrimariesKey, @"ColorPrimaries");
		CHECK_VAL(AVVideoColorPrimaries_EBU_3213, @"EBU_3213");
		CHECK_VAL(AVVideoColorPrimaries_ITU_R_2020, @"ITU_R_2020");
		CHECK_VAL(AVVideoColorPrimaries_ITU_R_709_2, @"ITU_R_709_2");
		CHECK_VAL(AVVideoColorPrimaries_P3_D65, @"P3_D65");
		CHECK_VAL(AVVideoColorPrimaries_SMPTE_C, @"SMPTE_C");
		CHECK_VAL(AVVideoPixelAspectRatioKey, @"AVVideoPixelAspectRatioKey");
		CHECK_VAL(AVVideoPixelAspectRatioHorizontalSpacingKey, @"AVVideoPixelAspectRatioHorizontalSpacingKey");
		CHECK_VAL(AVVideoPixelAspectRatioVerticalSpacingKey, @"AVVideoPixelAspectRatioVerticalSpacingKey");
		CHECK_VAL(AVVideoProfileLevelKey, @"ProfileLevel");
		CHECK_VAL(AVVideoProfileLevelH264HighAutoLevel, @"H264_High_AutoLevel");
		CHECK_VAL(AVVideoTransferFunctionKey, @"TransferFunction");
		CHECK_VAL(AVVideoTransferFunction_ITU_R_2100_HLG, @"ITU_R_2100_HLG");
		CHECK_VAL(AVVideoTransferFunction_ITU_R_709_2, @"ITU_R_709_2");
		CHECK_VAL(AVVideoTransferFunction_SMPTE_240M_1995, @"SMPTE_240M_1995");
		CHECK_VAL(AVVideoTransferFunction_SMPTE_ST_2084_PQ, @"SMPTE_ST_2084_PQ");
		CHECK_VAL(AVVideoYCbCrMatrixKey, @"YCbCrMatrix");
		CHECK_VAL(AVVideoYCbCrMatrix_ITU_R_2020, @"ITU_R_2020");
		CHECK_VAL(AVVideoYCbCrMatrix_ITU_R_601_4, @"ITU_R_601_4");
		CHECK_VAL(AVVideoYCbCrMatrix_ITU_R_709_2, @"ITU_R_709_2");
		CHECK_VAL(AVVideoYCbCrMatrix_SMPTE_240M_1995, @"SMPTE_240M_1995");
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
