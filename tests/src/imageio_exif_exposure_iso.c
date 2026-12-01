// CFLAGS: -framework ImageIO -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// kCGImagePropertyExifExposureTime and kCGImagePropertyExifISOSpeedRatings, the
// {Exif} dictionary keys for the shutter time and the ISO speed. Each must be a
// non-NULL CFString, differ from the other Exif keys, and have the Exif 2.3 tag
// name as value. The string values are not documented; they are inferred from the
// naming of the neighbouring Exif keys and were not read on macOS. Prints OK, or
// the failures with a non-zero exit status.
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } } while (0)

#define IS_VALUE(name, expected) \
    do { \
        CFStringRef expectedString = CFSTR(expected); \
        CHECK((name) != NULL && CFGetTypeID(name) == CFStringGetTypeID(), #name " is not a CFString"); \
        if ((name) == NULL || !CFEqual((name), expectedString)) { \
            printf("FAIL: %s is not \"%s\"\n", #name, expected); \
            failures++; \
        } \
    } while (0)

int main(void) {
    IS_VALUE(kCGImagePropertyExifExposureTime, "ExposureTime");
    IS_VALUE(kCGImagePropertyExifISOSpeedRatings, "ISOSpeedRatings");

    const CFStringRef exif[] = {
        kCGImagePropertyExifExposureTime, kCGImagePropertyExifISOSpeedRatings,
        kCGImagePropertyExifDateTimeDigitized, kCGImagePropertyExifDateTimeOriginal,
        kCGImagePropertyExifOffsetTimeOriginal, kCGImagePropertyExifUserComment,
        kCGImagePropertyExifPixelXDimension, kCGImagePropertyExifPixelYDimension,
    };
    const int count = sizeof exif / sizeof exif[0];
    for (int i = 0; i < count; i++)
        for (int j = i + 1; j < count; j++)
            CHECK(exif[i] != NULL && exif[j] != NULL && !CFEqual(exif[i], exif[j]), "Exif keys must be pairwise distinct");

    // A dictionary holding both keys must give each value back under its own key.
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
                                                         &kCFTypeDictionaryValueCallBacks);
    double shutter = 0.004;
    int iso = 200;
    CFNumberRef shutterNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &shutter);
    CFNumberRef isoNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &iso);
    CFDictionarySetValue(d, kCGImagePropertyExifExposureTime, shutterNumber);
    CFDictionarySetValue(d, kCGImagePropertyExifISOSpeedRatings, isoNumber);
    CHECK(CFDictionaryGetValue(d, kCGImagePropertyExifExposureTime) == shutterNumber, "ExposureTime lookup");
    CHECK(CFDictionaryGetValue(d, kCGImagePropertyExifISOSpeedRatings) == isoNumber, "ISOSpeedRatings lookup");
    CFRelease(d); CFRelease(shutterNumber); CFRelease(isoNumber);

    if (failures == 0) printf("OK\n");
    return failures != 0;
}
