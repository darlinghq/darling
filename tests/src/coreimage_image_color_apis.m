// Copyright (C) 2027 Lubos Dolezel
//
// The constructors, derived images, properties and geometry of CIImage, and CIColor. The expected values are documented or
// were observed on macOS 10.14.4, 26.7.3 and 27.3 through the public API; what only Darling does is under #ifdef DARLING.

#import <CoreImage/CIImage.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIFilterShape.h>
#import <CoreImage/CIContext.h>
#import <ImageIO/ImageIO.h>
#include <math.h>
#include <stdio.h>

// The guest exposes these selectors even with an older deployment target.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures;

#define EXPECT(condition) do { \
    if (!(condition)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); failures++; } \
} while (0)

static void testColors(CGColorSpaceRef rgb) {
    CIColor *colors[] = {[CIColor blackColor], [CIColor blueColor], [CIColor clearColor], [CIColor cyanColor],
        [CIColor grayColor], [CIColor greenColor], [CIColor magentaColor], [CIColor redColor],
        [CIColor whiteColor], [CIColor yellowColor]};
    const CGFloat expected[][4] = {{0,0,0,1},{0,0,1,1},{0,0,0,0},{0,1,1,1},{.5,.5,.5,1},
        {0,1,0,1},{1,0,1,1},{1,0,0,1},{1,1,1,1},{1,1,0,1}};
    for (size_t i = 0; i < sizeof colors / sizeof colors[0]; i++) {
        CIColor *c = colors[i];
        EXPECT(c != nil && [c red] == expected[i][0] && [c green] == expected[i][1] &&
            [c blue] == expected[i][2] && [c alpha] == expected[i][3]);
    }

    CIColor *explicit = [CIColor colorWithRed: .75 green: .25 blue: .5 alpha: .125 colorSpace: rgb];
    const CGFloat *components = [explicit components];
    EXPECT(components && components[0] == .75 && components[1] == .25 && components[2] == .5 && components[3] == .125);
    EXPECT([explicit colorSpace] && CFEqual([explicit colorSpace], rgb));
    EXPECT([[CIColor colorWithRed: .75 green: .25 blue: .5 colorSpace: rgb] alpha] == 1);
    CIColor *parsed = [CIColor colorWithString: [explicit stringRepresentation]];
    EXPECT([parsed red] == .75 && [parsed green] == .25 && [parsed blue] == .5 && [parsed alpha] == .125);
    EXPECT([[explicit stringRepresentation] isEqualToString: @"0.75 0.25 0.5 0.125"]);
    // string
    static const struct { const char *text; CGFloat r, g, b, a; } strings[] = {
        {"", 0, 0, 0, 1}, {"abc", 0, 0, 0, 1}, {".5", .5, .5, .5, 1}, {"0.5 0.25", .5, .5, .5, .25},
        {"0.5 0.25 1", .5, .25, 1, 1}, {"[0.5 0.25 1 0.5]", .5, .25, 1, .5}, {"(0.5 0.25 1 0.5)", .5, .25, 1, .5},
        {"0.5 0.25 0.125 0.75 1", .5, .25, .125, .75}, {"0.5,0.25,1,0.5", .5, .5, .5, 1}, {" 0.5\t0.25\n1 ", .5, .25, 1, 1},
    };
    for (size_t i = 0; i < sizeof strings / sizeof strings[0]; i++) {
        CIColor *c = [CIColor colorWithString: [NSString stringWithUTF8String: strings[i].text]];
        if (!c || [c red] != strings[i].r || [c green] != strings[i].g || [c blue] != strings[i].b || [c alpha] != strings[i].a) {
            fprintf(stderr, "FAIL string \"%s\": %s\n", strings[i].text, [[c stringRepresentation] UTF8String]);
            failures++;
        }
    }
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    EXPECT([CIColor colorWithRed: 1 green: 1 blue: 1 colorSpace: gray] == nil);
    CGColorSpaceRelease(gray);
    CIColor *a = [[[CIColor alloc] initWithRed: .75 green: .25 blue: .5] autorelease];
    CIColor *b = [[[CIColor alloc] initWithRed: .75 green: .25 blue: .5 alpha: .125] autorelease];
    CIColor *c = [[[CIColor alloc] initWithRed: .75 green: .25 blue: .5 colorSpace: rgb] autorelease];
    CIColor *d = [[[CIColor alloc] initWithRed: .75 green: .25 blue: .5 alpha: .125 colorSpace: rgb] autorelease];
    EXPECT([a alpha] == 1 && [b alpha] == .125 && [c alpha] == 1 && [d alpha] == .125);
    CIColor *copy = [d copy];
    EXPECT([copy blue] == .5);
    [copy release];
    NSData *archive = [NSKeyedArchiver archivedDataWithRootObject: d requiringSecureCoding: YES error: NULL];
    CIColor *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass: [CIColor class] fromData: archive error: NULL];
    EXPECT(decoded && [decoded blue] == .5 && [decoded alpha] == .125);
    EXPECT([decoded colorSpace] && CFEqual([decoded colorSpace], rgb));
    EXPECT([decoded isEqual: d] && [decoded hash] == [d hash] && ![decoded isEqual: c]);
}

