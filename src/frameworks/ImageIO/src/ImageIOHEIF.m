/* Copyright (C) 2026 Lubos Dolezel */
#import "ImageIOHEIF.h"

#import <Foundation/Foundation.h>
#import <ImageIO/CGImageProperties.h>
#import <Onyx2D/O2ColorSpace.h>
#import <Onyx2D/O2DataProvider.h>
#import <Onyx2D/O2Image.h>

#include <darling-native-heif.h>
#include <elfcalls.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

extern struct elf_calls *_elfcalls;

static struct {
    __typeof__(darling_heif_supported) *supported;
    __typeof__(darling_heif_open) *open;
    __typeof__(darling_heif_close) *close;
    __typeof__(darling_heif_image_info) *info;
    __typeof__(darling_heif_copy_profile) *profile;
    __typeof__(darling_heif_decode) *decode;
} host;

static pthread_once_t backend_once = PTHREAD_ONCE_INIT;

static void loadBackend(void)
{
    if (!_elfcalls)
        return;

    void *library = _elfcalls->dlopen("libdarling-heif.so");
    if (!library)
        return;

    host.close = _elfcalls->dlsym(library, "darling_heif_close");
    host.info = _elfcalls->dlsym(library, "darling_heif_image_info");
    host.profile = _elfcalls->dlsym(library, "darling_heif_copy_profile");
    host.decode = _elfcalls->dlsym(library, "darling_heif_decode");
    if (host.close && host.info && host.profile && host.decode)
        host.open = _elfcalls->dlsym(library, "darling_heif_open");
    if (host.open)
        host.supported = _elfcalls->dlsym(library, "darling_heif_supported");
    if (!host.supported) {
        host.open = NULL;
        _elfcalls->dlclose(library);
    }
}

static bool formatAvailable(uint32_t type)
{
    pthread_once(&backend_once, loadBackend);
    return host.supported && host.supported(type);
}

bool ImageIOHEICAvailable(void)
{
    return formatAvailable(DARLING_HEIF_HEIC);
}

bool ImageIOAVIFAvailable(void)
{
    return formatAvailable(DARLING_HEIF_AVIF);
}

@interface _ImageIOHEIFSource : O2ImageSource {
    DarlingHEIFSource *_source;
    DarlingHEIFSourceInfo _info;
}
- (NSUInteger) primaryIndex;
@end

@implementation _ImageIOHEIFSource

- (id) initWithDataProvider: (O2DataProvider *) provider options: (NSDictionary *) options
{
    self = [super initWithDataProvider:provider options:options];
    if (!self)
        return nil;

    CFDataRef data = O2DataProviderCopyData(provider);
    if (data) {
        CFIndex length = CFDataGetLength(data);
        if (length >= 12 && (uint64_t)length <= UINT32_MAX)
            _source = host.open(CFDataGetBytePtr(data), (uint32_t)length, &_info);
        CFRelease(data);
    }
    if (!_source) {
        [self release];
        return nil;
    }
    return self;
}

- (void) dealloc
{
    if (_source)
        host.close(_source);
    [super dealloc];
}

- (CFStringRef) type
{
    return _info.type == DARLING_HEIF_AVIF ? CFSTR("public.avif") : CFSTR("public.heic");
}

- (NSUInteger) count
{
    return _info.count;
}

- (NSUInteger) primaryIndex
{
    return _info.primary_index;
}

- (CFDictionaryRef) copyPropertiesAtIndex: (NSUInteger) index options: (CFDictionaryRef) options
{
    if (index >= _info.count)
        return NULL;
    DarlingHEIFImageInfo info;
    @synchronized (self) {
        if (!host.info(_source, (uint32_t)index, &info))
            return NULL;
    }
    NSMutableDictionary *properties = [[NSMutableDictionary alloc] initWithObjectsAndKeys:
        (NSString *)kCGImagePropertyColorModelRGB, (NSString *)kCGImagePropertyColorModel,
        [NSNumber numberWithUnsignedInt:info.depth], (NSString *)kCGImagePropertyDepth,
        [NSNumber numberWithUnsignedInt:info.orientation], (NSString *)kCGImagePropertyOrientation,
        [NSNumber numberWithUnsignedInt:info.width], kO2ImagePropertyPixelWidth,
        [NSNumber numberWithUnsignedInt:info.height], kO2ImagePropertyPixelHeight,
        nil];
    if (info.alpha)
        [properties setObject:[NSNumber numberWithBool:YES] forKey:(NSString *)kCGImagePropertyHasAlpha];
    return (CFDictionaryRef)properties;
}

