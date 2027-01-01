#import <ImageIO/CGImageSource.h>
#import <ImageIO/CGImageProperties.h>
#import <Onyx2D/O2ImageSource.h>
#import <Onyx2D/O2BitmapContext.h>
#import <Onyx2D/O2ColorSpace.h>
#import <Onyx2D/O2Context.h>
#import <Onyx2D/O2Image.h>
#import <Onyx2D/O2DataProvider.h>
#import "ImageIOASTC.h"
#import "ImageIOHEIF.h"
#include <math.h>
#include <pthread.h>
#include <CarbonCore/MacErrors.h>
#include <string.h>
#include <stdio.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/imageio_format_constants.m
const CFStringRef kCGComputeHDRStats = CFSTR("kCGComputeHDRStats");
const CFStringRef kCGImageAnimationDelayTime = CFSTR("DelayTime");
const CFStringRef kCGImageAnimationLoopCount = CFSTR("LoopCount");
const CFStringRef kCGImageAnimationStartIndex = CFSTR("StartIndex");
const CFStringRef kCGImageAuxiliaryDataInfoColorSpace = CFSTR("kCGImageAuxiliaryDataInfoColorSpace");
const CFStringRef kCGImageAuxiliaryDataTypePortraitEffectsMatte = CFSTR("kCGImageAuxiliaryDataTypePortraitEffectsMatte");
const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte = CFSTR("kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte");
const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte = CFSTR("kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte");
const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte = CFSTR("kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte");
const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte = CFSTR("kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte");
const CFStringRef kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte = CFSTR("kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte");
const CFStringRef kCGImageProviderPreferredTileHeight = CFSTR("kCGImageProviderPreferredTileHeight");
const CFStringRef kCGImageProviderPreferredTileWidth = CFSTR("kCGImageProviderPreferredTileWidth");
const CFStringRef kCGImageSourceGenerateImageSpecificLumaScaling = CFSTR("kCGImageSourceGenerateImageSpecificLumaScaling");

const CFStringRef kCGImageSourceCreateThumbnailFromImageAlways = CFSTR("kCGImageSourceCreateThumbnailFromImageAlways");
const CFStringRef kCGImageSourceCreateThumbnailFromImageIfAbsent = CFSTR("kCGImageSourceCreateThumbnailFromImageIfAbsent");
const CFStringRef kCGImageSourceCreateThumbnailWithTransform = CFSTR("kCGImageSourceCreateThumbnailWithTransform");
const CFStringRef kCGImageSourceShouldAllowFloat = CFSTR("kCGImageSourceShouldAllowFloat");
const CFStringRef kCGImageSourceShouldCache = CFSTR("kCGImageSourceShouldCache");
// Option value: the image is decoded when it is created. Decoding is always lazy here, so the option is
// accepted and has no effect. The string value is the name (WebCore ImageDecoderCG.cpp defines it so).
const CFStringRef kCGImageSourceTypeIdentifierHint = CFSTR("kCGImageSourceTypeIdentifierHint");
const CFStringRef kCGImageSourceShouldCacheImmediately = CFSTR("kCGImageSourceShouldCacheImmediately");
const CFStringRef kCGImageSourceThumbnailMaxPixelSize = CFSTR("kCGImageSourceThumbnailMaxPixelSize");
// Options the decoders here accept and ignore: they always decode at full size,
// to their own pixel format, and in software. The values follow the other
// options in being the constant's own name; for the private ones
// (ShouldPreferRGB32, SkipMetadata, UseHardwareAcceleration) that is inferred
// from their public siblings, not observed.
const CFStringRef kCGImageSourceSubsampleFactor = CFSTR("kCGImageSourceSubsampleFactor");
const CFStringRef kCGImageSourceShouldPreferRGB32 = CFSTR("kCGImageSourceShouldPreferRGB32");
const CFStringRef kCGImageSourceSkipMetadata = CFSTR("kCGImageSourceSkipMetadata");
const CFStringRef kCGImageSourceUseHardwareAcceleration = CFSTR("kCGImageSourceUseHardwareAcceleration");

// The types CGImageSourceSetAllowableTypes limits decoding to; NULL allows all.
static CFArrayRef allowableTypes;
static pthread_mutex_t allowableTypesLock = PTHREAD_MUTEX_INITIALIZER;

