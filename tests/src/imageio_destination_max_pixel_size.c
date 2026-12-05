// CFLAGS: -framework ImageIO -framework CoreFoundation -framework CoreGraphics
// Copyright (C) 2026 Darling developers
//
// The documented destination pixel bound is checked through both per-image
// and destination-wide properties, including AddImageFromSource.
#include <ImageIO/ImageIO.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void expect(bool condition, const char *name) {
    if (!condition) {
        printf("FAIL: %s\n", name);
        failures++;
    }
}

static CGImageRef makeRGBImage(size_t width, size_t height) {
    size_t length = width * height * 3;
    uint8_t *pixels = malloc(length);
    if (pixels == NULL) return NULL;
    for (size_t i = 0; i < length; i += 3) {
        pixels[i] = 220;
        pixels[i + 1] = 40;
        pixels[i + 2] = 10;
    }

    CFDataRef data = CFDataCreate(kCFAllocatorDefault, pixels, (CFIndex)length);
    free(pixels);
    if (data == NULL) return NULL;
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    CGImageRef image = provider && colorSpace
        ? CGImageCreate(width, height, 8, 24, width * 3, colorSpace,
                        kCGImageAlphaNone, provider, NULL, false,
                        kCGRenderingIntentDefault)
        : NULL;
    if (colorSpace) CGColorSpaceRelease(colorSpace);
    if (provider) CGDataProviderRelease(provider);
    CFRelease(data);
    return image;
}

static CFDictionaryRef maxPixelProperties(int value) {
    CFNumberRef number = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &value);
    const void *keys[] = { kCGImageDestinationImageMaxPixelSize };
    const void *values[] = { number };
    CFDictionaryRef properties = number
        ? CFDictionaryCreate(kCFAllocatorDefault, keys, values, 1,
                             &kCFTypeDictionaryKeyCallBacks,
                             &kCFTypeDictionaryValueCallBacks)
        : NULL;
    if (number) CFRelease(number);
    return properties;
}

static CFDataRef encodeImage(CGImageRef image, CFDictionaryRef destinationProperties,
                             CFDictionaryRef imageProperties, bool throughSource) {
    CFMutableDataRef output = CFDataCreateMutable(kCFAllocatorDefault, 0);
    if (output == NULL) return NULL;
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(
        output, CFSTR("public.png"), 1, NULL);
    if (destination == NULL) {
        CFRelease(output);
        return NULL;
    }
    if (destinationProperties)
        CGImageDestinationSetProperties(destination, destinationProperties);

    if (throughSource) {
        CFDataRef input = encodeImage(image, NULL, NULL, false);
        CGImageSourceRef source = input ? CGImageSourceCreateWithData(input, NULL) : NULL;
        if (source) {
            CGImageDestinationAddImageFromSource(destination, source, 0, imageProperties);
            CFRelease(source);
        }
        if (input) CFRelease(input);
        if (source == NULL) {
            CFRelease(destination);
            CFRelease(output);
            return NULL;
        }
    } else {
        CGImageDestinationAddImage(destination, image, imageProperties);
    }

    bool finalized = CGImageDestinationFinalize(destination);
    CFRelease(destination);
    if (!finalized) {
        CFRelease(output);
        return NULL;
    }
    return output;
}

static bool encodedSizeAtIndex(CFDataRef data, size_t index, size_t *width, size_t *height) {
    CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
    CGImageRef image = source && index < CGImageSourceGetCount(source)
        ? CGImageSourceCreateImageAtIndex(source, index, NULL)
        : NULL;
    bool ok = image != NULL;
    if (ok) {
        *width = CGImageGetWidth(image);
        *height = CGImageGetHeight(image);
    }
    if (image) CGImageRelease(image);
    if (source) CFRelease(source);
    return ok;
}

static bool encodedSize(CFDataRef data, size_t *width, size_t *height) {
    return encodedSizeAtIndex(data, 0, width, height);
}

static CFDataRef encodeTwoImages(CGImageRef first, CGImageRef second,
                                 CFDictionaryRef destinationProperties) {
    CFMutableDataRef output = CFDataCreateMutable(kCFAllocatorDefault, 0);
    if (output == NULL) return NULL;
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(
        output, CFSTR("public.tiff"), 2, NULL);
    if (destination == NULL) {
        CFRelease(output);
        return NULL;
    }
    if (destinationProperties)
        CGImageDestinationSetProperties(destination, destinationProperties);
    CGImageDestinationAddImage(destination, first, NULL);
    CGImageDestinationAddImage(destination, second, NULL);
    bool finalized = CGImageDestinationFinalize(destination);
    CFRelease(destination);
    if (!finalized) {
        CFRelease(output);
        return NULL;
    }
    return output;
}

