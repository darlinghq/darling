// Copyright (C) 2026 Lubos Dolezel
//
// The properties given to CGImageDestinationAddImage are written to JPEG, PNG and TIFF files and read back, and
// CGImageDestinationAddImageFromSource keeps those of the source, changed by the ones given (documented: a value
// of kCFNull removes a property). The values are those macOS 26.7.3 gives back; this test passes there unchanged.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <math.h>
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

static CFMutableDictionaryRef dictionary(void) {
    return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static void setNumber(CFMutableDictionaryRef target, CFStringRef key, double value) {
    CFNumberRef number = value == floor(value)
            ? CFNumberCreate(NULL, kCFNumberIntType, &(int){ (int) value })
            : CFNumberCreate(NULL, kCFNumberDoubleType, &value);
    CFDictionarySetValue(target, key, number);
    CFRelease(number);
}

static CFMutableDictionaryRef group(CFMutableDictionaryRef target, CFStringRef key) {
    CFMutableDictionaryRef result = dictionary();
    CFDictionarySetValue(target, key, result);
    CFRelease(result);
    return result;
}

static CFDictionaryRef fullProperties(void) {
    CFMutableDictionaryRef top = dictionary();
    setNumber(top, kCGImagePropertyOrientation, 6);
    setNumber(top, kCGImagePropertyDPIWidth, 300);
    setNumber(top, kCGImagePropertyDPIHeight, 150);

    CFMutableDictionaryRef tiff = group(top, kCGImagePropertyTIFFDictionary);
    CFDictionarySetValue(tiff, kCGImagePropertyTIFFArtist, CFSTR("An Artist"));
    CFDictionarySetValue(tiff, kCGImagePropertyTIFFMake, CFSTR("MakeCo"));
    CFDictionarySetValue(tiff, kCGImagePropertyTIFFModel, CFSTR("Model 1"));
    CFDictionarySetValue(tiff, kCGImagePropertyTIFFDateTime, CFSTR("2020:01:02 03:04:05"));

    CFMutableDictionaryRef exif = group(top, kCGImagePropertyExifDictionary);
    CFDictionarySetValue(exif, kCGImagePropertyExifDateTimeOriginal, CFSTR("2021:02:03 04:05:06"));
    CFDictionarySetValue(exif, kCGImagePropertyExifUserComment, CFSTR("hello"));
    setNumber(exif, kCGImagePropertyExifExposureTime, 0.008);
    setNumber(exif, kCGImagePropertyExifFNumber, 2.8);
    int iso = 200;
    CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &iso);
    CFArrayRef isoArray = CFArrayCreate(NULL, (const void **) &number, 1, &kCFTypeArrayCallBacks);
    CFDictionarySetValue(exif, kCGImagePropertyExifISOSpeedRatings, isoArray);
    CFRelease(isoArray);
    CFRelease(number);

    CFMutableDictionaryRef gps = group(top, kCGImagePropertyGPSDictionary);
    setNumber(gps, kCGImagePropertyGPSLatitude, 50.0875);
    CFDictionarySetValue(gps, kCGImagePropertyGPSLatitudeRef, CFSTR("N"));
    setNumber(gps, kCGImagePropertyGPSLongitude, 14.4213);
    CFDictionarySetValue(gps, kCGImagePropertyGPSLongitudeRef, CFSTR("E"));
    setNumber(gps, kCGImagePropertyGPSAltitude, 235.5);
    setNumber(gps, kCGImagePropertyGPSAltitudeRef, 0);
    CFDictionarySetValue(gps, kCGImagePropertyGPSTimeStamp, CFSTR("12:34:56"));
    CFDictionarySetValue(gps, kCGImagePropertyGPSDateStamp, CFSTR("2021:02:03"));
    return top;
}

static CGImageRef newImage(void) {
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, 64, 48, 8, 0, space, (CGBitmapInfo) kCGImageAlphaNoneSkipLast);
    CGContextSetRGBFillColor(context, 0.2, 0.4, 0.6, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 64, 48));
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return image;
}

// The image, or the first image of `from`, with these properties.
static CFDataRef written(CFStringRef type, CGImageSourceRef from, CFDictionaryRef properties) {
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(data, type, 1, NULL);
    if (from != NULL) {
        CGImageDestinationAddImageFromSource(destination, from, 0, properties);
    } else {
        CGImageRef image = newImage();
        CGImageDestinationAddImage(destination, image, properties);
        CGImageRelease(image);
    }
    CHECK(CGImageDestinationFinalize(destination), "not written");
    CFRelease(destination);
    return data;
}

static CFDictionaryRef propertiesOf(CFDataRef data) {
    CGImageSourceRef image = CGImageSourceCreateWithData(data, NULL);
    CFDictionaryRef result = CGImageSourceCopyPropertiesAtIndex(image, 0, NULL);
    CFRelease(image);
    return result;
}

static CFTypeRef value(CFDictionaryRef properties, CFStringRef groupKey, CFStringRef key) {
    if (groupKey != NULL)
        properties = CFDictionaryGetValue(properties, groupKey);
    return properties == NULL ? NULL : CFDictionaryGetValue(properties, key);
}

static void expectNumber(CFDictionaryRef properties, CFStringRef groupKey, CFStringRef key, double expected,
                         const char *what) {
    CFTypeRef found = value(properties, groupKey, key);
    if (found != NULL && CFGetTypeID(found) == CFArrayGetTypeID())
        found = CFArrayGetValueAtIndex(found, 0);
    double number = -1e9;
    if (found != NULL && CFGetTypeID(found) == CFNumberGetTypeID())
        CFNumberGetValue(found, kCFNumberDoubleType, &number);
    CHECK(fabs(number - expected) < 1e-5, "%s: number %g, not %g", what, number, expected);
}