static BOOL typeIsAllowed(CFStringRef type) {
    pthread_mutex_lock(&allowableTypesLock);
    BOOL allowed = allowableTypes == NULL || (type != NULL &&
        CFArrayContainsValue(allowableTypes, CFRangeMake(0, CFArrayGetCount(allowableTypes)), type));
    pthread_mutex_unlock(&allowableTypesLock);
    return allowed;
}

// A source for data of a type that is not allowed is no source.
static O2ImageSource *allowedSource(O2ImageSource *source) {
    if (source != nil && !typeIsAllowed([source type])) {
        [source release];
        return nil;
    }
    return source;
}

// Each value is the constant's own name (read on macOS 26.7.3).
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImageAuxiliaryDataTypeDepth = CFSTR("kCGImageAuxiliaryDataTypeDepth");
const CFStringRef kCGImageAuxiliaryDataTypeDisparity = CFSTR("kCGImageAuxiliaryDataTypeDisparity");
const CFStringRef kCGImageAuxiliaryDataTypeAlpha = CFSTR("kCGImageAuxiliaryDataTypeAlpha");
const CFStringRef kCGImageAuxiliaryDataTypeHDRGainMap = CFSTR("kCGImageAuxiliaryDataTypeHDRGainMap");
const CFStringRef kCGImageAuxiliaryDataTypeISOGainMap = CFSTR("kCGImageAuxiliaryDataTypeISOGainMap");
const CFStringRef kCGImageAuxiliaryDataInfoData = CFSTR("kCGImageAuxiliaryDataInfoData");
const CFStringRef kCGImageAuxiliaryDataInfoDataDescription = CFSTR("kCGImageAuxiliaryDataInfoDataDescription");
// Exported by macOS and imported by Mac apps. The values were read by calling
// dlsym on each constant; nothing here acts on these keys yet.
// Test: tests/src/imageio_property_names.c
const CFStringRef kCGImageAuxiliaryDataInfoMetadata = CFSTR("kCGImageAuxiliaryDataInfoMetadata");
const CFStringRef kCGImageSourceDecodeRequest = CFSTR("kCGImageSourceDecodeRequest");
const CFStringRef kCGImageSourceDecodeRequestOptions = CFSTR("kCGImageSourceDecodeRequestOptions");
const CFStringRef kCGImageSourceDecodeToHDR = CFSTR("kCGImageSourceDecodeToHDR");
const CFStringRef kCGImageSourceDecodeToSDR = CFSTR("kCGImageSourceDecodeToSDR");
const CFStringRef kCGImageSourceAddJPEGQualityInformation = CFSTR("kCGImageSourceAddJPEGQualityInformation");
const CFStringRef kCGImageSourcePreferredThreadCount = CFSTR("kCGImageSourcePreferredThreadCount");
const CFStringRef kCGImageSourceRawReconstructionDefaults = CFSTR("kCGImageSourceRawReconstructionDefaults");
const CFStringRef kCGImageSourceShouldExtendRaw = CFSTR("kCGImageSourceShouldExtendRaw");
// Private image-source option keys, with the texts of macOS 26.7.3; nothing in Darling reads them yet.
const CFStringRef kCGImageSourceCreateUnpremultipliedPNG = CFSTR("kCGImageSourceCreateUnpremultipliedPNG");
const CFStringRef kCGImageSourceEnableRestrictedDecoding = CFSTR("kCGImageSourceEnableRestrictedDecoding");
const CFStringRef kCGImageSurfaceFormatRequest = CFSTR("kCGImageSurfaceFormatRequest");

@interface _O2ImageSource : O2ImageSource
@end

// The formats ImageIO decodes itself are tried before the Onyx2D decoders.
static O2ImageSourceRef newImageSource(O2DataProviderRef provider, CFDictionaryRef options) {
	if (provider == nil)
		return nil;
	O2ImageSourceRef source = ImageIOASTCSourceCreate(provider, options);
	if (source != nil)
		return source;
	source = ImageIOHEIFSourceCreate(provider, options);
	if (source != nil)
		return source;
	return [O2ImageSource newImageSourceWithDataProvider:provider options:options];
}

