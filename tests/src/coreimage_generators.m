// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics
//
// The generator and gradient filters and images of infinite extent. The
// attributes are the documented ones; the pixel values, extents and the edge
// cases were observed through the public API on macOS 27 and 10.14.4.
#import <CoreImage/CoreImage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
static CIContext *context;
static CGColorSpaceRef srgb;

#define CHECK(condition, ...) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__); \
            printf("\n"); \
            failures++; \
        } \
    } while (0)

static CIColor *color(CGFloat r, CGFloat g, CGFloat b, CGFloat a)
{
    return [CIColor colorWithRed: r green: g blue: b alpha: a];
}

static CIVector *point(CGFloat x, CGFloat y)
{
    return [CIVector vectorWithX: x Y: y];
}

static CIImage *generate(NSString *name, NSDictionary *values)
{
    CIFilter *filter = [CIFilter filterWithName: name];
    [filter setDefaults];
    for (NSString *key in values) {
        [filter setValue: values[key] forKey: key];
    }
    return filter.outputImage;
}

// The pixel at x, y rendered in sRGB, each component within 1.
static void pixel(int line, CIImage *image, int x, int y, int r, int g, int b, int a)
{
    // Rendering leaves the buffer alone where the bounds do not meet the extent.
    uint8_t p[4] = {0, 0, 0, 0};
    [context render: image toBitmap: p rowBytes: 4 bounds: CGRectMake(x, y, 1, 1)
             format: kCIFormatRGBA8 colorSpace: srgb];
    if (image == nil || abs(p[0] - r) > 1 || abs(p[1] - g) > 1 || abs(p[2] - b) > 1 || abs(p[3] - a) > 1) {
        printf("FAIL line %d: (%d, %d) is %d %d %d %d, not %d %d %d %d\n", line, x, y, p[0], p[1], p[2], p[3], r, g, b, a);
        failures++;
    }
}
#define GRAY(image, x, y, v) pixel(__LINE__, image, x, y, v, v, v, 255)
#define RGBA(image, x, y, r, g, b, a) pixel(__LINE__, image, x, y, r, g, b, a)

static void extent(int line, CIImage *image, CGRect expected)
{
    CGRect r = image.extent;
    if (image == nil || !CGRectEqualToRect(r, expected)) {
        printf("FAIL line %d: extent {%g, %g, %g, %g}\n", line, r.origin.x, r.origin.y, r.size.width, r.size.height);
        failures++;
    }
}
#define EXTENT(image, r) extent(__LINE__, image, r)

static void testAttributes(void)
{
    struct {
        NSString *name;
        NSString *keys;
    } filters[] = {
        {@"CIConstantColorGenerator", @"inputColor"},
        {@"CILinearGradient", @"inputPoint0,inputPoint1,inputColor0,inputColor1"},
        {@"CISmoothLinearGradient", @"inputPoint0,inputPoint1,inputColor0,inputColor1"},
        {@"CIRadialGradient", @"inputCenter,inputRadius0,inputRadius1,inputColor0,inputColor1"},
        {@"CIGaussianGradient", @"inputCenter,inputColor0,inputColor1,inputRadius"},
        {@"CIStripesGenerator", @"inputCenter,inputColor0,inputColor1,inputWidth,inputSharpness"},
        {@"CICheckerboardGenerator", @"inputCenter,inputColor0,inputColor1,inputWidth,inputSharpness"},
    };
    for (size_t i = 0; i < sizeof(filters) / sizeof(filters[0]); i++) {
        CIFilter *filter = [CIFilter filterWithName: filters[i].name];
        CHECK(filter != nil, "no %s", filters[i].name.UTF8String);
        CHECK([[filter.inputKeys componentsJoinedByString: @","] isEqual: filters[i].keys], "input keys of %s: %s",
            filters[i].name.UTF8String, [[filter.inputKeys componentsJoinedByString: @","] UTF8String]);
        CHECK([filter.outputKeys isEqual: @[@"outputImage"]], "output keys of %s", filters[i].name.UTF8String);
        NSDictionary *attributes = filter.attributes;
        CHECK([attributes[kCIAttributeFilterName] isEqual: filters[i].name], "filter name attribute");
        for (NSString *key in filter.inputKeys) {
            CHECK(attributes[key][kCIAttributeClass] != nil, "no class of %s", key.UTF8String);
        }
    }

    CIFilter *radial = [CIFilter filterWithName: @"CIRadialGradient"];
    CHECK([[radial valueForKey: @"inputCenter"] isEqual: point(150, 150)], "default center");
    CHECK([[radial valueForKey: @"inputRadius0"] doubleValue] == 5, "default radius0");
    CHECK([[radial valueForKey: @"inputRadius1"] doubleValue] == 100, "default radius1");
    CIColor *first = [radial valueForKey: @"inputColor0"], *second = [radial valueForKey: @"inputColor1"];
    CHECK(first.red == 1 && first.green == 1 && first.blue == 1 && first.alpha == 1, "default color0");
    CHECK(second.red == 0 && second.green == 0 && second.blue == 0 && second.alpha == 1, "default color1");
    CIFilter *stripes = [CIFilter filterWithName: @"CIStripesGenerator"];
    CHECK([[stripes valueForKey: @"inputWidth"] doubleValue] == 80, "default width");
    CHECK([[stripes valueForKey: @"inputSharpness"] doubleValue] == 1, "default sharpness");
    CIFilter *gaussian = [CIFilter filterWithName: @"CIGaussianGradient"];
    CHECK([[gaussian valueForKey: @"inputRadius"] doubleValue] == 300, "default gaussian radius");
    CHECK([(CIColor *)[gaussian valueForKey: @"inputColor1"] alpha] == 0, "default gaussian color1");
    CIFilter *constant = [CIFilter filterWithName: @"CIConstantColorGenerator"];
    first = [constant valueForKey: @"inputColor"];
    CHECK(first.red == 1 && first.green == 0 && first.blue == 0 && first.alpha == 1, "default constant color");
}