static void expectEncodedSize(CGImageRef image, CFDictionaryRef destinationProperties,
                              CFDictionaryRef imageProperties, bool throughSource,
                              size_t expectedWidth, size_t expectedHeight,
                              const char *name) {
    CFDataRef data = encodeImage(image, destinationProperties, imageProperties, throughSource);
    size_t width = 0, height = 0;
    bool decoded = data && encodedSize(data, &width, &height);
    expect(decoded && width == expectedWidth && height == expectedHeight, name);
    if (data) CFRelease(data);
}

static bool exportedString(CFStringRef value) {
    return value != NULL && CFGetTypeID(value) == CFStringGetTypeID();
}

static void testFailedAddCanBeFinalized(void) {
    CFMutableDataRef output = CFDataCreateMutable(kCFAllocatorDefault, 0);
    CGImageDestinationRef destination = output
        ? CGImageDestinationCreateWithData(output, CFSTR("public.png"), 1, NULL)
        : NULL;
    if (destination) {
        CGImageDestinationAddImage(destination, NULL, NULL);
        expect(!CGImageDestinationFinalize(destination),
               "failed image addition makes finalization fail");
        expect(!CGImageDestinationFinalize(destination),
               "repeated finalization does not reuse a released encoder");
        CFRelease(destination);
    } else {
        expect(false, "failed-add destination is created");
    }
    if (output) CFRelease(output);
}

int main(void) {
    expect(exportedString(kCGImageDestinationImageMaxPixelSize), "max pixel size key is exported");
    expect(exportedString(kCGImageDestinationOptimizeColorForSharing), "color sharing key is exported");
    expect(exportedString(kCGImageDestinationPreserveGainMap), "gain map key is exported");

    CGImageRef landscape = makeRGBImage(8, 4);
    CGImageRef portrait = makeRGBImage(4, 8);
    CGImageRef small = makeRGBImage(4, 2);
    CGImageRef medium = makeRGBImage(6, 3);
    expect(landscape && portrait && small && medium, "test images are created");
    if (!landscape || !portrait || !small || !medium) return 1;

    CFDictionaryRef limitFour = maxPixelProperties(4);
    CFDictionaryRef limitThree = maxPixelProperties(3);
    CFDictionaryRef limitTwo = maxPixelProperties(2);
    CFDictionaryRef limitEight = maxPixelProperties(8);
    expect(limitFour && limitThree && limitTwo && limitEight, "test properties are created");

    expectEncodedSize(landscape, NULL, limitFour, false, 4, 2,
                      "per-image limit scales a landscape image");
    expectEncodedSize(portrait, NULL, limitFour, false, 2, 4,
                      "per-image limit scales a portrait image");
    expectEncodedSize(small, NULL, limitEight, false, 4, 2,
                      "pixel limit does not enlarge a smaller image");
    expectEncodedSize(landscape, limitThree, NULL, false, 3, 1,
                      "destination-wide limit applies to the image");
    expectEncodedSize(landscape, limitFour, limitTwo, false, 2, 1,
                      "per-image limit overrides destination-wide limit");
    expectEncodedSize(landscape, limitFour, NULL, true, 4, 2,
                      "AddImageFromSource applies the pixel limit");

    CFDataRef twoImages = encodeTwoImages(landscape, medium, limitFour);
    CGImageSourceRef twoImageSource = twoImages
        ? CGImageSourceCreateWithData(twoImages, NULL)
        : NULL;
    size_t firstWidth = 0, firstHeight = 0, secondWidth = 0, secondHeight = 0;
    bool bothImagesScaled = twoImageSource && CGImageSourceGetCount(twoImageSource) == 2 &&
        encodedSizeAtIndex(twoImages, 0, &firstWidth, &firstHeight) &&
        encodedSizeAtIndex(twoImages, 1, &secondWidth, &secondHeight) &&
        firstWidth == 4 && firstHeight == 2 && secondWidth == 4 && secondHeight == 2;
    expect(bothImagesScaled, "destination-wide limit applies to every image");
    if (twoImageSource) CFRelease(twoImageSource);
    if (twoImages) CFRelease(twoImages);

    CFStringRef wrongType = CFSTR("4");
    const void *invalidKeys[] = { kCGImageDestinationImageMaxPixelSize };
    const void *invalidValues[] = { wrongType };
    CFDictionaryRef invalid = CFDictionaryCreate(kCFAllocatorDefault, invalidKeys,
        invalidValues, 1, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    expectEncodedSize(landscape, NULL, invalid, false, 8, 4,
                      "non-number pixel limits preserve the original image");
    if (invalid) CFRelease(invalid);

    testFailedAddCanBeFinalized();

    if (limitFour) CFRelease(limitFour);
    if (limitThree) CFRelease(limitThree);
    if (limitTwo) CFRelease(limitTwo);
    if (limitEight) CFRelease(limitEight);
    CGImageRelease(landscape);
    CGImageRelease(portrait);
    CGImageRelease(small);
    CGImageRelease(medium);

    if (failures == 0) printf("PASS\n");
    return failures != 0;
}