static O2ImageSourceRef newImageSourceWithData(CFDataRef data, CFDictionaryRef options) {
	O2DataProviderRef provider = O2DataProviderCreateWithCFData(data);
	if (provider == nil)
		return nil;
	O2ImageSourceRef source = newImageSource(provider, options);
	O2DataProviderRelease(provider);
	return source;
}

// An incremental source (CGImageSourceCreateIncremental). It is given all the
// data received so far each time, and decodes it with a source made from that
// data; until then it has no images.
@interface _CGIncrementalImageSource : O2ImageSource {
    O2ImageSource *_decoder;
    BOOL _final;
}
- (void) updateData: (CFDataRef) data final: (BOOL) final;
- (NSUInteger) primaryIndex;
- (CGImageSourceStatus) status;
- (CGImageSourceStatus) statusAtIndex: (size_t) index;
@end

@implementation _CGIncrementalImageSource

- initWithOptions: (CFDictionaryRef) options {
    [super init];
    _options = options != NULL ? [(NSDictionary *) options copy] : nil;
    return self;
}

- (void) dealloc {
    [_decoder release];
    [super dealloc];
}

- (void) updateData: (CFDataRef) data final: (BOOL) final {
    if (_final)
        return; // the data was already complete
    O2ImageSource *decoder = data != NULL
        ? allowedSource(newImageSourceWithData(data, (CFDictionaryRef) _options))
        : nil;
    [_decoder release];
    _decoder = decoder;
    _final = final;
}

- (NSUInteger) count {
    return _decoder != nil ? [_decoder count] : 0;
}

- (CFStringRef) type {
    return _decoder != nil ? [_decoder type] : NULL;
}

- (CFDataRef) copyEncodedData {
    return [_decoder copyEncodedData];
}

- (CFDictionaryRef) copyPropertiesAtIndex: (NSUInteger) index options: (CFDictionaryRef) options {
    return _decoder != nil ? [_decoder copyPropertiesAtIndex: index options: options] : NULL;
}

- (O2ImageRef) createImageAtIndex: (NSUInteger) index options: (CFDictionaryRef) options {
    return _decoder != nil ? [_decoder createImageAtIndex: index options: options] : NULL;
}

- (NSUInteger) primaryIndex {
    return ImageIOHEIFPrimaryIndex(_decoder);
}

- (CGImageSourceStatus) status {
    if (_decoder == nil)
        return _final ? kCGImageStatusUnknownType : kCGImageStatusReadingHeader;
    if ([_decoder count] == 0)
        return _final ? kCGImageStatusInvalidData : kCGImageStatusReadingHeader;
    return _final ? kCGImageStatusComplete : kCGImageStatusIncomplete;
}

- (CGImageSourceStatus) statusAtIndex: (size_t) index {
    if (_decoder == nil || index >= [_decoder count])
        return _final ? kCGImageStatusInvalidData : kCGImageStatusReadingHeader;
    return _final ? kCGImageStatusComplete : kCGImageStatusIncomplete;
}

@end

CGImageSourceRef CGImageSourceCreateIncremental(CFDictionaryRef options) {
    return (CGImageSourceRef)[[_CGIncrementalImageSource alloc] initWithOptions: options];
}

void CGImageSourceUpdateData(CGImageSourceRef isrc, CFDataRef data, bool final) {
    if ([(id) isrc isKindOfClass: [_CGIncrementalImageSource class]])
        [(_CGIncrementalImageSource *) isrc updateData: data final: final];
}

CGImageSourceRef CGImageSourceCreateWithData(CFDataRef data,CFDictionaryRef options) {
	return (CGImageSourceRef)allowedSource(newImageSourceWithData(data, options));
}

CGImageSourceRef CGImageSourceCreateWithURL(CFURLRef url,CFDictionaryRef options) {
	O2DataProviderRef provider = [[O2DataProvider alloc] initWithURL:(NSURL *)url];
	if (provider == nil)
		return NULL;
	O2ImageSourceRef source = newImageSource(provider, options);
	O2DataProviderRelease(provider);
	return (CGImageSourceRef)allowedSource(source);
}

size_t CGImageSourceGetCount(CGImageSourceRef self) {
   return [self count];
}

CGImageRef CGImageSourceCreateImageAtIndex(CGImageSourceRef self,size_t index,CFDictionaryRef options) {
   return (CGImageRef)[self createImageAtIndex:index options:options];
}

