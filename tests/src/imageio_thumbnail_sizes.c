// Copyright (C) 2026 Lubos Dolezel
//
// The size and pixel format of the thumbnails CGImageSourceCreateThumbnailAtIndex makes, as observed on macOS 26.7.3,
// where this test passes unchanged.
//
// QUIRK: the shorter side is not the exact proportion rounded (100x50 at 7 is 7x3, 1000x999 at 100 is 100x99), see
// thumbnailSize() in CGImageSource.m.
// QUIRK: with a maximum size or the transform key among the options the thumbnail is a newly drawn picture (alpha
// skipped or premultiplied first), without them it is the image itself.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, ...) \
    do { \
        if (!(cond)) { \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__); \
            printf("\n"); \
            failures++; \
        } \
    } while (0)

static CGImageSourceRef source(int width, int height, CFStringRef type, bool alpha, int orientation) {
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space,
            (CGBitmapInfo) (alpha ? kCGImageAlphaPremultipliedLast : kCGImageAlphaNoneSkipLast));
    CGContextSetRGBFillColor(context, 1, 0, 0, alpha ? 0.5 : 1);
    CGContextFillRect(context, CGRectMake(0, 0, width, height));
    CGImageRef image = CGBitmapContextCreateImage(context);
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(data, type, 1, NULL);
    CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &orientation);
    CFDictionaryRef properties = CFDictionaryCreate(NULL, (const void **) &kCGImagePropertyOrientation,
            (const void **) &number, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CGImageDestinationAddImage(destination, image, orientation ? properties : NULL);
    CGImageDestinationFinalize(destination);
    CGImageSourceRef result = CGImageSourceCreateWithData(data, NULL);
    CFRelease(properties);
    CFRelease(number);
    CFRelease(destination);
    CFRelease(data);
    CGImageRelease(image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return result;
}

// maxSide 0: no maximum; transform -1: no key, 0 or 1: that number.
static CGImageRef thumbnail(CGImageSourceRef image, int maxSide, int transform) {
    CFMutableDictionaryRef options = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(options, kCGImageSourceCreateThumbnailFromImageAlways, kCFBooleanTrue);
    if (maxSide) {
        CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &maxSide);
        CFDictionarySetValue(options, kCGImageSourceThumbnailMaxPixelSize, number);
        CFRelease(number);
    }
    if (transform >= 0) {
        CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &transform);
        CFDictionarySetValue(options, kCGImageSourceCreateThumbnailWithTransform, number);
        CFRelease(number);
    }
    CGImageRef result = CGImageSourceCreateThumbnailAtIndex(image, 0, options);
    CFRelease(options);
    return result;
}

// width, height, maximum, thumbnail width and height
static const int pngSizes[][5] = {
    {100, 50, 7, 7, 3}, {100, 50, 33, 33, 17}, {100, 50, 35, 35, 17}, {100, 33, 20, 20, 6}, {100, 33, 35, 35, 11},
    {100, 70, 35, 35, 24}, {33, 77, 20, 8, 20}, {33, 77, 3, 2, 3}, {600, 401, 35, 35, 24}, {600, 401, 20, 20, 14},
    {324, 67, 125, 125, 25}, {111, 424, 88, 22, 88}, {12, 6, 5, 5, 2}, {34, 17, 13, 13, 6}, {44, 22, 37, 37, 18},
    {60, 30, 39, 39, 19}, {68, 34, 33, 33, 16}, {76, 38, 69, 69, 34}, {97, 48, 41, 41, 21}, {102, 51, 25, 25, 12},
    {14, 7, 7, 7, 4}, {1000, 999, 100, 100, 99}, {800, 601, 33, 33, 24}, {800, 601, 100, 100, 75},
    {50, 100, 7, 3, 7}, {40, 20, 100, 40, 20},
};