static void testGradients(void)
{
    CIColor *black = color(0, 0, 0, 1), *white = color(1, 1, 1, 1), *red = color(1, 0, 0, 1);
    NSDictionary *ramp = @{@"inputPoint0": point(0, 0), @"inputPoint1": point(100, 0),
        @"inputColor0": black, @"inputColor1": white};

    // Blended in linear light and sampled at pixel centres.
    CIImage *image = generate(@"CILinearGradient", ramp);
    EXTENT(image, CGRectInfinite);
    GRAY(image, -5, 0, 0);
    GRAY(image, 0, 0, 16);
    GRAY(image, 24, 7, 136);
    GRAY(image, 49, -300, 187);
    GRAY(image, 99, 0, 254);
    GRAY(image, 150, 0, 255);

    image = generate(@"CISmoothLinearGradient", ramp);
    GRAY(image, 0, 0, 0);
    GRAY(image, 24, 0, 108);
    GRAY(image, 49, 0, 186);
    GRAY(image, 74, 0, 236);
    GRAY(image, 99, 0, 255);

    image = generate(@"CILinearGradient", @{@"inputPoint0": point(0, 0), @"inputPoint1": point(100, 0),
        @"inputColor0": red, @"inputColor1": color(0, 1, 0, 0)});
    RGBA(image, 0, 0, 254, 0, 0, 254);
    RGBA(image, 49, 0, 129, 0, 0, 129);
    RGBA(image, 99, 0, 1, 0, 0, 1);

    NSDictionary *circle = @{@"inputCenter": point(0, 0), @"inputRadius0": @20, @"inputRadius1": @100,
        @"inputColor0": black, @"inputColor1": white};
    image = generate(@"CIRadialGradient", circle);
    EXTENT(image, CGRectInfinite);
    GRAY(image, 0, 0, 0);
    GRAY(image, 39, 0, 135);
    GRAY(image, 79, 0, 224);
    GRAY(image, 99, 0, 254);

    image = generate(@"CIRadialGradient", @{@"inputCenter": point(0, 0), @"inputRadius0": @100, @"inputRadius1": @20,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 0, 0, 255);
    GRAY(image, 59, 0, 189);
    GRAY(image, 150, 0, 0);

    // Equal radii: a disc of the first colour.
    image = generate(@"CIRadialGradient", @{@"inputCenter": point(0, 0), @"inputRadius0": @50, @"inputRadius1": @50,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 48, 0, 0);
    GRAY(image, 50, 0, 255);
    image = generate(@"CIRadialGradient", @{@"inputCenter": point(0, 0), @"inputRadius0": @0, @"inputRadius1": @0,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 0, 0, 255);

    // QUIRK under test: equal points give the second colour everywhere, as macOS 10.14.4 does.
    image = generate(@"CILinearGradient", @{@"inputPoint0": point(10, 10), @"inputPoint1": point(10, 10),
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 0, 0, 255);
    GRAY(image, 20, 20, 255);

    image = generate(@"CIGaussianGradient", @{@"inputCenter": point(0, 0), @"inputRadius": @100,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 9, 0, 44);
    GRAY(image, 24, 0, 108);
    GRAY(image, 49, 0, 186);
    GRAY(image, 99, 0, 255);
    image = generate(@"CIGaussianGradient", @{});
    RGBA(image, 150, 150, 255, 255, 255, 255);
    RGBA(image, 450, 150, 0, 0, 0, 0);
}

static void testExtents(void)
{
    CIColor *clear = color(0, 0, 0, 0), *clearGreen = color(0, 1, 0, 0);

    EXTENT(generate(@"CIGaussianGradient", @{}), CGRectMake(-150, -150, 600, 600));
    EXTENT(generate(@"CIGaussianGradient", @{@"inputCenter": point(10.5, 20.25), @"inputRadius": @2.5}),
        CGRectMake(8, 17, 5, 6));
    EXTENT(generate(@"CIGaussianGradient", @{@"inputRadius": @0}), CGRectInfinite);
    EXTENT(generate(@"CIGaussianGradient", @{@"inputColor1": clearGreen}), CGRectInfinite);
    CHECK(generate(@"CIGaussianGradient", @{@"inputColor0": clear, @"inputColor1": clearGreen}) == nil, "CIGaussianGradient of two clear colours");
    EXTENT(generate(@"CIRadialGradient", @{@"inputColor1": clearGreen}), CGRectMake(50, 50, 200, 200));
    CHECK(generate(@"CIRadialGradient", @{@"inputColor0": clear, @"inputColor1": clear}) == nil, "CIRadialGradient of two clear colours");
    EXTENT(generate(@"CILinearGradient", @{@"inputColor1": clear}), CGRectInfinite);
    CHECK(generate(@"CILinearGradient", @{@"inputColor0": clear, @"inputColor1": clearGreen}) == nil, "CILinearGradient of two clear colours");
    EXTENT(generate(@"CIConstantColorGenerator", @{@"inputColor": clear}), CGRectInfinite);
}

static void testPatterns(void)
{
    CIColor *black = color(0, 0, 0, 1), *white = color(1, 1, 1, 1), *red = color(1, 0, 0, 1);
    CIImage *image = generate(@"CIStripesGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @10,
        @"inputColor0": black, @"inputColor1": white});
    EXTENT(image, CGRectInfinite);
    GRAY(image, 0, 0, 255);
    GRAY(image, 9, 50, 255);
    GRAY(image, 10, 0, 0);
    GRAY(image, -1, 0, 0);

    image = generate(@"CIStripesGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @10, @"inputSharpness": @0,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 0, 0, 200);
    GRAY(image, 2, 0, 237);
    GRAY(image, 9, 0, 200);
    GRAY(image, 10, 0, 174);
    GRAY(image, 15, 0, 21);

    image = generate(@"CIStripesGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @0,
        @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 5, 0, 0);

    image = generate(@"CIStripesGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @10, @"inputSharpness": @0,
        @"inputColor0": red, @"inputColor1": color(0, 1, 0, 0)});
    RGBA(image, 0, 0, 108, 0, 0, 108);
    RGBA(image, 15, 0, 253, 0, 0, 253);

    image = generate(@"CICheckerboardGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @10,
        @"inputColor0": black, @"inputColor1": white});
    EXTENT(image, CGRectInfinite);
    GRAY(image, 5, 5, 0);
    GRAY(image, 15, 5, 255);
    GRAY(image, -5, 5, 255);
    GRAY(image, 15, 15, 0);

    image = generate(@"CICheckerboardGenerator", @{@"inputCenter": point(0, 0), @"inputWidth": @20,
        @"inputSharpness": @0, @"inputColor0": black, @"inputColor1": white});
    GRAY(image, 10, 0, 181);
    GRAY(image, 2, 10, 152);
    GRAY(image, 5, 10, 100);
    GRAY(image, 15, 10, 119);
    GRAY(image, 20, 10, 193);
}

static void testImages(void)
{
    CIImage *red = [CIImage imageWithColor: color(1, 0, 0, 1)];
    CIImage *half = [CIImage imageWithColor: color(0.5, 0.25, 0.75, 0.5)];
    CIImage *green = [CIImage imageWithColor: color(0, 1, 0, 1)];

    EXTENT(red, CGRectInfinite);
    CHECK(CGRectIsInfinite(red.extent), "not infinite");
    RGBA(red, -100000, 70000, 255, 0, 0, 255);
    RGBA(half, 0, 0, 64, 32, 96, 128);
    RGBA([half imageByCompositingOverImage: green], 0, 0, 92, 192, 140, 255);
    EXTENT([half imageByCompositingOverImage: green], CGRectInfinite);

    CIImage *crop = [red imageByCroppingToRect: CGRectMake(2.5, 3.5, 4, 5)];
    EXTENT(crop, CGRectMake(2, 3, 5, 6));
    RGBA(crop, 2, 3, 64, 0, 0, 64);
    RGBA(crop, 3, 4, 255, 0, 0, 255);
    RGBA(crop, 7, 4, 0, 0, 0, 0);
    EXTENT([red imageByCroppingToRect: CGRectInfinite], CGRectInfinite);
    CHECK(CGRectIsNull([red imageByCroppingToRect: CGRectNull].extent), "crop to the null rect");

    CIImage *small = [red imageByCroppingToRect: CGRectMake(2, 3, 4, 5)];
    EXTENT([small imageByApplyingTransform: CGAffineTransformMakeTranslation(10, 20)], CGRectMake(12, 23, 4, 5));
    EXTENT([small imageByApplyingTransform: CGAffineTransformMakeRotation(0.5)], CGRectMake(-3, 3, 7, 7));
    EXTENT([red imageByApplyingTransform: CGAffineTransformMakeRotation(0.5)], CGRectInfinite);
    EXTENT([small imageByCompositingOverImage: [red imageByCroppingToRect: CGRectMake(20, 20, 2, 3)]],
        CGRectMake(2, 3, 20, 20));
    // QUIRK under test: a transform that flattens the plane leaves no image, as on macOS 10.14.4.
    CHECK([red imageByApplyingTransform: CGAffineTransformMakeScale(0, 0)] == nil, "degenerate transform");

    CIFilter *over = [CIFilter filterWithName: @"CISourceOverCompositing"];
    [over setValue: half forKey: kCIInputImageKey];
    [over setValue: green forKey: kCIInputBackgroundImageKey];
    RGBA(over.outputImage, 0, 0, 92, 192, 140, 255);
    CIFilter *cropFilter = [CIFilter filterWithName: @"CICrop"];
    [cropFilter setValue: red forKey: kCIInputImageKey];
    [cropFilter setValue: [CIVector vectorWithX: 1 Y: 2 Z: 3 W: 4] forKey: @"inputRectangle"];
    EXTENT(cropFilter.outputImage, CGRectMake(1, 2, 3, 4));

    CHECK([context createCGImage: red fromRect: CGRectInfinite] == NULL, "a CGImage of an infinite image");
    CHECK([context createCGImage: red fromRect: red.extent] == NULL, "a CGImage of an infinite extent");
    CGImageRef cg = [context createCGImage: red fromRect: CGRectMake(5, 5, 3, 2)];
    CHECK(cg != NULL && CGImageGetWidth(cg) == 3 && CGImageGetHeight(cg) == 2, "a CGImage of a part");
    CGImageRelease(cg);
    cg = [context createCGImage: small fromRect: CGRectMake(0, 0, 10, 10)];
    CHECK(cg != NULL && CGImageGetWidth(cg) == 10 && CGImageGetHeight(cg) == 10, "a CGImage larger than the extent");
    CGImageRelease(cg);

    // Drawing into a CGContext: the part fromRect names goes to inRect, clear outside the extent.
    uint8_t data[12 * 12 * 4] = {0};
    CGContextRef bitmap = CGBitmapContextCreate(data, 12, 12, 8, 48, srgb, kCGImageAlphaPremultipliedLast);
    CIContext *drawing = [CIContext contextWithCGContext: bitmap options: nil];
    [drawing drawImage: red inRect: CGRectMake(0, 0, 12, 12) fromRect: CGRectInfinite];
    CHECK(data[6 * 48 + 6 * 4 + 3] == 0, "an infinite fromRect draws nothing");
    [drawing drawImage: [red imageByCroppingToRect: CGRectMake(0, 0, 4, 4)] inRect: CGRectMake(0, 0, 12, 12)
              fromRect: CGRectMake(-2, -2, 8, 8)];
    CHECK(data[6 * 48 + 6 * 4 + 3] == 255 && data[6 * 48 + 6 * 4] == 255, "the image is not drawn");
    // macOS 27 leaves the rest clear; 10.14.4 fills the whole rectangle for this cropped colour, which is not copied.
    CHECK(data[6 * 48 + 1 * 4 + 3] == 0 && data[6 * 48 + 10 * 4 + 3] == 0, "outside the extent is not clear");
    CGContextRelease(bitmap);
}

int main(void)
{
    @autoreleasepool {
        srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        context = [CIContext contextWithOptions: @{kCIContextUseSoftwareRenderer: @YES}];
        testAttributes();
        testGradients();
        testExtents();
        testPatterns();
        testImages();
    }
    printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
    return failures != 0;
}