static void expectString(CFDictionaryRef properties, CFStringRef groupKey, CFStringRef key, CFStringRef expected,
                         const char *what) {
    CFTypeRef found = value(properties, groupKey, key);
    char text[100] = "(none)";
    if (found != NULL && CFGetTypeID(found) == CFStringGetTypeID())
        CFStringGetCString(found, text, sizeof(text), kCFStringEncodingUTF8);
    CHECK(found != NULL && CFEqual(found, expected), "%s: string %s is wrong", what, text);
}

static void expectFull(CFDictionaryRef p, int orientation, CFStringRef artist, const char *what) {
    CFStringRef tiff = kCGImagePropertyTIFFDictionary, exif = kCGImagePropertyExifDictionary,
            gps = kCGImagePropertyGPSDictionary;
    expectNumber(p, NULL, kCGImagePropertyOrientation, orientation, what);
    expectNumber(p, tiff, kCGImagePropertyTIFFOrientation, orientation, what);
    expectNumber(p, NULL, kCGImagePropertyDPIWidth, 300, what);
    expectNumber(p, NULL, kCGImagePropertyDPIHeight, 150, what);
    expectString(p, tiff, kCGImagePropertyTIFFArtist, artist, what);
    expectString(p, tiff, kCGImagePropertyTIFFMake, CFSTR("MakeCo"), what);
    expectString(p, tiff, kCGImagePropertyTIFFModel, CFSTR("Model 1"), what);
    expectString(p, tiff, kCGImagePropertyTIFFDateTime, CFSTR("2020:01:02 03:04:05"), what);
    expectString(p, exif, kCGImagePropertyExifDateTimeOriginal, CFSTR("2021:02:03 04:05:06"), what);
    expectNumber(p, exif, kCGImagePropertyExifExposureTime, 0.008, what);
    expectNumber(p, exif, kCGImagePropertyExifFNumber, 2.8, what);
    expectNumber(p, exif, kCGImagePropertyExifISOSpeedRatings, 200, what);
}

static void expectPlace(CFDictionaryRef p, const char *what) {
    CFStringRef exif = kCGImagePropertyExifDictionary, gps = kCGImagePropertyGPSDictionary;
    expectString(p, exif, kCGImagePropertyExifUserComment, CFSTR("hello"), what);
    expectNumber(p, gps, kCGImagePropertyGPSLatitude, 50.0875, what);
    expectString(p, gps, kCGImagePropertyGPSLatitudeRef, CFSTR("N"), what);
    expectNumber(p, gps, kCGImagePropertyGPSLongitude, 14.4213, what);
    expectString(p, gps, kCGImagePropertyGPSLongitudeRef, CFSTR("E"), what);
    expectNumber(p, gps, kCGImagePropertyGPSAltitude, 235.5, what);
    expectNumber(p, gps, kCGImagePropertyGPSAltitudeRef, 0, what);
    expectString(p, gps, kCGImagePropertyGPSTimeStamp, CFSTR("12:34:56"), what);
    expectString(p, gps, kCGImagePropertyGPSDateStamp, CFSTR("2021:02:03"), what);
}

int main(void) {
    CFStringRef types[] = { CFSTR("public.jpeg"), CFSTR("public.png"), CFSTR("public.tiff") };
    const char *names[] = { "JPEG", "PNG", "TIFF" };
    CFDictionaryRef full = fullProperties();

    CFMutableDictionaryRef changes = dictionary();
    setNumber(changes, kCGImagePropertyOrientation, 3);
    CFDictionarySetValue(group(changes, kCGImagePropertyTIFFDictionary), kCGImagePropertyTIFFArtist, CFSTR("Other"));
    CFDictionarySetValue(changes, kCGImagePropertyGPSDictionary, kCFNull);
    CFDictionarySetValue(group(changes, kCGImagePropertyExifDictionary), kCGImagePropertyExifUserComment, kCFNull);

    for (int from = 0; from < 3; from++) {
        char what[40];
        CFDataRef data = written(types[from], NULL, full);
        CFDictionaryRef read = propertiesOf(data);
        expectFull(read, 6, CFSTR("An Artist"), names[from]);
        expectPlace(read, names[from]);
        CFRelease(read);

        CGImageSourceRef image = CGImageSourceCreateWithData(data, NULL);
        for (int to = 0; to < 3; to++) {
            snprintf(what, sizeof(what), "%s copied to %s", names[from], names[to]);
            CFDataRef copy = written(types[to], image, NULL);
            read = propertiesOf(copy);
            expectFull(read, 6, CFSTR("An Artist"), what);
            expectPlace(read, what);
            CFRelease(read);
            CFRelease(copy);
        }

        snprintf(what, sizeof(what), "%s copied with changes", names[from]);
        CFDataRef changed = written(types[from], image, changes);
        read = propertiesOf(changed);
        expectFull(read, 3, CFSTR("Other"), what);
        CHECK(CFDictionaryGetValue(read, kCGImagePropertyGPSDictionary) == NULL, "%s: GPS kept", what);
        CHECK(value(read, kCGImagePropertyExifDictionary, kCGImagePropertyExifUserComment) == NULL,
              "%s: user comment kept", what);
        CFRelease(read);
        CFRelease(changed);
        CFRelease(image);
        CFRelease(data);
    }

    printf("imageio_write_properties: %d failures\n", failures);
    return failures ? 1 : 0;
}