CFDictionaryRef CGImageSourceCopyPropertiesAtIndex(CGImageSourceRef self, size_t index,CFDictionaryRef options) {
   return (CFDictionaryRef)[self copyPropertiesAtIndex:index options:options];
}

// Limited: file-level properties are not tracked separately, so this
// returns the properties of the first image, or NULL for an empty source.
CFDictionaryRef CGImageSourceCopyProperties(CGImageSourceRef self, CFDictionaryRef options) {
   if (!self) return NULL;
   if ([self count] > 0) {
      return CGImageSourceCopyPropertiesAtIndex(self, 0, options);
   }
   return NULL;
}
static bool thumbnailOptionIsTrue(CFDictionaryRef options, CFStringRef key) {
    if (options == NULL)
        return false;
    CFTypeRef value = CFDictionaryGetValue(options, key);
    if (value == NULL)
        return false;
    if (CFGetTypeID(value) == CFBooleanGetTypeID())
        return CFBooleanGetValue((CFBooleanRef)value);
    // macOS 26.7.3 takes a number for these options too
    int number = 0;
    return CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)value, kCFNumberIntType, &number) &&
           number != 0;
}

/* Source pixel, in the stored image (sw x sh, row 0 at the top), of the displayed
   pixel (x, y) for an EXIF/TIFF orientation (1-8). The definitions say where the
   stored 0th row and 0th column go: e.g. 6 = 0th row on the right, 0th column at the
   top (the stored image is rotated 90 degrees counter-clockwise). */
static void orientedSource(int orientation, size_t sw, size_t sh, size_t x, size_t y,
                           size_t *sx, size_t *sy)
{
    switch (orientation) {
    case 2: *sx = sw - 1 - x; *sy = y; break;
    case 3: *sx = sw - 1 - x; *sy = sh - 1 - y; break;
    case 4: *sx = x; *sy = sh - 1 - y; break;
    case 5: *sx = y; *sy = x; break;
    case 6: *sx = y; *sy = sh - 1 - x; break;
    case 7: *sx = sw - 1 - y; *sy = sh - 1 - x; break;
    case 8: *sx = sw - 1 - y; *sy = x; break;
    default: *sx = x; *sy = y; break;
    }
}

/* The stored size of a thumbnail whose longer side is to be at most maxSide
   pixels (0: no limit); an image is never made bigger.

   QUIRK: the shorter side is not the exact proportion rounded. The picture is first halved, with both sides rounded
   down, while the longer side stays at least maxSide (a JPEG at most three times, to an eighth), and the shorter side of
   that is multiplied by maxSide / longer side held as a float and rounded, halves to even. A halved picture that already
   has the wanted longer side takes the exact proportion, halves to even. So 100x50 at 7 is 7x3 and 1000x999 at 100 is
   100x99. Evidence: black-box observation on macOS 26.7.3 (tier 2), PNG and JPEG sources: this rule gives 1615 of 1629
   PNG sizes and all 200 JPEG sizes measured. Not copied: a PNG narrower than 8 pixels and far taller than wide, which
   macOS makes two pixels wide, and six other PNG sizes that are off by one.
   Test: tests/src/imageio_thumbnail_sizes.c */
static void thumbnailSize(size_t width, size_t height, size_t maxSide, bool jpeg, size_t *outWidth, size_t *outHeight) {
    size_t longer = width > height ? width : height;
    size_t shorter = width > height ? height : width;

    *outWidth = width;
    *outHeight = height;
    if (maxSide == 0 || maxSide >= longer)
        return;

    size_t factor = 1;
    while (factor * 2 <= longer / maxSide && (!jpeg || factor < 8))
        factor *= 2;
    size_t reducedLonger = longer / factor;
    size_t reducedShorter = shorter / factor;
    if (reducedShorter == 0)
        reducedShorter = 1;

    long other;
    if (reducedLonger == maxSide) {
        other = lrint((double) shorter * maxSide / longer);
    } else {
        float scale = (float) maxSide / (float) reducedLonger;
        other = lrint((double) reducedShorter * scale);
    }
    if (other < 1)
        other = 1;
    if ((size_t) other > maxSide)
        other = maxSide;
    *outWidth = width == longer ? maxSide : (size_t) other;
    *outHeight = height == longer ? maxSide : (size_t) other;
}

