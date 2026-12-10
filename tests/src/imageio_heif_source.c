/* Copyright (C) 2026 Lubos Dolezel */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(bool result, const char *description)
{
    if (!result) {
        fprintf(stderr, "HEIF ImageIO: %s\n", description);
        exit(1);
    }
}

static CFDataRef load(const char *directory, const char *name)
{
    char path[4096];
    int written = snprintf(path, sizeof path, "%s/%s", directory, name);
    check(written > 0 && (size_t)written < sizeof path, "valid fixture path");
    FILE *file = fopen(path, "rb");
    check(file != NULL, "open fixture");
    uint8_t bytes[8192];
    size_t size = fread(bytes, 1, sizeof bytes, file);
    check(size != 0 && feof(file), "read fixture");
    fclose(file);
    return CFDataCreate(NULL, bytes, size);
}

static int property(CGImageSourceRef source, size_t index, CFStringRef key)
{
    CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, index, NULL);
    check(properties != NULL, "image properties available");
    CFNumberRef value = CFDictionaryGetValue(properties, key);
    int number = 0;
    check(value && CFGetTypeID(value) == CFNumberGetTypeID() &&
        CFNumberGetValue(value, kCFNumberIntType, &number), "numeric image property");
    CFRelease(properties);
    return number;
}

static void checkPrimary(CGImageSourceRef source)
{
    check(source && CFEqual(CGImageSourceGetType(source), CFSTR("public.heic")), "detected HEIC");
    check(CGImageSourceGetCount(source) == 2, "two top-level images");
    check(CGImageSourceGetPrimaryImageIndex(source) == 1, "primary image is second");
    check(CGImageSourceCreateImageAtIndex(source, 2, NULL) == NULL, "reject index past end");
    CGImageRef primary = CGImageSourceCreateImageAtIndex(source, 1, NULL);
    check(primary && CGImageGetWidth(primary) == 80 && CGImageGetHeight(primary) == 64,
        "decoded opaque primary image");
    uint8_t pixels[4 * 3 * 3] = {0};
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 3, 3, 8, 3 * 4, space,
        kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
    check(context != NULL, "draw context");
    CGContextDrawImage(context, CGRectMake(0, 0, 3, 3), primary);
    check(pixels[16] < 4 && pixels[17] > 251 && pixels[18] < 4 && pixels[19] == 255, "opaque green pixels");
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    CGImageRelease(primary);
}

int main(int argc, char **argv)
{
    check(argc == 2, "expected fixture directory argument");
    CFArrayRef formats = CGImageSourceCopyTypeIdentifiers();
    check(CFArrayContainsValue(formats, CFRangeMake(0, CFArrayGetCount(formats)), CFSTR("public.heic")),
        "HEIC advertised");
    bool avif = CFArrayContainsValue(formats, CFRangeMake(0, CFArrayGetCount(formats)), CFSTR("public.avif"));
    CFRelease(formats);

    CFDataRef two = load(argv[1], "PrimarySecond.heic");
    CGImageSourceRef source = CGImageSourceCreateWithData(two, NULL);
    checkPrimary(source);
    CFRelease(source);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(two);
    source = CGImageSourceCreateWithDataProvider(provider, NULL);
    CGDataProviderRelease(provider);
    checkPrimary(source);
    CFRelease(source);
    source = CGImageSourceCreateIncremental(NULL);
    CGImageSourceUpdateData(source, two, true);
    checkPrimary(source);
    CFRelease(source);
    CFRelease(two);

    CFDataRef rotated = load(argv[1], "Rotated.heic");
    source = CGImageSourceCreateWithData(rotated, NULL);
    check(source != NULL, "rotated HEIC source");
    check(property(source, 0, kCGImagePropertyPixelWidth) == 64 &&
        property(source, 0, kCGImagePropertyPixelHeight) == 48 &&
        property(source, 0, kCGImagePropertyOrientation) == 6, "rotation is recorded in metadata");
    const void *keys[] = { kCGImageSourceCreateThumbnailFromImageAlways, kCGImageSourceCreateThumbnailWithTransform };
    const void *values[] = { kCFBooleanTrue, kCFBooleanTrue };
    CFDictionaryRef options = CFDictionaryCreate(NULL, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, options);
    check(image && CGImageGetWidth(image) == 48 && CGImageGetHeight(image) == 64, "oriented image dimensions");
    CFRelease(options);
    CGImageRelease(image);
    CFRelease(source);
    CFRelease(rotated);

    CFDataRef wide = load(argv[1], "Wide.heic");
    source = CGImageSourceCreateWithData(wide, NULL);
    check(source && property(source, 0, kCGImagePropertyDepth) == 10, "ten-bit depth metadata");
    image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    check(image && CGImageGetBitsPerComponent(image) >= 10, "decoded image retains high bit depth");
    CGImageRelease(image);
    CFRelease(source);
    CFRelease(wide);

    if (avif) {
        CFDataRef data = load(argv[1], "Plain.avif");
        source = CGImageSourceCreateWithData(data, NULL);
        check(source && CFEqual(CGImageSourceGetType(source), CFSTR("public.avif")), "detected AVIF");
        image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
        check(image && CGImageGetWidth(image) == 64 && CGImageGetHeight(image) == 48, "decoded AVIF");
        CGImageRelease(image);
        CFRelease(source);
        CFRelease(data);
    }
    puts("HEIF ImageIO decode, orientation and primary image passed");
    return 0;
}
