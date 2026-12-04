// CFLAGS: -framework ImageIO -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// The ImageIO TGA dictionary, the TGA and TIFF compression keys and the
// kCGImageDestinationEmbedThumbnail option exist, are CFStrings and hold the
// strings that follow the naming of the neighbouring constants. The string
// checks compare against what the implementation wrote: inferred, not observed
// on macOS, so they do not pin macOS values.
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *name, CFStringRef value, const char *expected) {
    char buffer[128] = "";
    if (value == NULL || CFGetTypeID(value) != CFStringGetTypeID()) {
        printf("FAIL: %s is NULL or not a CFString\n", name);
        failures++;
        return;
    }
    if (!CFStringGetCString(value, buffer, sizeof buffer, kCFStringEncodingUTF8) || strcmp(buffer, expected) != 0) {
        printf("FAIL: %s is '%s', expected '%s'\n", name, buffer, expected);
        failures++;
    }
}

#define CHECK_NAME(n, v) check(#n, n, v)

int main(void) {
    CHECK_NAME(kCGImagePropertyTGADictionary, "{TGA}");
    CHECK_NAME(kCGImagePropertyTGACompression, "Compression");
    CHECK_NAME(kCGImagePropertyTIFFCompression, "Compression");
    CHECK_NAME(kCGImageDestinationEmbedThumbnail, "kCGImageDestinationEmbedThumbnail");

    if (failures == 0) {
        printf("PASS\n");
    }
    return failures != 0;
}