/* A bitmap context for a thumbnail of image, in the format macOS 26.7.3 makes one: gray stays gray, anything else is
   RGB; 8 or 16 bits per component as the source; without alpha in the source, the alpha is skipped (first for 8 bits,
   last for 16), with it, it is premultiplied (first for 8-bit RGB, last otherwise). */
static O2ContextRef createThumbnailContext(O2ImageRef image, size_t width, size_t height, size_t *bytesPerPixel) {
    O2ImageAlphaInfo alpha = O2ImageGetAlphaInfo(image);
    bool opaque = alpha == kO2ImageAlphaNone || alpha == kO2ImageAlphaNoneSkipLast || alpha == kO2ImageAlphaNoneSkipFirst;
    O2ColorSpaceRef source = O2ImageGetColorSpace(image);
    bool gray = source != NULL && O2ColorSpaceGetModel(source) == kO2ColorSpaceModelMonochrome;
    bool rgb = source != NULL && O2ColorSpaceGetModel(source) == kO2ColorSpaceModelRGB;
    // There is no 16-bit gray with alpha here
    size_t bits = O2ImageGetBitsPerComponent(image) == 16 && (!gray || opaque) ? 16 : 8;

    O2BitmapInfo info;
    size_t components;
    if (gray) {
        components = opaque ? 1 : 2;
        info = opaque ? kO2ImageAlphaNone : kO2ImageAlphaPremultipliedLast;
    } else {
        components = 4;
        if (bits == 16)
            info = opaque ? kO2ImageAlphaNoneSkipLast : kO2ImageAlphaPremultipliedLast;
        else
            info = opaque ? kO2ImageAlphaNoneSkipFirst : kO2ImageAlphaPremultipliedFirst;
    }
    if (bits == 16) {
#ifdef __BIG_ENDIAN__
        info |= kO2BitmapByteOrder16Big;
#else
        info |= kO2BitmapByteOrder16Little;
#endif
    }
    *bytesPerPixel = components * bits / 8;

    O2ColorSpaceRef deviceRGB = NULL;
    if (!gray && !rgb)
        source = deviceRGB = O2ColorSpaceCreateDeviceRGB();
    O2ContextRef context = O2BitmapContextCreate(NULL, width, height, bits, width * *bytesPerPixel, source, info);
    O2ColorSpaceRelease(deviceRGB);
    return context;
}

CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef self, size_t index, CFDictionaryRef options) {
    /* The Onyx2D decoders expose no embedded thumbnails, so the only thumbnail there
       can be is one made from the full image, which the caller has to allow. */
    if (!thumbnailOptionIsTrue(options, kCGImageSourceCreateThumbnailFromImageAlways) &&
        !thumbnailOptionIsTrue(options, kCGImageSourceCreateThumbnailFromImageIfAbsent))
        return NULL;

    O2ImageRef image = (O2ImageRef)CGImageSourceCreateImageAtIndex(self, index, NULL);
    if (image == NULL)
        return NULL;
    size_t width = O2ImageGetWidth(image);
    size_t height = O2ImageGetHeight(image);

    int orientation = 1;
    if (thumbnailOptionIsTrue(options, kCGImageSourceCreateThumbnailWithTransform)) {
        CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(self, index, NULL);
        if (properties != NULL) {
            CFTypeRef value = CFDictionaryGetValue(properties, kCGImagePropertyOrientation);
            if (value != NULL && CFGetTypeID(value) == CFNumberGetTypeID())
                CFNumberGetValue((CFNumberRef)value, kCFNumberIntType, &orientation);
            CFRelease(properties);
        }
        if (orientation < 1 || orientation > 8)
            orientation = 1;
    }
    bool transposed = orientation >= 5;

    /* Without kCGImageSourceThumbnailMaxPixelSize the thumbnail may be as big as the
       image. */
    size_t maxSide = 0;
    CFTypeRef maxValue = options ? CFDictionaryGetValue(options, kCGImageSourceThumbnailMaxPixelSize) : NULL;
    bool limited = maxValue != NULL && CFGetTypeID(maxValue) == CFNumberGetTypeID();
    if (limited) {
        double maxPixelSize = 0;
        CFNumberGetValue((CFNumberRef)maxValue, kCFNumberDoubleType, &maxPixelSize);
        if (maxPixelSize >= 1 && maxPixelSize < 2147483648.0)
            maxSide = (size_t) maxPixelSize;
    }
    /* QUIRK: the image itself is the thumbnail only when the options hold neither a maximum size nor the transform
       key; either of them, also with a value that changes nothing, gives a newly drawn picture in the format of
       createThumbnailContext(). Evidence: black-box observation on macOS 26.7.3 (tier 2).
       Test: tests/src/imageio_thumbnail_sizes.c */
    if (orientation == 1 && !limited &&
        (options == NULL || !CFDictionaryContainsKey(options, kCGImageSourceCreateThumbnailWithTransform)))
        return (CGImageRef)image;

    /* Scale upright first, then move the pixels for the orientation: the scaled draw
       is the plain path every image takes, and the remap is exact. */
    CFStringRef type = CGImageSourceGetType(self);
    size_t storedW, storedH;
    thumbnailSize(width, height, maxSide, type != NULL && CFEqual(type, CFSTR("public.jpeg")), &storedW, &storedH);
    size_t thumbW = transposed ? storedH : storedW;
    size_t thumbH = transposed ? storedW : storedH;
    size_t bytesPerPixel = 0;
    O2ContextRef upright = createThumbnailContext(image, storedW, storedH, &bytesPerPixel);
    O2ContextRef oriented = (upright != NULL && orientation != 1)
            ? createThumbnailContext(image, thumbW, thumbH, &bytesPerPixel)
            : NULL;
    if (upright == NULL || (orientation != 1 && oriented == NULL)) {
        if (upright != NULL)
            O2ContextRelease(upright);
        O2ImageRelease(image);
        return NULL;
    }
    O2ContextDrawImage(upright, O2RectMake(0, 0, storedW, storedH), image);
    O2ImageRelease(image);

    O2ImageRef thumbnail;
    if (oriented == NULL) {
        thumbnail = O2BitmapContextCreateImage(upright);
    } else {
        const uint8_t *src = O2BitmapContextGetData(upright);
        uint8_t *dst = O2BitmapContextGetData(oriented);
        size_t srcRow = O2BitmapContextGetBytesPerRow(upright);
        size_t dstRow = O2BitmapContextGetBytesPerRow(oriented);
        for (size_t y = 0; y < thumbH; y++) {
            for (size_t x = 0; x < thumbW; x++) {
                size_t sx, sy;
                orientedSource(orientation, storedW, storedH, x, y, &sx, &sy);
                memcpy(dst + y * dstRow + x * bytesPerPixel, src + sy * srcRow + sx * bytesPerPixel, bytesPerPixel);
            }
        }
        thumbnail = O2BitmapContextCreateImage(oriented);
        O2ContextRelease(oriented);
    }
    O2ContextRelease(upright);
    return (CGImageRef)thumbnail;
}

CFStringRef CGImageSourceGetType(CGImageSourceRef self)
{
    return [(O2ImageSource*)self type];
}

// A source reads the provider the same way it reads the file behind a URL. NULL for a NULL provider and for
// data that is not a recognised image type, as for the other creators.
CGImageSourceRef CGImageSourceCreateWithDataProvider(CGDataProviderRef provider, CFDictionaryRef options)
{
    if (provider == NULL)
        return NULL;
    return (CGImageSourceRef)allowedSource(newImageSource((O2DataProviderRef)provider, options));
}

// No decoder here reads auxiliary data (depth, disparity, gain maps), so every
// source has none; the documented answer for that is NULL. macOS also answers
// NULL for a PNG for each of the four types.
CFDictionaryRef CGImageSourceCopyAuxiliaryDataInfoAtIndex(CGImageSourceRef isrc, size_t index, CFStringRef auxiliaryImageDataType)
{
    return NULL;
}

// The types the Onyx2D decoders behind O2ImageSource can read. macOS lists 62;
// all of these are among them. The gap is the formats we cannot decode.
// Test: tests/src/imageio_source_queries.c reads each type back from data.
CFArrayRef CGImageSourceCopyTypeIdentifiers(void)
{
    const void *types[11] = {
        CFSTR("public.png"), CFSTR("public.tiff"), CFSTR("public.jpeg"),
        CFSTR("com.microsoft.bmp"), CFSTR("com.compuserve.gif"), CFSTR("com.apple.icns"),
        CFSTR("com.adobe.photoshop-image"), CFSTR("com.truevision.tga-image"),
        CFSTR("org.khronos.astc")
    };
    CFIndex count = 9;
    if (ImageIOHEICAvailable())
        types[count++] = CFSTR("public.heic");
    if (ImageIOAVIFAvailable())
        types[count++] = CFSTR("public.avif");
    return CFArrayCreate(NULL, types, count, &kCFTypeArrayCallBacks);
}

