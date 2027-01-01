// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics
//
// CIGaussianBlur. The parameters and their defaults are the documented ones; the extents, the pixel values and
// the edge cases were observed on macOS 26.7.3 through a CIContext that renders into memory.
#import <CoreImage/CoreImage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static CIContext *context;
static CGColorSpaceRef srgb;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static CIImage *rectangle(CGRect rect, CGFloat r, CGFloat g, CGFloat b, CGFloat a)
{
    return [[CIImage imageWithColor: [CIColor colorWithRed: r green: g blue: b alpha: a]] imageByCroppingToRect: rect];
}

static CIImage *blur(CIImage *image, id radius)
{
    CIFilter *filter = [CIFilter filterWithName: @"CIGaussianBlur"];
    [filter setValue: image forKey: kCIInputImageKey];
    [filter setValue: radius forKey: kCIInputRadiusKey];
    return filter.outputImage;
}

static void extent(int line, CIImage *image, CGRect expected)
{
    CGRect r = image.extent;
    if (image == nil || !CGRectEqualToRect(r, expected)) {
        printf("FAIL line %d: extent {%g, %g, %g, %g}\n", line, r.origin.x, r.origin.y, r.size.width, r.size.height);
        failures++;
    }
}
#define EXTENT(image, x, y, w, h) extent(__LINE__, image, CGRectMake(x, y, w, h))

// Pixels of one row, `step` apart from x on, in sRGB, each component within 2 of 255.
static void row(int line, CIImage *image, int x, int y, int step, int count, const int (*expected)[4])
{
    int width = (count - 1) * step + 1;
    uint8_t *pixels = calloc(width, 4);
    [context render: image toBitmap: pixels rowBytes: width * 4 bounds: CGRectMake(x, y, width, 1)
             format: kCIFormatRGBA8 colorSpace: srgb];
    for (int i = 0; i < count; i++) {
        const uint8_t *p = pixels + i * step * 4;
        for (int c = 0; c < 4; c++) {
            if (abs(p[c] - expected[i][c]) > 2) {
                printf("FAIL line %d: (%d, %d) is %d %d %d %d, not %d %d %d %d\n", line, x + i * step, y, p[0], p[1], p[2],
                       p[3], expected[i][0], expected[i][1], expected[i][2], expected[i][3]);
                failures++;
                break;
            }
        }
    }
    free(pixels);
}

