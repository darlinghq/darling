// CFLAGS: -framework Accelerate -framework CoreGraphics -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// The Accelerate vImage headers take CGColorConversionInfoRef from CoreGraphics rather than declaring
// a type of their own. The public CoreGraphics header declares it as a pointer to const, so a
// program that holds the reference as a pointer to const CGColorConversionInfo and passes it to
// vImageConverter_CreateWithCGColorConversionInfo has to compile without a diagnostic. The
// diagnostics that would flag a mismatch are made errors in the compile flags below.
//
// Build: cc -Werror=incompatible-pointer-types-discards-qualifiers -Werror=incompatible-pointer-types \
//        -Werror=typedef-redefinition vimage-cgcolorconversioninfo.c -framework Accelerate -framework CoreGraphics
#include <Accelerate/Accelerate.h>
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>

_Static_assert(_Generic((CGColorConversionInfoRef) 0, const struct CGColorConversionInfo *: 1, default: 0),
               "CGColorConversionInfoRef is a pointer to const");

static int failures;

#define CHECK(cond, msg) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, msg); \
            failures++; \
        } \
    } while (0)

int main(void) {
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGColorSpaceRef p3 = CGColorSpaceCreateWithName(kCGColorSpaceDisplayP3);
    CGColorConversionInfoRef info = CGColorConversionInfoCreate(srgb, p3);
    CHECK(info != NULL, "CGColorConversionInfoCreate");

    const struct CGColorConversionInfo *constInfo = info;
    CGColorConversionInfoRef again = constInfo;
    CHECK(again == info, "const pointer converts to the reference without a cast");

    vImage_CGImageFormat format = {
        .bitsPerComponent = 8,
        .bitsPerPixel = 32,
        .colorSpace = srgb,
        .bitmapInfo = (CGBitmapInfo) kCGImageAlphaPremultipliedLast,
        .version = 0,
        .decode = NULL,
        .renderingIntent = kCGRenderingIntentDefault,
    };

    // Passing the reference to the vImage entry point is the compile-time part: the answer itself
    // differs (macOS builds a converter, Darling has no ColorSync), so only the call's type is checked.
    vImage_Error error = kvImageNoError;
    vImageConverterRef converter =
        vImageConverter_CreateWithCGColorConversionInfo(constInfo, &format, &format, NULL, kvImageNoFlags, &error);
    if (converter != NULL)
        vImageConverter_Release(converter);

    if (info != NULL)
        CFRelease(info);
    CGColorSpaceRelease(srgb);
    CGColorSpaceRelease(p3);
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