// There are no incremental sources here, so a source that exists was created
// from complete data of a recognised type. macOS reports complete (0) for a PNG
// source and kCGImageStatusInvalidData (-4) for NULL (observed on macOS 26.7.3).
CGImageSourceStatus CGImageSourceGetStatus(CGImageSourceRef isrc)
{
    if (isrc == NULL)
        return kCGImageStatusInvalidData;
    if ([(id) isrc isKindOfClass: [_CGIncrementalImageSource class]])
        return [(_CGIncrementalImageSource *) isrc status];
    return kCGImageStatusComplete;
}

// A source made from complete data has each of its images complete.
CGImageSourceStatus CGImageSourceGetStatusAtIndex(CGImageSourceRef isrc, size_t index)
{
    if (isrc == NULL)
        return kCGImageStatusInvalidData;
    if ([(id) isrc isKindOfClass: [_CGIncrementalImageSource class]])
        return [(_CGIncrementalImageSource *) isrc statusAtIndex: index];
    return index < [(O2ImageSource *) isrc count] ? kCGImageStatusComplete : kCGImageStatusInvalidData;
}

size_t CGImageSourceGetPrimaryImageIndex(CGImageSourceRef isrc)
{
    if ([(id)isrc isKindOfClass:[_CGIncrementalImageSource class]])
        return [(_CGIncrementalImageSource *)isrc primaryIndex];
    return ImageIOHEIFPrimaryIndex((O2ImageSource *)isrc);
}

// Private API that WebKit uses (declared by its ImageIOSPI.h).

// The type of image the data holds, or NULL. The hint is for data no decoder
// recognises, which none of them here has use for, and the last argument is
// left alone. The type strings are constants, so the result needs no owner.
CFStringRef CGImageSourceGetTypeWithData(CFDataRef data, CFStringRef hint, bool *unused)
{
    (void) hint;
    (void) unused;
    if (data == NULL)
        return NULL;
    O2ImageSource *source = newImageSourceWithData(data, NULL);
    CFStringRef type = [source type];
    [source release];
    return type;
}

// Limits the types later sources decode (an array of type identifiers); NULL
// lifts the limit.
OSStatus CGImageSourceSetAllowableTypes(CFArrayRef types)
{
    if (types != NULL && CFGetTypeID(types) != CFArrayGetTypeID())
        return paramErr;
    CFArrayRef copy = types != NULL ? CFArrayCreateCopy(NULL, types) : NULL;
    pthread_mutex_lock(&allowableTypesLock);
    CFArrayRef old = allowableTypes;
    allowableTypes = copy;
    pthread_mutex_unlock(&allowableTypesLock);
    if (old != NULL)
        CFRelease(old);
    return noErr;
}

// Decoding is always in software, so there is no hardware decoding to turn
// off.
OSStatus CGImageSourceDisableHardwareDecoding(void)
{
    return noErr;
}

// Restricted decoding limits a process to the decoders deemed safest. All the
// decoders here are of that kind already (none are hardware or plug-in based),
// so nothing changes.
OSStatus CGImageSourceEnableRestrictedDecoding(void)
{
    return noErr;
}

// Private, called by Mail. macOS 26.7.3 answers false for every image tried, also for one written with
// kCGImageDestinationOptimizeColorForSharing.
bool CGImageSourceIsColorOptimizedForSharing(CGImageSourceRef source)
{
    return false;
}

// Decoders here do not cache decoded images per index, so removing a cached
// image at an index is a no-op.
void CGImageSourceRemoveCacheAtIndex(CGImageSourceRef isrc, size_t index)
{
    (void) isrc;
    (void) index;
}

// The functions below are private, so no installed header declares them.

