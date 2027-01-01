// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics
//
// CIColorInvert. The parameter is the documented one; the pixel values and the edge cases were observed on
// macOS 26.7.3 through a CIContext that renders into memory.
#import <CoreImage/CoreImage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

// The colour over all of the plane, inverted, in sRGB; each component within 2 of 255 (premultiplied).
static void color(int line, CGFloat r, CGFloat g, CGFloat b, CGFloat a, int er, int eg, int eb, int ea)
{
    CIContext *context = [CIContext contextWithOptions: nil];
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CIFilter *filter = [CIFilter filterWithName: @"CIColorInvert"];
    [filter setValue: [CIImage imageWithColor: [CIColor colorWithRed: r green: g blue: b alpha: a]] forKey: kCIInputImageKey];
    CIImage *output = [filter outputImage];
    if (output == nil || !CGRectIsInfinite([output extent])) {
        printf("FAIL line %d: no infinite image\n", line);
        failures++;
    }
    uint8_t p[2][4] = {{0}};
    [context render: output toBitmap: p rowBytes: 8 bounds: CGRectMake(-3, 5, 2, 1) format: kCIFormatRGBA8 colorSpace: srgb];
    int expected[4] = {er, eg, eb, ea};
    for (int i = 0; i < 8; i++) {
        if (abs(p[i / 4][i % 4] - expected[i % 4]) > 2) {
            printf("FAIL line %d: %d %d %d %d\n", line, p[i / 4][0], p[i / 4][1], p[i / 4][2], p[i / 4][3]);
            failures++;
            break;
        }
    }
    CGColorSpaceRelease(srgb);
}
#define COLOR(...) color(__LINE__, __VA_ARGS__)

int main(void)
{
    @autoreleasepool {
        CIFilter *filter = [CIFilter filterWithName: @"CIColorInvert"];
        CHECK([filter isKindOfClass: [CIFilter class]]);
        CHECK([[filter name] isEqual: @"CIColorInvert"]);
        CHECK([[filter inputKeys] isEqual: [NSArray arrayWithObject: @"inputImage"]]);
        CHECK([[filter outputKeys] isEqual: [NSArray arrayWithObject: @"outputImage"]]);
        CHECK([filter outputImage] == nil);
        NSDictionary *attributes = [filter attributes];
        CHECK([[attributes objectForKey: kCIAttributeFilterDisplayName] isEqual: @"Color Invert"]);
        CHECK([[attributes objectForKey: kCIAttributeFilterCategories] containsObject: kCICategoryColorEffect]);
        CHECK([[[attributes objectForKey: kCIInputImageKey] objectForKey: kCIAttributeClass] isEqual: @"CIImage"]);

        COLOR(0, 0, 0, 1, 255, 255, 255, 255);
        COLOR(1, 1, 1, 1, 0, 0, 0, 255);
        // the components are inverted as linear ones
        COLOR(64 / 255., 128 / 255., 200 / 255., 1, 249, 229, 174, 255);
        // and the coverage stays
        COLOR(0.25, 0.5, 0.75, 0.5, 125, 115, 92, 128);
        COLOR(0, 0, 0, 0, 0, 0, 0, 0);

        CIImage *part = [[CIImage imageWithColor: [CIColor colorWithRed: 1 green: 0 blue: 0 alpha: 1]]
            imageByCroppingToRect: CGRectMake(2, 3, 4, 5)];
        [filter setValue: part forKey: kCIInputImageKey];
        CHECK(CGRectEqualToRect([[filter outputImage] extent], CGRectMake(2, 3, 4, 5)));
        [filter setValue: [CIImage emptyImage] forKey: kCIInputImageKey];
        CHECK([filter outputImage] != nil);
        [filter setValue: nil forKey: kCIInputImageKey];
        CHECK([filter outputImage] == nil);
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