static const int jpegSizes[][5] = {
    {100, 50, 7, 7, 3}, {416, 675, 166, 103, 166}, {553, 457, 164, 164, 135}, {347, 400, 146, 126, 146},
    {264, 150, 10, 10, 5}, {585, 408, 290, 290, 203}, {72, 322, 69, 16, 69}, {514, 557, 231, 214, 231},
    {649, 371, 134, 134, 76}, {297, 172, 130, 130, 76}, {673, 331, 280, 280, 137}, {696, 78, 69, 69, 7},
    {496, 51, 242, 242, 24}, {163, 490, 234, 77, 234}, {621, 138, 125, 125, 27}, {310, 660, 29, 13, 29},
};

static void checkSizes(CFStringRef type, const int (*sizes)[5], size_t count, const char *name) {
    for (size_t i = 0; i < count; i++) {
        const int *s = sizes[i];
        CGImageSourceRef image = source(s[0], s[1], type, false, 0);
        CGImageRef result = thumbnail(image, s[2], -1);
        CHECK(result != NULL && (int) CGImageGetWidth(result) == s[3] && (int) CGImageGetHeight(result) == s[4],
              "%s %dx%d at %d is %zux%zu, not %dx%d", name, s[0], s[1], s[2], CGImageGetWidth(result),
              CGImageGetHeight(result), s[3], s[4]);
        CGImageRelease(result);
        CFRelease(image);
    }
}

static void checkFormat(CGImageSourceRef image, int maxSide, int transform, int width, int height,
                        CGImageAlphaInfo alpha) {
    CGImageRef result = thumbnail(image, maxSide, transform);
    CHECK(result != NULL && (int) CGImageGetWidth(result) == width && (int) CGImageGetHeight(result) == height &&
          CGImageGetAlphaInfo(result) == alpha,
          "maximum %d transform %d: %zux%zu alpha %d, not %dx%d alpha %d", maxSide, transform,
          CGImageGetWidth(result), CGImageGetHeight(result), (int) CGImageGetAlphaInfo(result), width, height,
          (int) alpha);
    CGImageRelease(result);
}

int main(void) {
    checkSizes(CFSTR("public.png"), pngSizes, sizeof(pngSizes) / sizeof(pngSizes[0]), "PNG");
    checkSizes(CFSTR("public.jpeg"), jpegSizes, sizeof(jpegSizes) / sizeof(jpegSizes[0]), "JPEG");

    CGImageSourceRef opaque = source(40, 20, CFSTR("public.png"), false, 0);
    CGImageRef full = CGImageSourceCreateImageAtIndex(opaque, 0, NULL);
    checkFormat(opaque, 0, -1, 40, 20, CGImageGetAlphaInfo(full));
    checkFormat(opaque, 0, 0, 40, 20, kCGImageAlphaNoneSkipFirst);
    checkFormat(opaque, 10, -1, 10, 5, kCGImageAlphaNoneSkipFirst);
    checkFormat(opaque, 100, -1, 40, 20, kCGImageAlphaNoneSkipFirst);
    CGImageRelease(full);
    CFRelease(opaque);

    CGImageSourceRef seeThrough = source(40, 20, CFSTR("public.png"), true, 0);
    checkFormat(seeThrough, 10, -1, 10, 5, kCGImageAlphaPremultipliedFirst);
    CFRelease(seeThrough);

    // Orientation 6, and the transform option given as a number
    CFStringRef types[] = { CFSTR("public.jpeg"), CFSTR("public.png"), CFSTR("public.tiff") };
    for (int i = 0; i < 3; i++) {
        CGImageSourceRef turned = source(40, 20, types[i], false, 6);
        checkFormat(turned, 0, 1, 20, 40, kCGImageAlphaNoneSkipFirst);
        checkFormat(turned, 10, 1, 5, 10, kCGImageAlphaNoneSkipFirst);
        checkFormat(turned, 10, 0, 10, 5, kCGImageAlphaNoneSkipFirst);
        CFRelease(turned);
    }

    printf("imageio_thumbnail_sizes: %d failures\n", failures);
    return failures ? 1 : 0;
}
