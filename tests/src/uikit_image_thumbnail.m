// Copyright (C) 2026 Lubos Dolezel
//
// -[UIImage imageByPreparingThumbnailOfSize:], with the sizes and formats observed on macOS 26.7.3 (UIKit for Mac),
// where this test passes unchanged.
//
// QUIRK: the longer side of the thumbnail in pixels is the larger side of the size times the scale, rounded up, also
// when that enlarges the image; the other side follows the proportion of the image, rounded down, at least 1.
// QUIRK: the alpha stays of the source's kind, gray becomes RGB, 16 bits per component stay 16.
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static UIImage *image(int width, int height, int bits, CGBitmapInfo info, CGFloat scale, UIImageOrientation orientation)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, bits, 0, space, info);
    CGContextSetRGBFillColor(context, 1, 0.5, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 0, width, height));
    CGImageRef pixels = CGBitmapContextCreateImage(context);
    UIImage *result = [UIImage imageWithCGImage:pixels scale:scale orientation:orientation];
    CGImageRelease(pixels);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return result;
}

static UIImage *opaque(int width, int height, CGFloat scale, UIImageOrientation orientation)
{
    return image(width, height, 8, (CGBitmapInfo)kCGImageAlphaNoneSkipLast, scale, orientation);
}

static void expectPixels(UIImage *thumbnail, size_t width, size_t height, const char *what)
{
    CGImageRef pixels = thumbnail.CGImage;
    CHECK(pixels != NULL && CGImageGetWidth(pixels) == width && CGImageGetHeight(pixels) == height,
          "%s: %zux%zu, not %zux%zu", what, pixels ? CGImageGetWidth(pixels) : 0, pixels ? CGImageGetHeight(pixels) : 0,
          width, height);
}

// Every pixel, the edges too, is covered by the picture.
static void expectCovered(UIImage *thumbnail, const char *what)
{
    CGImageRef pixels = thumbnail.CGImage;
    if (pixels == NULL)
        return;
    size_t width = CGImageGetWidth(pixels), height = CGImageGetHeight(pixels);
    unsigned char *bytes = calloc(width * height, 4);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(bytes, width, height, 8, width * 4, space,
            (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), pixels);
    size_t bad = 0;
    for (size_t i = 0; i < width * height; i++)
        bad += bytes[i * 4] < 250 || bytes[i * 4 + 3] < 250;
    CHECK(bad == 0, "%s: %zu pixels not covered", what, bad);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    free(bytes);
}

int main(void)
{
    @autoreleasepool {
        // width, height, asked width and height, pixels at scale 1
        static const double sizes[][6] = {
            {40, 46, 16, 20.6, 18, 21}, {40, 46, 10, 0, 8, 10}, {40, 46, 100, 100, 86, 100}, {40, 20, 15, 7, 15, 7},
            {20, 40, 15, 7, 7, 15}, {100, 33, 10, 10, 10, 3}, {40, 46, 0.3, 0.3, 1, 1}, {500, 3, 20, 20, 20, 1},
        };
        for (unsigned i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
            UIImage *source = opaque(sizes[i][0], sizes[i][1], 1, UIImageOrientationUp);
            UIImage *thumbnail = [source imageByPreparingThumbnailOfSize:CGSizeMake(sizes[i][2], sizes[i][3])];
            expectPixels(thumbnail, sizes[i][4], sizes[i][5], "size");
            expectCovered(thumbnail, "size");
        }

        const CGSize refused[] = {{0, 0}, {0, -1}, {-1, 0}, {-5, 10}, {NAN, 10}, {10, NAN}, {NAN, NAN}, {INFINITY, 10}};
        for (unsigned i = 0; i < sizeof(refused) / sizeof(refused[0]); i++)
            CHECK([opaque(40, 46, 1, UIImageOrientationUp) imageByPreparingThumbnailOfSize:refused[i]] == nil,
                  "%g x %g gives an image", refused[i].width, refused[i].height);
        CHECK([[UIImage new] imageByPreparingThumbnailOfSize:CGSizeMake(10, 10)] == nil, "an empty image gives one");

        // The stored pixels are scaled; scale and orientation stay
        for (int orientation = 0; orientation < 8; orientation++) {
            UIImage *source = opaque(40, 20, 2, orientation);
            UIImage *thumbnail = [source imageByPreparingThumbnailOfSize:CGSizeMake(15, 7)];
            expectPixels(thumbnail, 30, 15, "scale 2");
            CHECK(thumbnail.scale == 2 && thumbnail.imageOrientation == orientation, "scale %g orientation %d",
                  thumbnail.scale, (int)thumbnail.imageOrientation);
        }

        UIImage *source = opaque(40, 20, 1, UIImageOrientationUp);
        UIImage *template = [source imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
        CHECK([template imageByPreparingThumbnailOfSize:CGSizeMake(10, 10)].renderingMode ==
              UIImageRenderingModeAlwaysTemplate, "rendering mode lost");
        CHECK([source imageByPreparingThumbnailOfSize:CGSizeMake(40, 20)] != source, "the image itself");

        // bits, the source's bitmap info, the thumbnail's alpha
        static const uint32_t formats[][3] = {
            {8, kCGImageAlphaPremultipliedLast, kCGImageAlphaPremultipliedLast},
            {8, kCGImageAlphaPremultipliedFirst, kCGImageAlphaPremultipliedFirst},
            {8, kCGImageAlphaNoneSkipFirst, kCGImageAlphaNoneSkipFirst},
            {8, kCGImageAlphaNoneSkipLast, kCGImageAlphaNoneSkipLast},
            {16, kCGImageAlphaPremultipliedLast, kCGImageAlphaPremultipliedLast},
            {16, kCGImageAlphaNoneSkipLast, kCGImageAlphaNoneSkipLast},
        };
        for (unsigned i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
            CGBitmapInfo info = formats[i][1] | (formats[i][0] == 16 ? kCGBitmapByteOrder16Little : 0);
            UIImage *thumbnail = [image(40, 20, formats[i][0], info, 1, UIImageOrientationUp)
                    imageByPreparingThumbnailOfSize:CGSizeMake(10, 10)];
            CGImageRef pixels = thumbnail.CGImage;
            CHECK(pixels != NULL && CGImageGetAlphaInfo(pixels) == formats[i][2] &&
                  CGImageGetBitsPerComponent(pixels) == formats[i][0], "format %u: alpha %u, %zu bits", i,
                  pixels ? (unsigned)CGImageGetAlphaInfo(pixels) : 99, pixels ? CGImageGetBitsPerComponent(pixels) : 0);
        }

        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block UIImage *later = nil;
        [opaque(40, 46, 1, UIImageOrientationUp) prepareThumbnailOfSize:CGSizeMake(16, 20.6)
                completionHandler:^(UIImage *thumbnail) {
                    later = thumbnail;
                    dispatch_semaphore_signal(done);
                }];
        CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0, "no call");
        expectPixels(later, 18, 21, "completion handler");
    }
    printf("uikit_image_thumbnail: %d failures\n", failures);
    return failures ? 1 : 0;
}
