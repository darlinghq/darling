/* Copyright (c) 2008 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import <ImageIO/ImageIOBase.h>
#import <CoreFoundation/CFDictionary.h>
#import <CoreFoundation/CFURL.h>

typedef struct CF_BRIDGED_TYPE(id) CGImageSource *CGImageSourceRef;

#import <CoreGraphics/CGImage.h>
#import <CoreGraphics/CGDataProvider.h>

CF_IMPLICIT_BRIDGING_ENABLED

IMAGEIO_EXTERN const CFStringRef kCGImageSourceShouldAllowFloat;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceShouldCache;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceCreateThumbnailFromImageIfAbsent;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceCreateThumbnailFromImageAlways;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceThumbnailMaxPixelSize;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceCreateThumbnailWithTransform;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceShouldCacheImmediately;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceTypeIdentifierHint;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceSubsampleFactor;

IMAGEIO_EXTERN CGImageSourceRef CGImageSourceCreateWithData(CFDataRef data, CFDictionaryRef options);
IMAGEIO_EXTERN CGImageSourceRef CGImageSourceCreateWithURL(CFURLRef url, CFDictionaryRef options);

IMAGEIO_EXTERN CFStringRef CGImageSourceGetType(CGImageSourceRef self);

IMAGEIO_EXTERN size_t CGImageSourceGetCount(CGImageSourceRef self);

IMAGEIO_EXTERN CGImageRef CGImageSourceCreateImageAtIndex(CGImageSourceRef self, size_t index, CFDictionaryRef options);
IMAGEIO_EXTERN CFDictionaryRef CGImageSourceCopyPropertiesAtIndex(CGImageSourceRef self, size_t index, CFDictionaryRef options);
IMAGEIO_EXTERN CFDictionaryRef CGImageSourceCopyProperties(CGImageSourceRef self, CFDictionaryRef options);
IMAGEIO_EXTERN CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef self, size_t index, CFDictionaryRef options);

IMAGEIO_EXTERN CGImageSourceRef CGImageSourceCreateWithDataProvider(CGDataProviderRef provider, CFDictionaryRef options);

IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeDepth;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeDisparity;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeAlpha;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeHDRGainMap;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeISOGainMap;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataInfoData;
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataInfoDataDescription;
IMAGEIO_EXTERN const CFStringRef kCGComputeHDRStats API_AVAILABLE(macos(26.0));
IMAGEIO_EXTERN const CFStringRef kCGImageAnimationDelayTime API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageAnimationLoopCount API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageAnimationStartIndex API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataInfoColorSpace API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypePortraitEffectsMatte API_AVAILABLE(macos(10.14));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte API_AVAILABLE(macos(11.0));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte API_AVAILABLE(macos(10.15));
IMAGEIO_EXTERN const CFStringRef kCGImageProviderPreferredTileHeight API_AVAILABLE(macos(26.0));
IMAGEIO_EXTERN const CFStringRef kCGImageProviderPreferredTileWidth API_AVAILABLE(macos(26.0));
IMAGEIO_EXTERN const CFStringRef kCGImageSourceGenerateImageSpecificLumaScaling API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageAuxiliaryDataInfoMetadata;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceDecodeRequest;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceDecodeRequestOptions;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceDecodeToHDR;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceDecodeToSDR;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceAddJPEGQualityInformation;
IMAGEIO_EXTERN const CFStringRef kCGImageSourcePreferredThreadCount;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceRawReconstructionDefaults;
IMAGEIO_EXTERN const CFStringRef kCGImageSourceShouldExtendRaw;

IMAGEIO_EXTERN CFDictionaryRef CGImageSourceCopyAuxiliaryDataInfoAtIndex(CGImageSourceRef isrc, size_t index, CFStringRef auxiliaryImageDataType);

typedef CF_ENUM(int32_t, CGImageSourceStatus) {
    kCGImageStatusUnexpectedEOF = -5,
    kCGImageStatusInvalidData = -4,
    kCGImageStatusUnknownType = -3,
    kCGImageStatusReadingHeader = -2,
    kCGImageStatusIncomplete = -1,
    kCGImageStatusComplete = 0
};

IMAGEIO_EXTERN CFArrayRef CGImageSourceCopyTypeIdentifiers(void);
IMAGEIO_EXTERN CGImageSourceStatus CGImageSourceGetStatus(CGImageSourceRef isrc);
IMAGEIO_EXTERN CGImageSourceStatus CGImageSourceGetStatusAtIndex(CGImageSourceRef isrc, size_t index);
IMAGEIO_EXTERN size_t CGImageSourceGetPrimaryImageIndex(CGImageSourceRef isrc);

IMAGEIO_EXTERN CGImageSourceRef CGImageSourceCreateIncremental(CFDictionaryRef options);
IMAGEIO_EXTERN void CGImageSourceUpdateData(CGImageSourceRef isrc, CFDataRef data, bool final);
IMAGEIO_EXTERN void CGImageSourceRemoveCacheAtIndex(CGImageSourceRef isrc, size_t index);

CF_IMPLICIT_BRIDGING_DISABLED