static void testExtent(CGColorSpaceRef rgb) {
    CIImage *solids[] = {[CIImage blackImage], [CIImage blueImage], [CIImage clearImage], [CIImage cyanImage],
        [CIImage grayImage], [CIImage greenImage], [CIImage magentaImage], [CIImage redImage],
        [CIImage whiteImage], [CIImage yellowImage]};
    for (size_t i = 0; i < sizeof solids / sizeof solids[0]; i++)
        EXPECT(CGRectIsInfinite([solids[i] extent]));
    EXPECT([[CIImage redImage] isOpaque] && ![[CIImage clearImage] isOpaque]);
    CIImage *empty = [CIImage emptyImage];
    EXPECT(CGRectIsEmpty([[empty imageByClampingToRect: CGRectMake(0,0,2,2)] extent]));
    EXPECT(CGRectIsEmpty([[empty imageByCroppingToRect: CGRectMake(0,0,2,2)] extent]));
    CIImage *red = [CIImage redImage];
    EXPECT(CGRectIsInfinite([[red imageByClampingToRect: CGRectInfinite] extent]));
    CGRect fractional = CGRectMake(.25, .75, 4.5, 2.5);
    CIImage *finite = [red imageByCroppingToRect: fractional];
    EXPECT(CGRectEqualToRect([finite extent], CGRectIntegral(fractional)));
    EXPECT(CGRectIsInfinite([[finite imageByClampingToRect: fractional] extent]));
    EXPECT(CGRectIsInfinite([[finite imageByClampingToExtent] extent]));
    EXPECT(CGRectEqualToRect([[finite definition] extent], [finite extent]));
    CGRect query = CGRectMake(1,1,2,2);
    EXPECT(CGRectEqualToRect([finite regionOfInterestForImage: finite inRect: query], query));
    EXPECT(CGRectEqualToRect([finite regionOfInterestForImage: finite inRect: CGRectInfinite], [finite extent]));
    EXPECT(CGRectIsNull([finite regionOfInterestForImage: finite inRect: CGRectMake(100,100,2,2)]));
    EXPECT([[finite imageByApplyingFilter: @"CIColorInvert"] extent].size.width == [finite extent].size.width);
    EXPECT([finite imageByApplyingFilter: @"NoSuchFilter"] == nil);
    EXPECT(CGRectIsInfinite([[finite imageByCompositingOverImage: red] extent]));
    EXPECT(CGRectEqualToRect([[finite imageByCompositingOverImage: empty] extent], [finite extent]));
    EXPECT(CGRectEqualToRect([[finite imageByApplyingTransform: CGAffineTransformIdentity highQualityDownsample: YES] extent],
        [finite extent]));

    NSMutableDictionary *properties = [NSMutableDictionary dictionaryWithObject: @"probe" forKey: @"Test"];
    CIImage *tagged = [finite imageBySettingProperties: properties];
    [properties removeAllObjects];
    EXPECT([[[tagged properties] objectForKey: @"Test"] isEqual: @"probe"]);
    EXPECT([[finite properties] objectForKey: @"Test"] == nil);
    EXPECT([[[tagged imageBySettingProperties: nil] properties] count] == 1);
    EXPECT([[[tagged imageBySettingProperties: [NSDictionary dictionary]] properties] count] == 0);
    // derived
    CIImage *derived[] = {[tagged imageByCroppingToRect: CGRectMake(1,1,2,2)], [tagged imageByClampingToExtent],
        [tagged imageByApplyingTransform: CGAffineTransformMakeTranslation(3, 4)], [tagged imageByApplyingOrientation: 6],
        [tagged imageByApplyingFilter: @"CIColorInvert"], [tagged imageByApplyingGaussianBlurWithSigma: 1],
        [tagged imageByCompositingOverImage: red]};
    for (size_t i = 0; i < sizeof derived / sizeof derived[0]; i++) {
        if (![[[derived[i] properties] objectForKey: @"Test"] isEqual: @"probe"]) {
            fprintf(stderr, "FAIL derived image %zu has lost its properties\n", i);
            failures++;
        }
    }
    EXPECT([[finite properties] count] == 0 && [finite isOpaque]);
    CIImage *copy = [tagged copy];
    EXPECT([[copy properties] isEqual: [tagged properties]]);
    [copy release];
    CIImage *hdr = [[finite imageBySettingContentHeadroom: 3] imageBySettingContentAverageLightLevel: .25];
    EXPECT([hdr contentHeadroom] == 3 && [hdr contentAverageLightLevel] == .25);
    EXPECT([finite contentHeadroom] != 3);
    EXPECT([[[finite imageByInsertingIntermediate] imageByInsertingIntermediate: NO] imageByInsertingTiledIntermediate] != nil);
    EXPECT([empty autoAdjustmentFilters] != nil);
    NSDictionary *off = [NSDictionary dictionaryWithObjectsAndKeys: [NSNumber numberWithBool: NO],
        kCIImageAutoAdjustEnhance, [NSNumber numberWithBool: NO], kCIImageAutoAdjustRedEye, nil];
    EXPECT([[finite autoAdjustmentFiltersWithOptions: off] count] == 0);
#ifdef DARLING
    EXPECT([finite imageByApplyingGainMap: finite] == nil);
    EXPECT([finite imageByApplyingGainMap: finite headroom: 2] == nil);
    EXPECT(CGRectEqualToRect([[finite imageByColorMatchingColorSpaceToWorkingSpace: rgb] extent], [finite extent]));
    EXPECT(CGRectEqualToRect([[finite imageByColorMatchingWorkingSpaceToColorSpace: rgb] extent], [finite extent]));
#endif
}

