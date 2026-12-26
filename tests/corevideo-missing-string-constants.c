// CFLAGS: -framework CoreFoundation -framework CoreVideo
// Copyright (C) 2026 Lubos Dolezel
//
// Regression test: CoreVideo exports string constants that the public SDK headers declare and that
// Xcode-era clients import. Without them the executable does not link or load (missing symbol).
// Expected values were observed at runtime by printing each constant on macOS's own CoreVideo in a test guest.
// Build as a Darwin executable linked against CoreFoundation and CoreVideo, then run inside Darling.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;

extern const CFStringRef kCVBufferMovieTimeKey;
extern const CFStringRef kCVBufferNonPropagatedAttachmentsKey;
extern const CFStringRef kCVBufferTimeScaleKey;
extern const CFStringRef kCVBufferTimeValueKey;
extern const CFStringRef kCVImageBufferAlphaChannelIsOpaque;
extern const CFStringRef kCVImageBufferAlphaChannelModeKey;
extern const CFStringRef kCVImageBufferAlphaChannelMode_PremultipliedAlpha;
extern const CFStringRef kCVImageBufferAlphaChannelMode_StraightAlpha;
extern const CFStringRef kCVImageBufferChromaSubsamplingKey;
extern const CFStringRef kCVImageBufferChromaSubsampling_420;
extern const CFStringRef kCVImageBufferChromaSubsampling_422;
extern const CFStringRef kCVImageBufferFieldCountKey;
extern const CFStringRef kCVImageBufferFieldDetailKey;
extern const CFStringRef kCVImageBufferFieldDetailSpatialFirstLineEarly;
extern const CFStringRef kCVImageBufferFieldDetailSpatialFirstLineLate;
extern const CFStringRef kCVImageBufferFieldDetailTemporalBottomFirst;
extern const CFStringRef kCVImageBufferFieldDetailTemporalTopFirst;
extern const CFStringRef kCVImageBufferICCProfileKey;
extern const CFStringRef kCVImageBufferLogTransferFunctionKey;
extern const CFStringRef kCVImageBufferPreferredCleanApertureKey;
extern const CFStringRef kCVImageBufferRegionOfInterestKey;
extern const CFStringRef kCVImageBufferYCbCrMatrix_DCI_P3;
extern const CFStringRef kCVImageBufferYCbCrMatrix_P3_D65;
extern const CFStringRef kCVPixelBufferExtendedPixelsLeftKey;
extern const CFStringRef kCVPixelBufferExtendedPixelsTopKey;
extern const CFStringRef kCVPixelBufferIOSurfaceCoreAnimationCompatibilityKey;
extern const CFStringRef kCVPixelBufferIOSurfacePurgeableKey;
extern const CFStringRef kCVPixelBufferMemoryAllocatorKey;
extern const CFStringRef kCVPixelBufferProResRAWKey_BlackLevel;
extern const CFStringRef kCVPixelBufferProResRAWKey_ColorMatrix;
extern const CFStringRef kCVPixelBufferProResRAWKey_GainFactor;
extern const CFStringRef kCVPixelBufferProResRAWKey_MetadataExtension;
extern const CFStringRef kCVPixelBufferProResRAWKey_RecommendedCrop;
extern const CFStringRef kCVPixelBufferProResRAWKey_SenselSitingOffsets;
extern const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceBlueFactor;
extern const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceCCT;
extern const CFStringRef kCVPixelBufferProResRAWKey_WhiteBalanceRedFactor;
extern const CFStringRef kCVPixelBufferProResRAWKey_WhiteLevel;
extern const CFStringRef kCVPixelBufferVersatileBayerKey_BayerPattern;
extern const CFStringRef kCVPixelFormatBitsPerBlock;
extern const CFStringRef kCVPixelFormatBitsPerComponent;
extern const CFStringRef kCVPixelFormatBlackBlock;
extern const CFStringRef kCVPixelFormatBlockHeight;
extern const CFStringRef kCVPixelFormatBlockHorizontalAlignment;
extern const CFStringRef kCVPixelFormatBlockVerticalAlignment;
extern const CFStringRef kCVPixelFormatBlockWidth;
extern const CFStringRef kCVPixelFormatCGBitmapContextCompatibility;
extern const CFStringRef kCVPixelFormatCGBitmapInfo;
extern const CFStringRef kCVPixelFormatCGImageCompatibility;
extern const CFStringRef kCVPixelFormatCodecType;
extern const CFStringRef kCVPixelFormatConstant;
extern const CFStringRef kCVPixelFormatContainsAlpha;
extern const CFStringRef kCVPixelFormatContainsGrayscale;
extern const CFStringRef kCVPixelFormatContainsRGB;
extern const CFStringRef kCVPixelFormatContainsSenselArray;
extern const CFStringRef kCVPixelFormatContainsYCbCr;
extern const CFStringRef kCVPixelFormatFillExtendedPixelsCallback;
extern const CFStringRef kCVPixelFormatFourCC;
extern const CFStringRef kCVPixelFormatHorizontalSubsampling;
extern const CFStringRef kCVPixelFormatName;
extern const CFStringRef kCVPixelFormatOpenGLCompatibility;
extern const CFStringRef kCVPixelFormatOpenGLESCompatibility;
extern const CFStringRef kCVPixelFormatOpenGLFormat;
extern const CFStringRef kCVPixelFormatOpenGLInternalFormat;
extern const CFStringRef kCVPixelFormatOpenGLType;
extern const CFStringRef kCVPixelFormatPlanes;
extern const CFStringRef kCVPixelFormatQDCompatibility;
extern const CFStringRef kCVPixelFormatVerticalSubsampling;