- (O2ColorSpaceRef) newColorSpaceAtIndex: (uint32_t) index info: (const DarlingHEIFImageInfo *) info
{
    uint32_t length = info->profile_length;
    O2ColorSpaceRef space = NULL;
    if (length > 0 && (uint64_t)length <= INTPTR_MAX) {
        uint8_t *bytes = malloc(length);
        if (bytes && host.profile(_source, index, bytes, length)) {
            CFDataRef profile = CFDataCreate(NULL, bytes, length);
            if (profile) {
                space = O2ColorSpaceCreateWithICCData(profile);
                CFRelease(profile);
                if (space && O2ColorSpaceGetModel(space) != kO2ColorSpaceModelRGB) {
                    O2ColorSpaceRelease(space);
                    space = NULL;
                }
            }
        }
        free(bytes);
    }
    if (!space)
        space = O2ColorSpaceCreateWithName(info->display_p3 ?
            CFSTR("kCGColorSpaceDisplayP3") : CFSTR("kCGColorSpaceSRGB"));
    return space;
}

- (O2Image *) createImageAtIndex: (NSUInteger) index options: (CFDictionaryRef) options
{
    if (index >= _info.count)
        return nil;

    DarlingHEIFImageInfo info;
    O2ColorSpaceRef space;
    uint8_t *pixels;
    size_t row, length;
    @synchronized (self) {
        if (!host.info(_source, (uint32_t)index, &info))
            return nil;
        size_t bytesPerPixel = info.depth > 8 ? 8 : 4;
        if (!info.width || info.width > UINT32_MAX / bytesPerPixel)
            return nil;
        row = (size_t)info.width * bytesPerPixel;
        if (!info.height || info.height > UINT32_MAX / row)
            return nil;
        length = row * info.height;

        pixels = malloc(length);
        if (!pixels)
            return nil;
        if (!host.decode(_source, (uint32_t)index, pixels, (uint32_t)length)) {
            free(pixels);
            return nil;
        }
        space = [self newColorSpaceAtIndex:(uint32_t)index info:&info];
    }
    if (!space) {
        free(pixels);
        return nil;
    }

    NSData *bitmap = [[NSData alloc] initWithBytesNoCopy:pixels length:length freeWhenDone:YES];
    O2DataProviderRef provider = O2DataProviderCreateWithCFData((CFDataRef)bitmap);
    NSUInteger sample_depth = info.depth > 8 ? 16 : 8;
    O2BitmapInfo bitmap_info = sample_depth == 16 ? kO2BitmapByteOrder16Big : kO2BitmapByteOrder32Big;
    bitmap_info |= !info.alpha ? kO2ImageAlphaNoneSkipLast :
        info.premultiplied ? kO2ImageAlphaPremultipliedLast : kO2ImageAlphaLast;
    O2Image *image = [[O2Image alloc] initWithWidth:info.width
                                           height:info.height
                                 bitsPerComponent:sample_depth
                                     bitsPerPixel:sample_depth * 4
                                      bytesPerRow:row
                                       colorSpace:space
                                       bitmapInfo:bitmap_info
                                          decoder:NULL
                                         provider:provider
                                           decode:NULL
                                      interpolate:NO
                                  renderingIntent:kO2RenderingIntentDefault];
    O2DataProviderRelease(provider);
    [bitmap release];
    O2ColorSpaceRelease(space);
    return image;
}

@end

O2ImageSourceRef ImageIOHEIFSourceCreate(O2DataProvider *provider, CFDictionaryRef options)
{
    // HEIF and AVIF use an ISO base media file type box.
    uint8_t header[12];
    if ([provider getBytes:header range:NSMakeRange(0, sizeof header)] != sizeof header ||
        memcmp(header + 4, "ftyp", 4) != 0)
        return nil;

    pthread_once(&backend_once, loadBackend);
    if (!host.open)
        return nil;
    [provider rewind];
    return [[_ImageIOHEIFSource alloc] initWithDataProvider:provider options:(NSDictionary *)options];
}

size_t ImageIOHEIFPrimaryIndex(O2ImageSource *source)
{
    return [source isKindOfClass:[_ImageIOHEIFSource class]] ?
        [(_ImageIOHEIFSource *)source primaryIndex] : 0;
}