// The pixel in the linear working space.
static void getPixel(CIImage *image, CGFloat x, CGFloat y, float pixel[4]) {
    static CIContext *context;
    if (context == nil)
        context = [[CIContext contextWithOptions: nil] retain];
    memset(pixel, 0, 4 * sizeof *pixel);
    [context render: image toBitmap: pixel rowBytes: 16 bounds: CGRectMake(x, y, 1, 1) format: kCIFormatRGBAf colorSpace: NULL];
}

static void expectPixel(CIImage *image, CGFloat x, CGFloat y, const float expected[4], float tolerance, int line) {
    float pixel[4];
    getPixel(image, x, y, pixel);
    for (int i = 0; i < 4; i++) {
        if (fabsf(pixel[i] - expected[i]) > tolerance) {
            fprintf(stderr, "FAIL line %d: %g %g %g %g instead of %g %g %g %g\n", line, pixel[0], pixel[1], pixel[2], pixel[3],
                expected[0], expected[1], expected[2], expected[3]);
            failures++;
            return;
        }
    }
}

// 4 x 3 pixels whose red is the number of the pixel from the top left, in steps of 20 of 255.
static CIImage *grid(void) {
    unsigned char pixels[3][4][4];
    for (int y = 0; y < 3; y++) {
        for (int x = 0; x < 4; x++) {
            pixels[y][x][0] = (y * 4 + x + 1) * 20;
            pixels[y][x][1] = pixels[y][x][2] = 0;
            pixels[y][x][3] = 255;
        }
    }
    // Without a colour space the values are those of the working space.
    return [CIImage imageWithBitmapData: [NSData dataWithBytes: pixels length: sizeof pixels] bytesPerRow: 16
        size: CGSizeMake(4, 3) format: kCIFormatRGBA8 colorSpace: NULL];
}

