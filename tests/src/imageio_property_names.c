// CFLAGS: -framework ImageIO -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// ImageIO property, auxiliary data and destination option names: the strings
// are the ones read from the constants on macOS 26.7.3.
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *name, CFStringRef value, const char *expected) {
    char buffer[128] = "";
    if (value == NULL || !CFStringGetCString(value, buffer, sizeof buffer, kCFStringEncodingUTF8) ||
        strcmp(buffer, expected) != 0) {
        printf("FAIL: %s is '%s', expected '%s'\n", name, buffer, expected);
        failures++;
    }
}

#define CHECK_NAME(n, v) check(#n, n, v)

int main(void) {
    CHECK_NAME(kCGImagePropertyWidth, "Width");
    CHECK_NAME(kCGImagePropertyHeight, "Height");
    CHECK_NAME(kCGImagePropertyDepth, "Depth");
    CHECK_NAME(kCGImagePropertyPixelFormat, "PixelFormat");
    CHECK_NAME(kCGImagePropertyColorModel, "ColorModel");
    CHECK_NAME(kCGImagePropertyColorModelRGB, "RGB");
    CHECK_NAME(kCGImagePropertyColorModelGray, "Gray");
    CHECK_NAME(kCGImagePropertyColorModelCMYK, "CMYK");
    CHECK_NAME(kCGImagePropertyGPSDictionary, "{GPS}");
    CHECK_NAME(kCGImagePropertyGPSLatitude, "Latitude");
    CHECK_NAME(kCGImagePropertyGPSLatitudeRef, "LatitudeRef");
    CHECK_NAME(kCGImagePropertyGPSLongitude, "Longitude");
    CHECK_NAME(kCGImagePropertyGPSLongitudeRef, "LongitudeRef");
    CHECK_NAME(kCGImagePropertyExifDateTimeOriginal, "DateTimeOriginal");
    CHECK_NAME(kCGImagePropertyExifOffsetTimeOriginal, "OffsetTimeOriginal");
    CHECK_NAME(kCGImagePropertyExifUserComment, "UserComment");
    CHECK_NAME(kCGImagePropertyHEICSDictionary, "{HEICS}");
    CHECK_NAME(kCGImagePropertyHEICSDelayTime, "DelayTime");
    CHECK_NAME(kCGImagePropertyHEICSUnclampedDelayTime, "UnclampedDelayTime");
    CHECK_NAME(kCGImagePropertyIPTCCity, "City");
    CHECK_NAME(kCGImagePropertyIPTCCredit, "Credit");
    CHECK_NAME(kCGImagePropertyIPTCSubLocation, "SubLocation");
    CHECK_NAME(kCGImagePropertyIPTCExtDigitalSourceType, "DigitalSourceType");
    CHECK_NAME(kCGImagePropertyIPTCExtLocationGPSAltitude, "GPSAltitude");
    CHECK_NAME(kCGImagePropertyIPTCExtLocationGPSLatitude, "GPSLatitude");
    CHECK_NAME(kCGImagePropertyIPTCExtLocationGPSLongitude, "GPSLongitude");
    CHECK_NAME(kCGImagePropertyTIFFArtist, "Artist");
    CHECK_NAME(kCGImagePropertyTIFFCopyright, "Copyright");
    CHECK_NAME(kCGImagePropertyTIFFDocumentName, "DocumentName");
    CHECK_NAME(kCGImagePropertyTIFFImageDescription, "ImageDescription");
    CHECK_NAME(kCGImagePropertyMakerAppleDictionary, "{MakerApple}");
    CHECK_NAME(kCGImageDestinationImageMaxPixelSize, "kCGImageDestinationImageMaxPixelSize");
    CHECK_NAME(kCGImageDestinationOptimizeColorForSharing, "kCGImageDestinationOptimizeColorForSharing");
    CHECK_NAME(kCGImageDestinationPreserveGainMap, "kCGImageDestinationPreserveGainMap");
    CHECK_NAME(kCGImageAuxiliaryDataTypeDepth, "kCGImageAuxiliaryDataTypeDepth");
    CHECK_NAME(kCGImageAuxiliaryDataTypeDisparity, "kCGImageAuxiliaryDataTypeDisparity");
    CHECK_NAME(kCGImageAuxiliaryDataTypeAlpha, "kCGImageAuxiliaryDataTypeAlpha");
    CHECK_NAME(kCGImageAuxiliaryDataTypeHDRGainMap, "kCGImageAuxiliaryDataTypeHDRGainMap");
    CHECK_NAME(kCGImageAuxiliaryDataTypeISOGainMap, "kCGImageAuxiliaryDataTypeISOGainMap");
    CHECK_NAME(kCGImageAuxiliaryDataInfoData, "kCGImageAuxiliaryDataInfoData");
    CHECK_NAME(kCGImageAuxiliaryDataInfoDataDescription, "kCGImageAuxiliaryDataInfoDataDescription");
    // not read on macOS: the TIFF and Exif tag names, and the WebP dictionary
    // named like the other format dictionaries
    CHECK_NAME(kCGImagePropertyTIFFResolutionUnit, "ResolutionUnit");
    CHECK_NAME(kCGImagePropertyExifPixelXDimension, "PixelXDimension");
    CHECK_NAME(kCGImagePropertyExifPixelYDimension, "PixelYDimension");
    CHECK_NAME(kCGImagePropertyWebPDictionary, "{WebP}");
    CHECK_NAME(kCGImageAuxiliaryDataInfoMetadata, "kCGImageAuxiliaryDataInfoMetadata");
    CHECK_NAME(kCGImageDestinationEncodeAlternateColorSpace, "kCGImageDestinationEncodeAlternateColorSpace");
    CHECK_NAME(kCGImageDestinationEncodeBaseColorSpace, "kCGImageDestinationEncodeBaseColorSpace");
    CHECK_NAME(kCGImageDestinationEncodeBasePixelFormatRequest, "kCGImageDestinationEncodeBasePixelFormatRequest");
    CHECK_NAME(kCGImageDestinationEncodeGainMapPixelFormatRequest, "kCGImageDestinationEncodeGainMapPixelFormatRequest");
    CHECK_NAME(kCGImageDestinationEncodeGainMapSubsampleFactor, "kCGImageDestinationEncodeGainMapSubsampleFactor");
    CHECK_NAME(kCGImageDestinationEncodeGenerateGainMapWithBaseImage, "kCGImageDestinationEncodeGenerateGainMapWithBaseImage");
    CHECK_NAME(kCGImageDestinationEncodeIsBaseImage, "kCGImageDestinationEncodeIsBaseImage");
    CHECK_NAME(kCGImageDestinationEncodeRequest, "kCGImageDestinationEncodeRequest");
    CHECK_NAME(kCGImageDestinationEncodeRequestOptions, "kCGImageDestinationEncodeRequestOptions");
    CHECK_NAME(kCGImageDestinationEncodeToISOGainmap, "kCGImageDestinationEncodeToISOGainmap");
    CHECK_NAME(kCGImageDestinationMergeMetadata, "kCGImageDestinationMergeMetadata");
    CHECK_NAME(kCGImageDestinationMetadata, "kCGImageDestinationMetadata");
    CHECK_NAME(kCGImageMetadataShouldExcludeGPS, "kCGImageMetadataShouldExcludeGPS");
    CHECK_NAME(kCGImagePropertyASTCBlockSize, "kCGImagePropertyASTCBlockSize");
    CHECK_NAME(kCGImagePropertyASTCEncoder, "kCGImagePropertyASTCEncoder");
    CHECK_NAME(kCGImagePropertyAuxiliaryData, "AuxiliaryData");
    CHECK_NAME(kCGImagePropertyAuxiliaryDataType, "AuxiliaryDataType");
    CHECK_NAME(kCGImagePropertyBytesPerRow, "BytesPerRow");
    CHECK_NAME(kCGImagePropertyColorModelLab, "Lab");
    CHECK_NAME(kCGImagePropertyEncoder, "kCGImagePropertyEncoder");
    CHECK_NAME(kCGImagePropertyFileContentsDictionary, "{FileContents}");
    CHECK_NAME(kCGImagePropertyImages, "Images");
    CHECK_NAME(kCGImagePropertyIPTCFixtureIdentifier, "FixtureIdentifier");
    CHECK_NAME(kCGImagePropertyIsFloat, "IsFloat");
    CHECK_NAME(kCGImagePropertyIsIndexed, "IsIndexed");
    CHECK_NAME(kCGImagePropertyASTCPreTwiddle, "kCGImagePropertyASTCPreTwiddle");
    CHECK_NAME(kCGImagePropertyASTCUseLZFSE, "kCGImagePropertyASTCUseLZFSE");
    CHECK_NAME(kCGImagePropertyPNGBandCount, "kCGImagePropertyPNGBandCount");
    CHECK_NAME(kCGImagePropertyPNGCompressionFilter, "kCGImagePropertyPNGCompressionFilter");
    CHECK_NAME(kCGImageSourceDecodeRequest, "kCGImageSourceDecodeRequest");
    CHECK_NAME(kCGImageSourceDecodeRequestOptions, "kCGImageSourceDecodeRequestOptions");
    CHECK_NAME(kCGImageSourceDecodeToHDR, "kCGImageSourceDecodeToHDR");
    CHECK_NAME(kCGImageSourceDecodeToSDR, "kCGImageSourceDecodeToSDR");
    CHECK_NAME(kCGImageCopyFileSetOrientation, "kCGImageCopyFileSetOrientation");
    CHECK_NAME(kCGImageDestinationICCProfile, "kCGImageDestinationICCProfile");
    CHECK_NAME(kCGImageSourceAddJPEGQualityInformation, "kCGImageSourceAddJPEGQualityInformation");
    CHECK_NAME(kCGImageSourcePreferredThreadCount, "kCGImageSourcePreferredThreadCount");
    CHECK_NAME(kCGImageSourceRawReconstructionDefaults, "kCGImageSourceRawReconstructionDefaults");
    CHECK_NAME(kCGImageSourceShouldExtendRaw, "kCGImageSourceShouldExtendRaw");
    if (failures == 0)
        printf("PASS: ImageIO names\n");
    return failures ? 1 : 0;
}