int main(void)
{
    @autoreleasepool {
        context = [CIContext contextWithOptions: @{kCIContextUseSoftwareRenderer: @YES}];
        srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CIFilter *filter = [CIFilter filterWithName: @"CIGaussianBlur"];
        if (filter == nil) {
            printf("FAIL there is no CIGaussianBlur\n");
            return 1;
        }

        NSArray *keys = @[@"inputImage", @"inputRadius"];
        CHECK([filter.inputKeys isEqual: keys]);
        CHECK([filter.outputKeys isEqual: @[@"outputImage"]]);
        CHECK([[filter valueForKey: kCIInputRadiusKey] isEqual: @10]);
        CHECK([filter valueForKey: kCIInputImageKey] == nil && filter.outputImage == nil);
        NSDictionary *attributes = filter.attributes;
        CHECK([attributes[kCIAttributeFilterName] isEqual: @"CIGaussianBlur"]);
        CHECK([attributes[kCIAttributeFilterDisplayName] isEqual: @"Gaussian Blur"]);
        CHECK([attributes[kCIAttributeFilterCategories] containsObject: kCICategoryBlur]);
        CHECK([attributes[kCIInputImageKey][kCIAttributeClass] isEqual: @"CIImage"]);
        CHECK([attributes[kCIInputImageKey][kCIAttributeType] isEqual: kCIAttributeTypeImage]);
        NSDictionary *radius = attributes[kCIInputRadiusKey];
        CHECK([radius[kCIAttributeClass] isEqual: @"NSNumber"] && [radius[kCIAttributeType] isEqual: kCIAttributeTypeScalar]);
        CHECK([radius[kCIAttributeDefault] isEqual: @10] && [radius[kCIAttributeIdentity] isEqual: @0]);
        CHECK([radius[kCIAttributeMin] isEqual: @0] && radius[kCIAttributeMax] == nil);
        CHECK([radius[kCIAttributeSliderMin] isEqual: @0] && [radius[kCIAttributeSliderMax] isEqual: @100]);
        [filter setValue: @3 forKey: kCIInputRadiusKey];
        [filter setDefaults];
        CHECK([[filter valueForKey: kCIInputRadiusKey] isEqual: @10]);

        CIImage *white = rectangle(CGRectMake(0, 0, 20, 10), 1, 1, 1, 1);
        EXTENT(blur(white, @1), -3, -3, 26, 16);
        EXTENT(blur(white, @2), -6, -6, 32, 22);
        EXTENT(blur(white, @5), -15, -15, 50, 40);
        EXTENT(blur(white, @10), -30, -30, 80, 70);
        EXTENT(blur(white, @9.9), -30, -30, 80, 70);
        EXTENT(blur(white, @100), -300, -300, 620, 610);
        EXTENT(blur([white imageByApplyingTransform: CGAffineTransformMakeTranslation(5, -2)], @1), 2, -5, 26, 16);
        // Without a radius that blurs, the image stays as it is.
        EXTENT(blur(white, @0), 0, 0, 20, 10);
        EXTENT(blur(white, @0.1), 0, 0, 20, 10);
        EXTENT(blur(white, @-5), 0, 0, 20, 10);
        EXTENT(blur(white, nil), 0, 0, 20, 10);
        static const int plain[2][4] = {{0, 0, 0, 0}, {255, 255, 255, 255}};
        row(__LINE__, blur(white, @0), -1, 5, 1, 2, plain);
        CHECK(CGRectIsEmpty(blur([CIImage emptyImage], @4).extent));

        // The radius is the standard deviation, and a pixel spreads into squares.
        for (int i = 0; i < 3; i++) {
            double sigma = (double[]) {1, 3, 5}[i];
            float line[21 * 4] = {0};
            [context render: blur(rectangle(CGRectMake(0, 0, 1, 1), 1, 1, 1, 1), @(sigma)) toBitmap: line
                   rowBytes: sizeof(line) bounds: CGRectMake(-10, 0, 21, 1) format: kCIFormatRGBAf colorSpace: NULL];
            for (int x = -10; x <= 10; x++) {
                double middle = erf(0.5 / sigma / M_SQRT2);
                double part = (erf((x + 0.5) / sigma / M_SQRT2) - erf((x - 0.5) / sigma / M_SQRT2)) / 2;
                float alpha = line[(x + 10) * 4 + 3];
                if (fabs(alpha - middle * part) > 0.0006) {
                    printf("FAIL sigma %g, pixel %d: %.5f, not %.5f\n", sigma, x, alpha, middle * part);
                    failures++;
                }
            }
        }

        // Opaque red beside half transparent blue. The mean is taken in linear light, of the premultiplied values.
        CIImage *pair = [rectangle(CGRectMake(0, 0, 20, 40), 1, 0, 0, 1)
            imageByCompositingOverImage: rectangle(CGRectMake(20, 0, 20, 40), 0, 0, 1, 0.5)];
        static const int pairRow[13][4] = {
            {8, 0, 0, 8}, {48, 0, 0, 48}, {140, 0, 0, 140}, {221, 0, 0, 221}, {250, 0, 2, 250}, {249, 0, 32, 251},
            {219, 0, 82, 230}, {150, 0, 120, 185}, {75, 0, 128, 144}, {26, 0, 127, 129}, {2, 0, 124, 124}, {0, 0, 103, 103},
            {0, 0, 57, 57}};
        row(__LINE__, blur(pair, @4), -8, 20, 4, 13, pairRow);

        // An image of infinite extent, also far from the origin and through a transform.
        CIFilter *board = [CIFilter filterWithName: @"CICheckerboardGenerator"];
        [board setValue: [CIVector vectorWithX: 0 Y: 0] forKey: @"inputCenter"];
        [board setValue: @10 forKey: @"inputWidth"];
        CIImage *blurred = blur(board.outputImage, @3);
        CHECK(CGRectEqualToRect(blurred.extent, board.outputImage.extent));
        static const int squares[12] = {196, 211, 223, 230, 234, 234, 230, 223, 211, 196, 178, 159};
        static const int scaled[12] = {204, 226, 234, 226, 204, 169, 133, 117, 133, 169, 204, 226};
        int expected[2][12][4];
        for (int i = 0; i < 12; i++) {
            for (int c = 0; c < 4; c++) {
                expected[0][i][c] = c < 3 ? squares[i] : 255;
                expected[1][i][c] = c < 3 ? scaled[i] : 255;
            }
        }
        row(__LINE__, blurred, 1000, 1005, 1, 12, (const int (*)[4]) expected[0]);
        row(__LINE__, [blurred imageByApplyingTransform: CGAffineTransformMakeScale(0.5, 0.5)], 0, 2, 1, 12,
            (const int (*)[4]) expected[1]);

        // Two blurs add up as the squares of their radii do; a crop shows the same pixels.
        CIImage *twice = [blur(blur(white, @3), @4) imageByCroppingToRect: CGRectMake(-5, 0, 10, 10)];
        CIImage *once = blur(white, @5);
        uint8_t a[10 * 4] = {0}, b[10 * 4] = {0};
        [context render: twice toBitmap: a rowBytes: 40 bounds: CGRectMake(-5, 5, 10, 1) format: kCIFormatRGBA8 colorSpace: srgb];
        [context render: once toBitmap: b rowBytes: 40 bounds: CGRectMake(-5, 5, 10, 1) format: kCIFormatRGBA8 colorSpace: srgb];
        for (int i = 3; i < 40; i += 4) {
            if (a[i] == 0 || abs(a[i] - b[i]) > 2) {
                printf("FAIL twice: pixel %d has alpha %d, not %d\n", i / 4, a[i], b[i]);
                failures++;
            }
        }
        // A radius above 10000 blurs as 10000 does.
        const double huge[] = {1e5, 1e9, INFINITY};
        for (int i = 0; i < 3; i++) {
            CIImage *far = blur(rectangle(CGRectMake(0, 0, 16, 16), 1, 0, 0, 1), @(huge[i]));
            extent(__LINE__, far, CGRectMake(-30000, -30000, 60016, 60016));
            uint8_t pixel[4] = {0, 0, 0, 0};
            [context render: far toBitmap: pixel rowBytes: 4 bounds: CGRectMake(8, 8, 1, 1) format: kCIFormatRGBA8 colorSpace: srgb];
        }
        CGColorSpaceRelease(srgb);
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures != 0;
}