// orientation
static void testOrientation(void) {
    static const struct { CGAffineTransform t; int width, height, pixels[12]; } expected[] = {
        {{1, 0, 0, 1, 0, 0}, 4, 3, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}},
        {{-1, 0, 0, 1, 4, 0}, 4, 3, {4, 3, 2, 1, 8, 7, 6, 5, 12, 11, 10, 9}},
        {{-1, 0, 0, -1, 4, 3}, 4, 3, {12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1}},
        {{1, 0, 0, -1, 0, 3}, 4, 3, {9, 10, 11, 12, 5, 6, 7, 8, 1, 2, 3, 4}},
        {{0, -1, -1, 0, 3, 4}, 3, 4, {1, 5, 9, 2, 6, 10, 3, 7, 11, 4, 8, 12}},
        {{0, -1, 1, 0, 0, 4}, 3, 4, {9, 5, 1, 10, 6, 2, 11, 7, 3, 12, 8, 4}},
        {{0, 1, 1, 0, 0, 0}, 3, 4, {12, 8, 4, 11, 7, 3, 10, 6, 2, 9, 5, 1}},
        {{0, 1, -1, 0, 3, 0}, 3, 4, {4, 8, 12, 3, 7, 11, 2, 6, 10, 1, 5, 9}},
    };
    CIImage *stored = grid();
    // The same picture away from the origin, and as a computed image.
    CIImage *sources[] = {stored, [stored imageByApplyingTransform: CGAffineTransformMakeTranslation(-3, 5)],
        [[stored imageByApplyingFilter: @"CIColorInvert"] imageByApplyingFilter: @"CIColorInvert"]};
    for (size_t s = 0; s < sizeof sources / sizeof sources[0]; s++) {
        for (int i = 0; i < 8; i++) {
            CGAffineTransform t = [sources[s] imageTransformForOrientation: i + 1];
            CIImage *turned = [sources[s] imageByApplyingCGOrientation: i + 1];
            CGRect extent = CGRectApplyAffineTransform([sources[s] extent], expected[i].t);
            BOOL same = CGAffineTransformEqualToTransform(t, expected[i].t) && CGRectEqualToRect([turned extent], extent) &&
                extent.size.width == expected[i].width && extent.size.height == expected[i].height &&
                CGAffineTransformEqualToTransform(t, [sources[s] imageTransformForCGOrientation: i + 1]);
            for (int p = 0; p < 12; p++) {
                float pixel[4];
                getPixel(turned, extent.origin.x + p % expected[i].width,
                    extent.origin.y + expected[i].height - 1 - p / expected[i].width, pixel);
                same = same && lroundf(pixel[0] * 255 / 20) == expected[i].pixels[p] && pixel[3] == 1;
            }
            if (!same) {
                fprintf(stderr, "FAIL orientation %d of source %zu\n", i + 1, s);
                failures++;
            }
        }
        EXPECT(CGRectEqualToRect([[sources[s] imageByApplyingCGOrientation: 9] extent], [sources[s] extent]));
    }
    EXPECT(CGAffineTransformIsIdentity([[CIImage redImage] imageTransformForOrientation: 6]));
}

