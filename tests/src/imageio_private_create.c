// CFLAGS: -framework CoreGraphics -framework ImageIO
// Private ImageIO functions that programs link to: scaling an image, and the OFD to PDF conversion.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

extern CGImageRef CGImageCreateByScaling(CGImageRef image, size_t width, size_t height);
extern CFDataRef OFDCreatePDFDataFromURL(CFURLRef url);

static int failures;
#define EXPECT(cond) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", #cond); failures++; } } while (0)

int main(void) {
    static uint8_t pixels[4 * 3 * 4];
    for (size_t i = 0; i < sizeof(pixels); i++)
        pixels[i] = 255;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, pixels, sizeof(pixels), NULL);
    CGImageRef image = CGImageCreate(4, 3, 8, 32, 16, colorSpace, (CGBitmapInfo)kCGImageAlphaPremultipliedLast,
                                     provider, NULL, false, kCGRenderingIntentDefault);

    CGImageRef scaled = CGImageCreateByScaling(image, 8, 6);
    EXPECT(scaled != NULL);
    EXPECT(scaled != NULL && CGImageGetWidth(scaled) == 8 && CGImageGetHeight(scaled) == 6);
    EXPECT(scaled != NULL && CGImageGetAlphaInfo(scaled) == kCGImageAlphaPremultipliedLast);
    EXPECT(CGImageCreateByScaling(NULL, 8, 6) == NULL);

    CFURLRef url = CFURLCreateWithFileSystemPath(NULL, CFSTR("/etc/hosts"), kCFURLPOSIXPathStyle, false);
    EXPECT(OFDCreatePDFDataFromURL(url) == NULL);

    CFRelease(url);
    CGImageRelease(scaled);
    CGImageRelease(image);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(colorSpace);
    if (!failures)
        puts("PASS");
    return failures != 0;
}
