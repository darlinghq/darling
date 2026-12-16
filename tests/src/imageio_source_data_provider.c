// Copyright (C) 2026 Lubos Dolezel
//
// CGImageSourceCreateWithDataProvider: a source over a data provider reads the
// image like a source over the same bytes (CGImageSourceCreateWithData), and the
// documented failure result is NULL: for a NULL provider, and for a provider
// whose bytes are not an image in a supported format.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, 6, 4, 8, 0, space, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(context, 0, 1, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 6, 4));
    CGImageRef image = CGBitmapContextCreateImage(context);

    CFMutableDataRef png = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef dest = CGImageDestinationCreateWithData(png, CFSTR("public.png"), 1, NULL);
    CGImageDestinationAddImage(dest, image, NULL);
    CHECK(CGImageDestinationFinalize(dest));
    CFRelease(dest);

    CGDataProviderRef provider = CGDataProviderCreateWithCFData(png);
    CGImageSourceRef source = CGImageSourceCreateWithDataProvider(provider, NULL);
    CHECK(source != NULL);
    if (source != NULL) {
        CHECK(CGImageSourceGetCount(source) == 1);
        CFStringRef type = CGImageSourceGetType(source);
        CHECK(type != NULL && CFEqual(type, CFSTR("public.png")));
        CGImageRef read = CGImageSourceCreateImageAtIndex(source, 0, NULL);
        CHECK(read != NULL && CGImageGetWidth(read) == 6 && CGImageGetHeight(read) == 4);
        if (read != NULL)
            CGImageRelease(read);
        CFRelease(source);
    }
    CGDataProviderRelease(provider);

    // No provider, and a provider of bytes that are not an image.
    CHECK(CGImageSourceCreateWithDataProvider(NULL, NULL) == NULL);
    static const unsigned char junk[] = "this is not an image";
    CGDataProviderRef junkProvider = CGDataProviderCreateWithData(NULL, junk, sizeof junk, NULL);
    CHECK(CGImageSourceCreateWithDataProvider(junkProvider, NULL) == NULL);
    CGDataProviderRelease(junkProvider);

    CFRelease(png);
    CGImageRelease(image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
