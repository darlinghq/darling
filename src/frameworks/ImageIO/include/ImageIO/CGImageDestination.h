#ifndef _ImageIO_CGImageDestination_H_
#define _ImageIO_CGImageDestination_H_

#include <ImageIO/ImageIOBase.h>

typedef struct CF_BRIDGED_TYPE(id) CGImageDestination *CGImageDestinationRef;

typedef const struct CF_BRIDGED_TYPE(id) CGImageMetadata *CGImageMetadataRef;
typedef struct CF_BRIDGED_TYPE(id) CGImageMetadata *CGMutableImageMetadataRef;
typedef const struct CF_BRIDGED_TYPE(id) CGImageMetadataTag *CGImageMetadataTagRef;

#import <CoreGraphics/CGImage.h>
#import <ImageIO/CGImageSource.h>
#import <CoreGraphics/CGDataConsumer.h>
#import <CoreFoundation/CFURL.h>

CF_IMPLICIT_BRIDGING_ENABLED

IMAGEIO_EXTERN const CFStringRef kCGImageDestinationLossyCompressionQuality;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationBackgroundColor;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationImageMaxPixelSize;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationOptimizeColorForSharing;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationPreserveGainMap;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEmbedThumbnail;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationDateTime API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeBaseIsSDR API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeToISOHDR API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeToSDR API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeTonemapMode API_AVAILABLE(macos(15.0));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationOrientation API_AVAILABLE(macos(10.8));
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeAlternateColorSpace;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeBaseColorSpace;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeBasePixelFormatRequest;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeGainMapPixelFormatRequest;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeGainMapSubsampleFactor;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeGenerateGainMapWithBaseImage;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeIsBaseImage;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeRequest;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeRequestOptions;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationEncodeToISOGainmap;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationMergeMetadata;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationMetadata;
IMAGEIO_EXTERN const CFStringRef kCGImageMetadataShouldExcludeGPS;
IMAGEIO_EXTERN const CFStringRef kCGImageCopyFileSetOrientation;
IMAGEIO_EXTERN const CFStringRef kCGImageDestinationICCProfile;

typedef enum CGImageMetadataErrors {
   kCGImageMetadataErrorUnknown = 0,
   kCGImageMetadataErrorUnsupportedFormat = 1,
   kCGImageMetadataErrorBadArgument = 2,
   kCGImageMetadataErrorConflictingArguments = 3,
   kCGImageMetadataErrorPrefixConflict = 4,
} CGImageMetadataErrors;

IMAGEIO_EXTERN CFTypeID CGImageDestinationGetTypeID(void);

IMAGEIO_EXTERN CFArrayRef CGImageDestinationCopyTypeIdentifiers(void);

IMAGEIO_EXTERN CGImageDestinationRef CGImageDestinationCreateWithData(CFMutableDataRef data, CFStringRef type, size_t imageCount, CFDictionaryRef options);
IMAGEIO_EXTERN CGImageDestinationRef CGImageDestinationCreateWithDataConsumer(CGDataConsumerRef dataConsumer, CFStringRef type, size_t imageCount, CFDictionaryRef options);
IMAGEIO_EXTERN CGImageDestinationRef CGImageDestinationCreateWithURL(CFURLRef url, CFStringRef type, size_t imageCount, CFDictionaryRef options);

IMAGEIO_EXTERN void CGImageDestinationSetProperties(CGImageDestinationRef self, CFDictionaryRef properties);

IMAGEIO_EXTERN void CGImageDestinationAddImage(CGImageDestinationRef self, CGImageRef image, CFDictionaryRef properties);
IMAGEIO_EXTERN void CGImageDestinationAddImageFromSource(CGImageDestinationRef self, CGImageSourceRef imageSource, size_t index, CFDictionaryRef properties);
IMAGEIO_EXTERN void CGImageDestinationAddImageAndMetadata(CGImageDestinationRef self, CGImageRef image, CGImageMetadataRef metadata, CFDictionaryRef properties);
IMAGEIO_EXTERN void CGImageDestinationAddAuxiliaryDataInfo(CGImageDestinationRef self, CFStringRef auxiliaryImageDataType, CFDictionaryRef auxiliaryDataInfoDictionary) API_AVAILABLE(macos(10.13));

IMAGEIO_EXTERN CF_RETURNS_RETAINED CGMutableImageMetadataRef CGImageMetadataCreateMutable(void);
IMAGEIO_EXTERN CF_RETURNS_RETAINED CGImageMetadataTagRef CGImageMetadataTagCreate(CFStringRef xmlns, CFStringRef prefix, CFStringRef name, int type, CFTypeRef value);
IMAGEIO_EXTERN bool CGImageMetadataSetTagWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CGImageMetadataTagRef tag);
IMAGEIO_EXTERN bool CGImageMetadataSetValueWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path, CFTypeRef value);
IMAGEIO_EXTERN bool CGImageMetadataRemoveTagWithPath(CGMutableImageMetadataRef metadata, CGImageMetadataTagRef parent, CFStringRef path);

IMAGEIO_EXTERN bool CGImageDestinationFinalize(CGImageDestinationRef self);
IMAGEIO_EXTERN bool CGImageDestinationCopyImageSource(CGImageDestinationRef self, CGImageSourceRef source, CFDictionaryRef options, CFErrorRef *error) API_AVAILABLE(macos(10.8));

CF_IMPLICIT_BRIDGING_DISABLED

#endif
