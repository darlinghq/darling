// CFLAGS: -framework CoreGraphics -framework ImageIO
// Private ImageIO functions that programs link to: scaling an image, and the OFD to PDF conversion.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <string.h>

extern CGImageRef CGImageCreateByScaling(CGImageRef image, size_t width, size_t height);
extern CFDataRef OFDCreatePDFDataFromURL(CFURLRef url);
#ifdef DARLING
// Parameters unknown: Darling's stubs read none.
extern CGImageRef CGImageCreateCopyWithAlphaInfo(void);
extern CFTypeRef CGImageDestinationCopyImageFormats(void);
#endif

static int failures;
#define EXPECT(cond) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", #cond); failures++; } } while (0)

// The samples of one pixel of an image with 8 bits per component.
static uint32_t pixel_at(CGImageRef image, size_t x, size_t y) {
    CFDataRef data = CGDataProviderCopyData(CGImageGetDataProvider(image));
    size_t bytes = CGImageGetBitsPerPixel(image) / 8;
    const uint8_t *p = CFDataGetBytePtr(data) + y * CGImageGetBytesPerRow(image) + x * bytes;
    uint32_t value = 0;
    for (size_t i = 0; i < bytes; i++)
        value = value << 8 | p[i];
    CFRelease(data);
    return value;
}

// Scales a white 4x3 source of the given format and reads the result back.
static void expect_white(CGColorSpaceRef colorSpace, size_t bytes, CGImageAlphaInfo alpha) {
    static uint8_t white[4 * 3 * 4];
    memset(white, 255, sizeof(white));
    CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, white, 4 * 3 * bytes, NULL);
    CGImageRef image = CGImageCreate(4, 3, 8, 8 * bytes, 4 * bytes, colorSpace, (CGBitmapInfo)alpha, provider,
                                     NULL, false, kCGRenderingIntentDefault);
    CGImageRef scaled = CGImageCreateByScaling(image, 8, 6);
    EXPECT(scaled != NULL);
    if (scaled != NULL) {
        EXPECT(CGImageGetWidth(scaled) == 8 && CGImageGetHeight(scaled) == 6);
        EXPECT(CGColorSpaceGetModel(CGImageGetColorSpace(scaled)) == CGColorSpaceGetModel(colorSpace));
        uint32_t all = 0xffffffffu >> (32 - CGImageGetBitsPerPixel(scaled));
        // The unused byte of an opaque 32-bit pixel is not compared.
        uint32_t mask = CGImageGetAlphaInfo(scaled) == kCGImageAlphaNoneSkipLast ? 0xffffff00u : all;
        EXPECT((pixel_at(scaled, 0, 0) & mask) == mask);
        EXPECT((pixel_at(scaled, 4, 3) & mask) == mask);
        CGImageRelease(scaled);
    }
    CGImageRelease(image);
    CGDataProviderRelease(provider);
}

// Scales a white source whose left half is masked away. The mask is ignored, so the result is white everywhere.
static void expect_masked(CGColorSpaceRef rgb, CGColorSpaceRef gray) {
    static uint8_t white[4 * 3 * 4], coverage[4 * 3], drawn[8 * 6 * 4];
    memset(white, 255, sizeof(white));
    for (size_t i = 0; i < sizeof(coverage); i++)
        coverage[i] = i % 4 < 2 ? 0 : 255; // a gray image used as a mask paints where its samples are 1
    CGDataProviderRef pixels = CGDataProviderCreateWithData(NULL, white, sizeof(white), NULL);
    CGDataProviderRef samples = CGDataProviderCreateWithData(NULL, coverage, sizeof(coverage), NULL);
    CGImageRef image = CGImageCreate(4, 3, 8, 32, 16, rgb, (CGBitmapInfo)kCGImageAlphaNoneSkipLast, pixels, NULL,
                                     false, kCGRenderingIntentDefault);
    CGImageRef mask = CGImageCreate(4, 3, 8, 8, 4, gray, (CGBitmapInfo)kCGImageAlphaNone, samples, NULL, false,
                                    kCGRenderingIntentDefault);
    CGImageRef masked = CGImageCreateWithMask(image, mask);
    CGImageRef scaled = CGImageCreateByScaling(masked, 8, 6);
    EXPECT(masked != NULL && scaled != NULL);
    if (scaled != NULL) {
        CGContextRef context = CGBitmapContextCreate(drawn, 8, 6, 8, 32, rgb, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
        CGContextDrawImage(context, CGRectMake(0, 0, 8, 6), scaled);
        size_t white_bytes = 0;
        for (size_t i = 0; i < sizeof(drawn); i++)
            white_bytes += drawn[i] == 255;
        EXPECT(white_bytes == sizeof(drawn));
        CGContextRelease(context);
    }
    CGImageRelease(scaled);
    CGImageRelease(masked);
    CGImageRelease(mask);
    CGImageRelease(image);
    CGDataProviderRelease(samples);
    CGDataProviderRelease(pixels);
}

int main(void) {
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    expect_white(colorSpace, 4, kCGImageAlphaPremultipliedLast);
    expect_white(colorSpace, 4, kCGImageAlphaNoneSkipLast);
    expect_white(gray, 1, kCGImageAlphaNone);
    expect_masked(colorSpace, gray);
    EXPECT(CGImageCreateByScaling(NULL, 8, 6) == NULL);

    CFURLRef url = CFURLCreateWithFileSystemPath(NULL, CFSTR("/etc/hosts"), kCFURLPOSIXPathStyle, false);
    EXPECT(OFDCreatePDFDataFromURL(url) == NULL);

#ifdef DARLING
    EXPECT(CGImageCreateCopyWithAlphaInfo() == NULL);
    EXPECT(CGImageDestinationCopyImageFormats() == NULL);
#endif

    CFRelease(url);
    CGColorSpaceRelease(gray);
    CGColorSpaceRelease(colorSpace);
    if (!failures)
        puts("PASS");
    return failures != 0;
}