static void testPixels(CGColorSpaceRef rgb) {
    // lab: as on macOS 26.7.3. Its a* of strong colours is up to .41 away from the published matrix, which we use.
    static const struct { CGFloat r, g, b, a; float lab[4]; } labs[] = {
        {1, 0, 0, 1, {54.30, 81.08, 69.90, 1}}, {0, 1, 0, 1, {87.83, -78.88, 80.99, 1}},
        {0, 0, 1, 1, {29.60, 68.22, -111.99, 1}}, {1, 1, 1, 1, {100, .05, -.01, 1}},
        {.2, .4, .6, .5, {29.69, -3.59, -26.55, .5}},
    };
    for (size_t i = 0; i < sizeof labs / sizeof labs[0]; i++) {
        CIImage *source = [[CIImage imageWithColor: [CIColor colorWithRed: labs[i].r green: labs[i].g blue: labs[i].b
            alpha: labs[i].a colorSpace: rgb]] imageByCroppingToRect: CGRectMake(0, 0, 2, 2)];
        CIImage *lab = [source imageByConvertingWorkingSpaceToLab];
        float original[4];
        getPixel(source, 0, 0, original);
        expectPixel(lab, 0, 0, labs[i].lab, .45f, __LINE__);
        expectPixel([lab imageByConvertingLabToWorkingSpace], 0, 0, original, .001f, __LINE__);
    }

    // Matching to sRGB applies its curve to the straight components, and back.
    CIImage *half = [[CIImage imageWithBitmapData: [NSData dataWithBytes: (unsigned char[]){64, 64, 64, 128} length: 4]
        bytesPerRow: 4 size: CGSizeMake(1, 1) format: kCIFormatRGBA8 colorSpace: NULL] imageByClampingToExtent];
    const float linear[] = {.251f, .251f, .251f, .502f}, curved[] = {.369f, .369f, .369f, .502f};
    CIImage *matched = [half imageByColorMatchingWorkingSpaceToColorSpace: rgb];
    expectPixel(half, 0, 0, linear, .002f, __LINE__);
    expectPixel(matched, 0, 0, curved, .004f, __LINE__);
    expectPixel([matched imageByColorMatchingColorSpaceToWorkingSpace: rgb], 0, 0, linear, .004f, __LINE__);
    CGColorSpaceRef cmyk = CGColorSpaceCreateDeviceCMYK();
    EXPECT([half imageByColorMatchingWorkingSpaceToColorSpace: cmyk] == nil);
    CGColorSpaceRelease(cmyk);

    // 8-bit sources are read as sRGB, which costs up to .003.
    // Clamping repeats the edge of the rectangle, and what is clear in it stays clear.
    CIImage *picture = grid();
    const float first = 20 / 255.f, clear[4] = {0}, corner[] = {9 * first, 0, 0, 1}, second[] = {6 * first, 0, 0, 1};
    expectPixel([picture imageByClampingToExtent], -50, -50, corner, .004f, __LINE__);
    expectPixel([picture imageByClampingToRect: CGRectMake(1, 1, 1, 1)], 40, -7, second, .004f, __LINE__);
    CIImage *beyond = [picture imageByClampingToRect: CGRectMake(-2, 0, 4, 3)];
    EXPECT(CGRectIsInfinite([beyond extent]));
    expectPixel(beyond, -10, 0, clear, 0, __LINE__);
    EXPECT(CGRectIsEmpty([[picture imageByClampingToRect: CGRectMake(20, 20, 2, 2)] extent]));

    // One and two channels are red and green; missing ones are 0 and the alpha 1.
    const unsigned char bytes[] = {51, 102};
    NSData *data = [NSData dataWithBytes: bytes length: 2];
    const float red[] = {.2f, 0, 0, 1}, both[] = {.2f, .4f, 0, 1};
    expectPixel([CIImage imageWithBitmapData: data bytesPerRow: 1 size: CGSizeMake(1, 2) format: kCIFormatR8 colorSpace: NULL],
        0, 1, red, .002f, __LINE__);
    expectPixel([CIImage imageWithBitmapData: data bytesPerRow: 2 size: CGSizeMake(1, 1) format: kCIFormatRG8 colorSpace: NULL],
        0, 0, both, .002f, __LINE__);
    const float value = .25f, quarter[] = {.25f, 0, 0, 1};
    expectPixel([CIImage imageWithBitmapData: [NSData dataWithBytes: &value length: 4] bytesPerRow: 4 size: CGSizeMake(1, 1)
        format: kCIFormatRf colorSpace: NULL], 0, 0, quarter, .002f, __LINE__);
}

