// CFLAGS: -framework CoreFoundation -framework CoreGraphics -framework ImageIO
// CGImageDestinationAddAuxiliaryDataInfo: Darling writes no auxiliary data. The destination still finalizes, the file
// holds the one image at its size, and reading it back gives no auxiliary data.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, 6, 4, 8, 6 * 4, space, kCGImageAlphaPremultipliedLast);
    CGImageRef image = CGBitmapContextCreateImage(context);

    UInt8 depth[6 * 4] = { 0 };
    CFDataRef bytes = CFDataCreate(NULL, depth, sizeof(depth));
    const void *keys[] = { kCGImageAuxiliaryDataInfoData };
    const void *values[] = { bytes };
    CFDictionaryRef info = CFDictionaryCreate(NULL, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
                                              &kCFTypeDictionaryValueCallBacks);

    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(data, CFSTR("public.png"), 1, NULL);
    CHECK(destination != NULL);
    CGImageDestinationAddImage(destination, image, NULL);
    // the first call is the one that logs: a NULL type must not crash there
    CGImageDestinationAddAuxiliaryDataInfo(destination, NULL, info);
    CGImageDestinationAddAuxiliaryDataInfo(destination, kCGImageAuxiliaryDataTypeDepth, info);
    CGImageDestinationAddAuxiliaryDataInfo(destination, CFSTR("org.darlinghq.unknown"), info);
    CHECK(CGImageDestinationFinalize(destination));
    // after Finalize, and without a destination, the call does nothing
    CGImageDestinationAddAuxiliaryDataInfo(destination, kCGImageAuxiliaryDataTypeDepth, info);
    CGImageDestinationAddAuxiliaryDataInfo(NULL, kCGImageAuxiliaryDataTypeDepth, info);

    CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
    CHECK(source != NULL && CGImageSourceGetCount(source) == 1);
    CGImageRef decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    CHECK(decoded != NULL && CGImageGetWidth(decoded) == 6 && CGImageGetHeight(decoded) == 4);
    CHECK(CGImageSourceCopyAuxiliaryDataInfoAtIndex(source, 0, kCGImageAuxiliaryDataTypeDepth) == NULL);

    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
