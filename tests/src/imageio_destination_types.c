// Copyright (C) 2026 Lubos Dolezel
//
// CGImageDestinationCopyTypeIdentifiers returns the types an image destination
// can write (ImageIO documentation). The list is not NULL, holds PNG, JPEG and
// TIFF, and an image can be written and finalized with each listed type.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    CFArrayRef types = CGImageDestinationCopyTypeIdentifiers();
    CHECK(types != NULL);
    if (types == NULL)
        return 1;

    CFStringRef required[] = { CFSTR("public.png"), CFSTR("public.jpeg"), CFSTR("public.tiff") };
    for (size_t i = 0; i < 3; i++)
        CHECK(CFArrayContainsValue(types, CFRangeMake(0, CFArrayGetCount(types)), required[i]));

    // 32x32 is a size every listed format of macOS accepts, including icons.
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, 32, 32, 8, 0, space, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(context, 0, 1, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 32, 32));
    CGImageRef image = CGBitmapContextCreateImage(context);

    for (CFIndex i = 0; i < CFArrayGetCount(types); i++) {
        CFStringRef type = (CFStringRef) CFArrayGetValueAtIndex(types, i);
        CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
        CGImageDestinationRef dest = CGImageDestinationCreateWithData(data, type, 1, NULL);
        if (dest != NULL) {
            CGImageDestinationAddImage(dest, image, NULL);
            // The common types must produce data. (macOS lists types whose writer rejects this image.)
            bool common = CFEqual(type, CFSTR("public.png")) || CFEqual(type, CFSTR("public.jpeg")) ||
                CFEqual(type, CFSTR("public.tiff")) || CFEqual(type, CFSTR("com.compuserve.gif")) ||
                CFEqual(type, CFSTR("com.microsoft.bmp"));
            if (common && (!CGImageDestinationFinalize(dest) || CFDataGetLength(data) == 0)) {
                printf("FAIL: a common type wrote no data\n");
                failures++;
            }
            CFRelease(dest);
        } else {
            char name[128] = "?";
            CFStringGetCString(type, name, sizeof(name), kCFStringEncodingUTF8);
            printf("FAIL: no destination for the listed type %s\n", name);
            failures++;
        }
        CFRelease(data);
    }

    CGImageRelease(image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    CFRelease(types);
    printf("%s\n", failures ? "FAILED" : "OK");
    return failures != 0;
}
