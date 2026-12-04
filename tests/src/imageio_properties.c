// CFLAGS: -framework ImageIO -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// Regression test for ImageIO JFIF, PNG resolution, and TIFF resolution unit
// property key constants. Verifies each constant is a non-NULL CFString with
// the expected string value, that keys within each group are pairwise
// distinct, and that all nine constants round-trip as distinct CFDictionary
// keys.
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond, msg) \
    do { \
        if (!(cond)) { \
            printf("FAIL: %s\n", msg); \
            failures++; \
        } \
    } while (0)

static int isCFString(CFTypeRef value) {
    return value != NULL && CFGetTypeID(value) == CFStringGetTypeID();
}

static void checkValue(const char *name, CFStringRef value, const char *expected) {
    char buf[128] = "";
    if (value == NULL) {
        printf("FAIL: %s is NULL\n", name);
        failures++;
        return;
    }
    if (!isCFString(value)) {
        printf("FAIL: %s is not a CFString\n", name);
        failures++;
        return;
    }
    if (!CFStringGetCString(value, buf, sizeof buf, kCFStringEncodingUTF8) ||
        strcmp(buf, expected) != 0) {
        printf("FAIL: %s is \"%s\", expected \"%s\"\n", name, buf, expected);
        failures++;
    }
    CFStringRef expectedCF = CFStringCreateWithCString(kCFAllocatorDefault, expected, kCFStringEncodingUTF8);
    if (expectedCF == NULL || !CFEqual(value, expectedCF)) {
        printf("FAIL: %s did not CFEqual \"%s\"\n", name, expected);
        failures++;
    }
    if (expectedCF != NULL) {
        CFRelease(expectedCF);
    }
}

#define CHECK_VALUE(name, expected) checkValue(#name, name, expected)

static void checkDistinct(const char *group, const CFStringRef *keys, const char *const *names, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (!isCFString(keys[i])) {
            printf("FAIL: %s is NULL or not a CFString in %s\n", names[i], group);
            failures++;
        }
    }
    for (size_t i = 0; i < count; i++) {
        if (!isCFString(keys[i])) {
            continue;
        }
        for (size_t j = i + 1; j < count; j++) {
            if (isCFString(keys[j]) && CFEqual(keys[i], keys[j])) {
                printf("FAIL: %s and %s collided in %s\n", names[i], names[j], group);
                failures++;
            }
        }
    }
}