// QUIRK: takes the pixel width and height as integers, and a NULL image gives NULL. Evidence: black-box
// observation on macOS 26.7.3 (tier 2). Test: tests/src/imageio_private_create.c
// GUESS: a zero width or height gives NULL.
// GUESS: the result has 8 bits per component, in the source's colour space when Onyx2D can draw into it. A gray
// source without alpha stays gray and such an RGB source stays opaque. Gray with alpha, CMYK, indexed and other
// sources become device RGB, so they lose their colour space.
// QUIRK: an image's mask is ignored: the picture is scaled as if it had none. Evidence: black-box observation on
// macOS 26.7.3 (tier 2), with a gray image as mask and with a CGImageMaskCreate mask, also when the size stays the
// same. Test: tests/src/imageio_private_create.c
CGImageRef CGImageCreateByScaling(CGImageRef image, size_t width, size_t height) {
    if (image == NULL || width == 0 || height == 0)
        return NULL;
    O2ImageRef source = (O2ImageRef)image;
    O2ImageAlphaInfo alpha = O2ImageGetAlphaInfo(source);
    bool opaque = alpha == kO2ImageAlphaNone || alpha == kO2ImageAlphaNoneSkipLast || alpha == kO2ImageAlphaNoneSkipFirst;
    O2ColorSpaceRef colorSpace = O2ImageGetColorSpace(source);
    bool gray = colorSpace != NULL && O2ColorSpaceGetModel(colorSpace) == kO2ColorSpaceModelMonochrome;
    bool rgb = colorSpace != NULL && O2ColorSpaceGetModel(colorSpace) == kO2ColorSpaceModelRGB;
    size_t bytesPerPixel = 4;
    O2BitmapInfo info = kO2BitmapByteOrder32Big | (opaque ? kO2ImageAlphaNoneSkipLast : kO2ImageAlphaPremultipliedLast);
    O2ColorSpaceRef deviceRGB = NULL;
    if (gray && opaque) {
        bytesPerPixel = 1;
        info = kO2ImageAlphaNone;
    } else if (!rgb) {
        colorSpace = deviceRGB = O2ColorSpaceCreateDeviceRGB();
    }
    O2ContextRef context = O2BitmapContextCreate(NULL, width, height, 8, width * bytesPerPixel, colorSpace, info);
    O2ColorSpaceRelease(deviceRGB);
    if (context == NULL)
        return NULL;
    // Drawing honours a mask, so draw a copy that has none. It shares the pixels and the colour space.
    O2ImageRef unmasked = NULL;
    if (O2ImageGetMask(source) != NULL) {
        unmasked = O2ImageCreateCopyWithColorSpace(source, O2ImageGetColorSpace(source));
        if (unmasked == NULL) {
            O2ContextRelease(context);
            return NULL;
        }
        source = unmasked;
    }
    O2ContextDrawImage(context, O2RectMake(0, 0, width, height), source);
    O2ImageRelease(unmasked);
    O2ImageRef scaled = O2BitmapContextCreateImage(context);
    O2ContextRelease(context);
    return (CGImageRef)scaled;
}

// Renders an OFD (Open Fixed-layout Document) file as PDF data. Darling has no OFD renderer, so no file can be
// converted and the result is always NULL.
// GUESS: the parameter is a file URL and the result is PDF data, as the name says.
// QUIRK: NULL for a file that is not OFD. Evidence: black-box observation on macOS 26.7.3 (tier 2), with a missing
// file and a text file. Test: tests/src/imageio_private_create.c
CFDataRef OFDCreatePDFDataFromURL(CFURLRef url) {
    return NULL;
}

// Not implemented: the parameters of the next two functions are unknown, so none is read and both return NULL.

// macOS 26.7.3 gave NULL when an argument of a guessed (image, alpha info) or (value, image) call was zero, and
// crashed on the other values tried.
CGImageRef CGImageCreateCopyWithAlphaInfo(void) {
    static bool logged;
    if (!logged) {
        logged = true;
        fprintf(stderr, "STUB: CGImageCreateCopyWithAlphaInfo is not implemented\n");
    }
    return NULL;
}

// macOS 26.7.3 crashed when the one argument tried was NULL, a destination, a source or an image.
CFTypeRef CGImageDestinationCopyImageFormats(void) {
    static bool logged;
    if (!logged) {
        logged = true;
        fprintf(stderr, "STUB: CGImageDestinationCopyImageFormats is not implemented\n");
    }
    return NULL;
}