static void checkValue(const char *name, CFStringRef actual, const char *expected)
{
	char buf[256];
	if (actual == NULL || !CFStringGetCString(actual, buf, sizeof(buf), kCFStringEncodingUTF8) || strcmp(buf, expected) != 0) {
		printf("FAIL %s\n", name);
		failures++;
	}
}

int main(void)
{
	checkValue("kCVBufferMovieTimeKey", kCVBufferMovieTimeKey, "QTMovieTime");
	checkValue("kCVBufferNonPropagatedAttachmentsKey", kCVBufferNonPropagatedAttachmentsKey, "NonPropagatedAttachments");
	checkValue("kCVBufferTimeScaleKey", kCVBufferTimeScaleKey, "TimeScale");
	checkValue("kCVBufferTimeValueKey", kCVBufferTimeValueKey, "TimeValue");
	checkValue("kCVImageBufferAlphaChannelIsOpaque", kCVImageBufferAlphaChannelIsOpaque, "AlphaChannelIsOpaque");
	checkValue("kCVImageBufferAlphaChannelModeKey", kCVImageBufferAlphaChannelModeKey, "AlphaChannelMode");
	checkValue("kCVImageBufferAlphaChannelMode_PremultipliedAlpha", kCVImageBufferAlphaChannelMode_PremultipliedAlpha, "PremultipliedAlpha");
	checkValue("kCVImageBufferAlphaChannelMode_StraightAlpha", kCVImageBufferAlphaChannelMode_StraightAlpha, "StraightAlpha");
	checkValue("kCVImageBufferChromaSubsamplingKey", kCVImageBufferChromaSubsamplingKey, "CVImageBufferChromaSubsampling");
	checkValue("kCVImageBufferChromaSubsampling_420", kCVImageBufferChromaSubsampling_420, "4:2:0");
	checkValue("kCVImageBufferChromaSubsampling_422", kCVImageBufferChromaSubsampling_422, "4:2:2");
	checkValue("kCVImageBufferFieldCountKey", kCVImageBufferFieldCountKey, "CVFieldCount");
	checkValue("kCVImageBufferFieldDetailKey", kCVImageBufferFieldDetailKey, "CVFieldDetail");
	checkValue("kCVImageBufferFieldDetailSpatialFirstLineEarly", kCVImageBufferFieldDetailSpatialFirstLineEarly, "SpatialFirstLineEarly");
	checkValue("kCVImageBufferFieldDetailSpatialFirstLineLate", kCVImageBufferFieldDetailSpatialFirstLineLate, "SpatialFirstLineLate");
	checkValue("kCVImageBufferFieldDetailTemporalBottomFirst", kCVImageBufferFieldDetailTemporalBottomFirst, "TemporalBottomFirst");
	checkValue("kCVImageBufferFieldDetailTemporalTopFirst", kCVImageBufferFieldDetailTemporalTopFirst, "TemporalTopFirst");
	checkValue("kCVImageBufferICCProfileKey", kCVImageBufferICCProfileKey, "CVImageBufferICCProfile");
	checkValue("kCVImageBufferLogTransferFunctionKey", kCVImageBufferLogTransferFunctionKey, "LogTransferFunction");
	checkValue("kCVImageBufferPreferredCleanApertureKey", kCVImageBufferPreferredCleanApertureKey, "CVPreferredCleanAperture");
	checkValue("kCVImageBufferRegionOfInterestKey", kCVImageBufferRegionOfInterestKey, "RegionOfInterest");
	checkValue("kCVImageBufferYCbCrMatrix_DCI_P3", kCVImageBufferYCbCrMatrix_DCI_P3, "DCI_P3");
	checkValue("kCVImageBufferYCbCrMatrix_P3_D65", kCVImageBufferYCbCrMatrix_P3_D65, "P3_D65");
	checkValue("kCVPixelBufferExtendedPixelsLeftKey", kCVPixelBufferExtendedPixelsLeftKey, "ExtendedPixelsLeft");
	checkValue("kCVPixelBufferExtendedPixelsTopKey", kCVPixelBufferExtendedPixelsTopKey, "ExtendedPixelsTop");
	checkValue("kCVPixelBufferIOSurfaceCoreAnimationCompatibilityKey", kCVPixelBufferIOSurfaceCoreAnimationCompatibilityKey, "IOSurfaceCoreAnimationCompatibility");
	checkValue("kCVPixelBufferIOSurfacePurgeableKey", kCVPixelBufferIOSurfacePurgeableKey, "IOSurfacePurgeable");
	checkValue("kCVPixelBufferMemoryAllocatorKey", kCVPixelBufferMemoryAllocatorKey, "MemoryAllocator");
	checkValue("kCVPixelBufferProResRAWKey_BlackLevel", kCVPixelBufferProResRAWKey_BlackLevel, "ProResRAW_BlackLevel");
	checkValue("kCVPixelBufferProResRAWKey_ColorMatrix", kCVPixelBufferProResRAWKey_ColorMatrix, "ProResRAW_ColorMatrix");
	checkValue("kCVPixelBufferProResRAWKey_GainFactor", kCVPixelBufferProResRAWKey_GainFactor, "ProResRAW_GainFactor");
	checkValue("kCVPixelBufferProResRAWKey_MetadataExtension", kCVPixelBufferProResRAWKey_MetadataExtension, "ProResRAW_MetadataExtension");
	checkValue("kCVPixelBufferProResRAWKey_RecommendedCrop", kCVPixelBufferProResRAWKey_RecommendedCrop, "ProResRAW_RecommendedCrop");
	checkValue("kCVPixelBufferProResRAWKey_SenselSitingOffsets", kCVPixelBufferProResRAWKey_SenselSitingOffsets, "ProResRAW_SenselSitingOffsets");
	checkValue("kCVPixelBufferProResRAWKey_WhiteBalanceBlueFactor", kCVPixelBufferProResRAWKey_WhiteBalanceBlueFactor, "ProResRAW_WhiteBalanceBlueFactor");
	checkValue("kCVPixelBufferProResRAWKey_WhiteBalanceCCT", kCVPixelBufferProResRAWKey_WhiteBalanceCCT, "ProResRAW_WhiteBalanceCCT");
	checkValue("kCVPixelBufferProResRAWKey_WhiteBalanceRedFactor", kCVPixelBufferProResRAWKey_WhiteBalanceRedFactor, "ProResRAW_WhiteBalanceRedFactor");
	checkValue("kCVPixelBufferProResRAWKey_WhiteLevel", kCVPixelBufferProResRAWKey_WhiteLevel, "ProResRAW_WhiteLevel");
	checkValue("kCVPixelBufferVersatileBayerKey_BayerPattern", kCVPixelBufferVersatileBayerKey_BayerPattern, "ProResRAW_BayerPattern");
	checkValue("kCVPixelFormatBitsPerBlock", kCVPixelFormatBitsPerBlock, "BitsPerBlock");
	checkValue("kCVPixelFormatBitsPerComponent", kCVPixelFormatBitsPerComponent, "BitsPerComponent");
	checkValue("kCVPixelFormatBlackBlock", kCVPixelFormatBlackBlock, "BlackBlock");
	checkValue("kCVPixelFormatBlockHeight", kCVPixelFormatBlockHeight, "BlockHeight");
	checkValue("kCVPixelFormatBlockHorizontalAlignment", kCVPixelFormatBlockHorizontalAlignment, "BlockHorizontalAlignment");
	checkValue("kCVPixelFormatBlockVerticalAlignment", kCVPixelFormatBlockVerticalAlignment, "BlockVerticalAlignment");
	checkValue("kCVPixelFormatBlockWidth", kCVPixelFormatBlockWidth, "BlockWidth");
	checkValue("kCVPixelFormatCGBitmapContextCompatibility", kCVPixelFormatCGBitmapContextCompatibility, "CGBitmapContextCompatibility");
	checkValue("kCVPixelFormatCGBitmapInfo", kCVPixelFormatCGBitmapInfo, "CGBitmapInfo");
	checkValue("kCVPixelFormatCGImageCompatibility", kCVPixelFormatCGImageCompatibility, "CGImageCompatibility");
	checkValue("kCVPixelFormatCodecType", kCVPixelFormatCodecType, "CodecType");
	checkValue("kCVPixelFormatConstant", kCVPixelFormatConstant, "PixelFormat");
	checkValue("kCVPixelFormatContainsAlpha", kCVPixelFormatContainsAlpha, "ContainsAlpha");
	checkValue("kCVPixelFormatContainsGrayscale", kCVPixelFormatContainsGrayscale, "ContainsGrayscale");
	checkValue("kCVPixelFormatContainsRGB", kCVPixelFormatContainsRGB, "ContainsRGB");
	checkValue("kCVPixelFormatContainsSenselArray", kCVPixelFormatContainsSenselArray, "ContainsSenselArray");
	checkValue("kCVPixelFormatContainsYCbCr", kCVPixelFormatContainsYCbCr, "ContainsYCbCr");
	checkValue("kCVPixelFormatFillExtendedPixelsCallback", kCVPixelFormatFillExtendedPixelsCallback, "FillExtendedPixelsCallback");
	checkValue("kCVPixelFormatFourCC", kCVPixelFormatFourCC, "FourCC");
	checkValue("kCVPixelFormatHorizontalSubsampling", kCVPixelFormatHorizontalSubsampling, "HorizontalSubsampling");
	checkValue("kCVPixelFormatName", kCVPixelFormatName, "Name");
	checkValue("kCVPixelFormatOpenGLCompatibility", kCVPixelFormatOpenGLCompatibility, "OpenGLCompatibility");
	checkValue("kCVPixelFormatOpenGLESCompatibility", kCVPixelFormatOpenGLESCompatibility, "OpenGLESCompatibility");
	checkValue("kCVPixelFormatOpenGLFormat", kCVPixelFormatOpenGLFormat, "OpenGLFormat");
	checkValue("kCVPixelFormatOpenGLInternalFormat", kCVPixelFormatOpenGLInternalFormat, "OpenGLInternalFormat");
	checkValue("kCVPixelFormatOpenGLType", kCVPixelFormatOpenGLType, "OpenGLType");
	checkValue("kCVPixelFormatPlanes", kCVPixelFormatPlanes, "Planes");
	checkValue("kCVPixelFormatQDCompatibility", kCVPixelFormatQDCompatibility, "QDCompatibility");
	checkValue("kCVPixelFormatVerticalSubsampling", kCVPixelFormatVerticalSubsampling, "VerticalSubsampling");
	printf(failures ? "FAILED\n" : "PASSED\n");
	return failures != 0;
}