static void testSources(CGColorSpaceRef rgb) {
    const unsigned char pixels[24] = {255,0,0,255,0,255,0,255,0,0,255,255,255,255,0,255,0,255,255,255,255,0,255,255};
    NSData *bytes = [NSData dataWithBytes: pixels length: sizeof pixels];
    CIImage *image = [CIImage imageWithBitmapData: bytes bytesPerRow: 12 size: CGSizeMake(3,2) format: kCIFormatRGBA8 colorSpace: rgb];
    EXPECT(CGRectEqualToRect([image extent], CGRectMake(0,0,3,2)));
    EXPECT([image colorSpace] && CFEqual([image colorSpace], rgb));
    const uint16_t rgba16[] = {65535, 0, 0, 65535};
    CIImage *wide = [CIImage imageWithBitmapData: [NSData dataWithBytes: rgba16 length: sizeof rgba16]
        bytesPerRow: sizeof rgba16 size: CGSizeMake(1,1) format: kCIFormatRGBA16 colorSpace: rgb];
    EXPECT(wide != nil && CGImageGetBitsPerComponent([wide CGImage]) == 16);
    CIImage *badStride = [[CIImage alloc] initWithBitmapData: bytes bytesPerRow: 11 size: CGSizeMake(3,2)
        format: kCIFormatRGBA8 colorSpace: rgb];
    EXPECT(badStride == nil);
    [badStride release];
    EXPECT([CIImage imageWithBitmapData: bytes bytesPerRow: 12 size: CGSizeMake(3,3) format: kCIFormatRGBA8 colorSpace: rgb] == nil);
    EXPECT([CIImage imageWithBitmapData: bytes bytesPerRow: 12 size: CGSizeMake(0,2) format: kCIFormatRGBA8 colorSpace: rgb] == nil);
    EXPECT([CIImage imageWithBitmapData: bytes bytesPerRow: 12 size: CGSizeMake(3,2) format: 0 colorSpace: rgb] == nil);
    EXPECT(CGRectEqualToRect([[CIImage imageWithBitmapData: bytes bytesPerRow: 12 size: CGSizeMake(2.5,1.5)
        format: kCIFormatRGBA8 colorSpace: rgb] extent], CGRectMake(0,0,3,2)));

    CGImageRef cgImage = [image CGImage];
    EXPECT([CIImage imageWithCGImage: cgImage options: nil] != nil);
    CIImage *noSpace = [[[CIImage alloc] initWithCGImage: cgImage
        options: [NSDictionary dictionaryWithObject: [NSNull null] forKey: kCIImageColorSpace]] autorelease];
    EXPECT(noSpace != nil && [noSpace colorSpace] == NULL);
    EXPECT([image url] == nil);

    NSMutableData *png = [NSMutableData data];
    CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef)png, CFSTR("public.png"), 1, NULL);
    EXPECT(destination != NULL);
    if (destination != NULL) {
        CGImageDestinationAddImage(destination, cgImage, NULL);
        EXPECT(CGImageDestinationFinalize(destination));
        CFRelease(destination);
        CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)png, NULL);
        EXPECT([CIImage imageWithCGImageSource: source index: 0 options: nil] != nil);
        CIImage *invalidIndex = [[CIImage alloc] initWithCGImageSource: source index: 1 options: nil];
        EXPECT(invalidIndex == nil);
        [invalidIndex release];
        if (source != NULL)
            CFRelease(source);
        EXPECT([CIImage imageWithData: png] != nil && [CIImage imageWithData: png options: nil] != nil);
        EXPECT([[[CIImage alloc] initWithData: png] autorelease] != nil);
        NSString *file = [NSTemporaryDirectory() stringByAppendingPathComponent: [[NSProcessInfo processInfo] globallyUniqueString]];
        NSURL *url = [NSURL fileURLWithPath: file];
        EXPECT([png writeToURL: url options: NSDataWritingAtomic error: NULL]);
        CIImage *fromURL = [CIImage imageWithContentsOfURL: url];
        EXPECT(fromURL != nil && [[fromURL url] isEqual: url]);
        EXPECT([[fromURL imageByCroppingToRect: CGRectMake(0,0,1,1)] url] == nil);
        EXPECT([[NSFileManager defaultManager] removeItemAtURL: url error: NULL]);

        CIImage *invalidData = [[CIImage alloc] initWithData: [NSData data] options: nil];
        EXPECT(invalidData == nil);
        [invalidData release];
    }

    CGContextRef context = CGBitmapContextCreate(NULL, 3, 2, 8, 0, rgb, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGLayerRef layer = context ? CGLayerCreateWithContext(context, CGSizeMake(3,2), NULL) : NULL;
    EXPECT(layer != NULL);
    if (layer != NULL) {
        EXPECT([CIImage imageWithCGLayer: layer] != nil);
        EXPECT([CIImage imageWithCGLayer: layer options: nil] != nil);
        EXPECT([[[CIImage alloc] initWithCGLayer: layer] autorelease] != nil);
        EXPECT([[[CIImage alloc] initWithCGLayer: layer options: nil] autorelease] != nil);
        CGLayerRelease(layer);
    }
    CGContextRelease(context);

    CVPixelBufferRef buffer = NULL;
    EXPECT(CVPixelBufferCreate(NULL, 3, 2, kCVPixelFormatType_32BGRA, NULL, &buffer) == kCVReturnSuccess);
    if (buffer != NULL) {
        EXPECT([CIImage imageWithCVImageBuffer: buffer] != nil);
        EXPECT([CIImage imageWithCVImageBuffer: buffer options: nil] != nil);
        EXPECT([CIImage imageWithCVPixelBuffer: buffer options: nil] != nil);
        EXPECT([[[CIImage alloc] initWithCVImageBuffer: buffer] autorelease] != nil);
        EXPECT([[[CIImage alloc] initWithCVImageBuffer: buffer options: nil] autorelease] != nil);
        EXPECT([[[[CIImage alloc] initWithCVPixelBuffer: buffer options: nil] autorelease] pixelBuffer] == buffer);
        CVPixelBufferRelease(buffer);
    }
#ifndef __ppc__
    EXPECT([[[CIImage alloc] initWithIOSurface: NULL plane: 0 format: kCIFormatRGBA8 options: nil] autorelease] == nil);
#endif
#ifdef DARLING
    EXPECT([CIImage imageWithDepthData: nil] == nil && [CIImage imageWithDepthData: nil options: nil] == nil);
    EXPECT([[[CIImage alloc] initWithDepthData: nil] autorelease] == nil);
    EXPECT([[[CIImage alloc] initWithDepthData: nil options: nil] autorelease] == nil);
    EXPECT([CIImage imageWithPortaitEffectsMatte: nil] == nil && [CIImage imageWithPortaitEffectsMatte: nil options: nil] == nil);
    EXPECT([[[CIImage alloc] initWithPortaitEffectsMatte: nil] autorelease] == nil);
    EXPECT([[[CIImage alloc] initWithPortaitEffectsMatte: nil options: nil] autorelease] == nil);
    EXPECT([CIImage imageWithSemanticSegmentationMatte: nil] == nil && [CIImage imageWithSemanticSegmentationMatte: nil options: nil] == nil);
    EXPECT([[[CIImage alloc] initWithSemanticSegmentationMatte: nil] autorelease] == nil);
    EXPECT([[[CIImage alloc] initWithSemanticSegmentationMatte: nil options: nil] autorelease] == nil);
    EXPECT([CIImage imageWithMTLTexture: nil options: nil] == nil);
    EXPECT([[[CIImage alloc] initWithMTLTexture: nil options: nil] autorelease] == nil);
    EXPECT([CIImage imageWithTexture: 0 size: CGSizeZero flipped: NO colorSpace: NULL] == nil);
    EXPECT([CIImage imageWithTexture: 0 size: CGSizeZero flipped: NO options: nil] == nil);
    EXPECT([[[CIImage alloc] initWithTexture: 0 size: CGSizeZero flipped: NO colorSpace: NULL] autorelease] == nil);
    EXPECT([[[CIImage alloc] initWithTexture: 0 size: CGSizeZero flipped: NO options: nil] autorelease] == nil);
    EXPECT([image depthData] == nil && [image portraitEffectsMatte] == nil && [image semanticSegmentationMatte] == nil);
    EXPECT([image metalTexture] == nil && [image pixelBuffer] == NULL);
#endif
}

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    CGColorSpaceRef rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    testColors(rgb);
    testExtent(rgb);
    testOrientation();
    testPixels(rgb);
    testSources(rgb);
    CGColorSpaceRelease(rgb);
    [pool drain];
    if (failures == 0)
        puts("PASS CoreImage image and color API");
    return failures != 0;
}