int main(void) {
    CHECK_VALUE(kCGImagePropertyJFIFDictionary, "{JFIF}");
    CHECK_VALUE(kCGImagePropertyJFIFVersion, "JFIFVersion");
    CHECK_VALUE(kCGImagePropertyJFIFXDensity, "XDensity");
    CHECK_VALUE(kCGImagePropertyJFIFYDensity, "YDensity");
    CHECK_VALUE(kCGImagePropertyJFIFDensityUnit, "DensityUnit");
    CHECK_VALUE(kCGImagePropertyJFIFIsProgressive, "IsProgressive");
    CHECK_VALUE(kCGImagePropertyPNGXPixelsPerMeter, "XPixelsPerMeter");
    CHECK_VALUE(kCGImagePropertyPNGYPixelsPerMeter, "YPixelsPerMeter");
    CHECK_VALUE(kCGImagePropertyTIFFResolutionUnit, "ResolutionUnit");

    const CFStringRef jfif[] = {
        kCGImagePropertyJFIFVersion,
        kCGImagePropertyJFIFXDensity,
        kCGImagePropertyJFIFYDensity,
        kCGImagePropertyJFIFDensityUnit,
        kCGImagePropertyJFIFIsProgressive,
    };
    const char *const jfifNames[] = {
        "kCGImagePropertyJFIFVersion",
        "kCGImagePropertyJFIFXDensity",
        "kCGImagePropertyJFIFYDensity",
        "kCGImagePropertyJFIFDensityUnit",
        "kCGImagePropertyJFIFIsProgressive",
    };
    checkDistinct("JFIF", jfif, jfifNames, sizeof jfif / sizeof jfif[0]);

    const CFStringRef png[] = {
        kCGImagePropertyPNGXPixelsPerMeter,
        kCGImagePropertyPNGYPixelsPerMeter,
        kCGImagePropertyPNGAuthor,
        kCGImagePropertyPNGDescription,
    };
    const char *const pngNames[] = {
        "kCGImagePropertyPNGXPixelsPerMeter",
        "kCGImagePropertyPNGYPixelsPerMeter",
        "kCGImagePropertyPNGAuthor",
        "kCGImagePropertyPNGDescription",
    };
    checkDistinct("PNG", png, pngNames, sizeof png / sizeof png[0]);

    const CFStringRef tiff[] = {
        kCGImagePropertyTIFFResolutionUnit,
        kCGImagePropertyTIFFXResolution,
        kCGImagePropertyTIFFYResolution,
        kCGImagePropertyTIFFOrientation,
    };
    const char *const tiffNames[] = {
        "kCGImagePropertyTIFFResolutionUnit",
        "kCGImagePropertyTIFFXResolution",
        "kCGImagePropertyTIFFYResolution",
        "kCGImagePropertyTIFFOrientation",
    };
    checkDistinct("TIFF", tiff, tiffNames, sizeof tiff / sizeof tiff[0]);

    const CFStringRef dicts[] = {
        kCGImagePropertyJFIFDictionary,
        kCGImagePropertyPNGDictionary,
        kCGImagePropertyTIFFDictionary,
        kCGImagePropertyExifDictionary,
        kCGImagePropertyGIFDictionary,
        kCGImagePropertyIPTCDictionary,
        kCGImagePropertyGPSDictionary,
        kCGImagePropertyHEICSDictionary,
        kCGImagePropertyRawDictionary,
    };
    const char *const dictNames[] = {
        "kCGImagePropertyJFIFDictionary",
        "kCGImagePropertyPNGDictionary",
        "kCGImagePropertyTIFFDictionary",
        "kCGImagePropertyExifDictionary",
        "kCGImagePropertyGIFDictionary",
        "kCGImagePropertyIPTCDictionary",
        "kCGImagePropertyGPSDictionary",
        "kCGImagePropertyHEICSDictionary",
        "kCGImagePropertyRawDictionary",
    };
    checkDistinct("dictionary", dicts, dictNames, sizeof dicts / sizeof dicts[0]);

    const CFStringRef roundTripKeys[] = {
        kCGImagePropertyJFIFDictionary,
        kCGImagePropertyJFIFVersion,
        kCGImagePropertyJFIFXDensity,
        kCGImagePropertyJFIFYDensity,
        kCGImagePropertyJFIFDensityUnit,
        kCGImagePropertyJFIFIsProgressive,
        kCGImagePropertyPNGXPixelsPerMeter,
        kCGImagePropertyPNGYPixelsPerMeter,
        kCGImagePropertyTIFFResolutionUnit,
    };
    const char *const roundTripNames[] = {
        "kCGImagePropertyJFIFDictionary",
        "kCGImagePropertyJFIFVersion",
        "kCGImagePropertyJFIFXDensity",
        "kCGImagePropertyJFIFYDensity",
        "kCGImagePropertyJFIFDensityUnit",
        "kCGImagePropertyJFIFIsProgressive",
        "kCGImagePropertyPNGXPixelsPerMeter",
        "kCGImagePropertyPNGYPixelsPerMeter",
        "kCGImagePropertyTIFFResolutionUnit",
    };
    enum { roundTripCount = sizeof roundTripKeys / sizeof roundTripKeys[0] };

    CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
        kCFAllocatorDefault, roundTripCount, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CHECK(dict != NULL, "CFDictionaryCreateMutable failed");
    if (dict != NULL) {
        CFNumberRef nums[roundTripCount] = {0};
        CFIndex inserted = 0;
        for (size_t i = 0; i < roundTripCount; i++) {
            int val = 100 + (int)i;
            nums[i] = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &val);
            if (nums[i] == NULL) {
                printf("FAIL: CFNumberCreate failed for %s\n", roundTripNames[i]);
                failures++;
                continue;
            }
            if (!isCFString(roundTripKeys[i])) {
                printf("FAIL: skipping dict insert for invalid %s\n", roundTripNames[i]);
                failures++;
                continue;
            }
            CFDictionarySetValue(dict, roundTripKeys[i], nums[i]);
            inserted++;
        }
        if (CFDictionaryGetCount(dict) != inserted) {
            printf("FAIL: CFDictionary count %ld != inserted %ld\n",
                   (long)CFDictionaryGetCount(dict), (long)inserted);
            failures++;
        }
        for (size_t i = 0; i < roundTripCount; i++) {
            if (nums[i] != NULL && isCFString(roundTripKeys[i])) {
                if (CFDictionaryGetValue(dict, roundTripKeys[i]) != nums[i]) {
                    printf("FAIL: dict lookup mismatch for %s\n", roundTripNames[i]);
                    failures++;
                }
            }
            if (nums[i] != NULL) {
                CFRelease(nums[i]);
            }
        }
        CFRelease(dict);
    }

    if (failures == 0) {
        printf("PASS\n");
    }
    return failures != 0;
}
