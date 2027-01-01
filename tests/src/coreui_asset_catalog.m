// ARGS: tests/coreui-asset-catalog
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * CoreUI's CUICatalog reading compiled asset catalogs: the fixtures in
 * tests/coreui-asset-catalog (actool output for src/make-xcassets.py, for
 * AppKit and for Mac Catalyst, see the README there). Colors with a dark
 * variant, an image set of three scales, one with a dark variant, a template
 * image set, a PDF that keeps its vector data, a data set, and the errors of
 * a missing or damaged file. Passes on macOS 26.7.3 (x86_64), where the
 * choices were observed. No display needed.
 *
 * Usage: coreui_asset_catalog <fixture directory>
 * Build: clang -framework Foundation -framework CoreGraphics (no ARC); CoreUI is loaded with dlopen.
 */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/message.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct {
    double top, left, bottom, right;
} EdgeInsets;

@interface NSObject (CoreUICatalog)
+ (id)defaultUICatalogForBundle:(NSBundle *)bundle;
- (id)initWithURL:(NSURL *)url error:(NSError **)error;
- (id)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error;
- (NSArray *)allImageNames;
- (NSArray *)appearanceNames;
- (id)colorWithName:(NSString *)name displayGamut:(NSInteger)gamut deviceIdiom:(NSInteger)idiom
     appearanceName:(NSString *)appearanceName;
- (id)imageWithName:(NSString *)name scaleFactor:(double)scale;
- (id)imageWithName:(NSString *)name scaleFactor:(double)scale deviceIdiom:(NSInteger)idiom
     appearanceName:(NSString *)appearanceName;
- (NSArray *)imagesWithName:(NSString *)name;
- (id)namedVectorImageWithName:(NSString *)name scaleFactor:(double)scale displayGamut:(NSInteger)gamut
               layoutDirection:(NSInteger)direction appearanceName:(NSString *)appearanceName;
- (id)dataWithName:(NSString *)name;
- (NSString *)name;
- (NSString *)appearance;
- (CGColorRef)cgColor;
- (NSString *)systemColorName;
- (CGImageRef)image;
- (CGSize)size;
- (BOOL)isTemplate;
- (BOOL)isVectorBased;
- (CGPDFDocumentRef)pdfDocument;
- (NSData *)data;
- (NSString *)utiType;
@end

static int failures;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);   \
            printf(__VA_ARGS__);                          \
            printf("\n");                                 \
            failures++;                                   \
        }                                                 \
    } while (0)

// (-scale is declared with another type by NSDecimalNumber)
static double scaleOf(id rendition) {
    return rendition ? ((double (*)(id, SEL)) objc_msgSend)(rendition, sel_registerName("scale")) : 0;
}

static BOOL near(double a, double b) {
    return fabs(a - b) < 0.01;
}

// The color of the image's middle pixel, as 8-bit sRGB.
static void middlePixel(CGImageRef image, int rgba[4]) {
    unsigned char p[4] = { 0 };
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(p, 1, 1, 8, 4, space,
                                                 (CGBitmapInfo) kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    // Only the middle pixel lands in the 1x1 context.
    CGContextDrawImage(context, CGRectMake(-(double) (w / 2), -(double) (h / 2), w, h), image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    for (int i = 0; i < 4; i++)
        rgba[i] = p[i];
}

static BOOL isColor(CGImageRef image, int r, int g, int b) {
    int p[4];
    if (image == NULL)
        return NO;
    middlePixel(image, p);
    return abs(p[0] - r) < 40 && abs(p[1] - g) < 40 && abs(p[2] - b) < 40 && p[3] > 200;
}

static BOOL colorIs(id color, double r, double g, double b, double a) {
    CGColorRef cg = [color cgColor];
    if (cg == NULL)
        return NO;
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGColorRef converted = CGColorCreateCopyByMatchingToColorSpace(srgb, kCGRenderingIntentDefault, cg, NULL);
    CGColorSpaceRelease(srgb);
    if (converted == NULL)
        return NO;
    const CGFloat *c = CGColorGetComponents(converted);
    BOOL ok = CGColorGetNumberOfComponents(converted) == 4 && near(c[0], r) && near(c[1], g) && near(c[2], b) &&
              near(c[3], a);
    CGColorRelease(converted);
    return ok;
}

static NSString *makeBundle(NSString *car, const char *flavor) {
    NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat: @"CoreUITest-%d-%@.bundle", getpid(), [[car lastPathComponent] stringByDeletingPathExtension]]];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *resources = [dir stringByAppendingPathComponent: @"Contents/Resources"];
    [fm createDirectoryAtPath: resources withIntermediateDirectories: YES attributes: nil error: NULL];
    [fm copyItemAtPath: car toPath: [resources stringByAppendingPathComponent: @"Assets.car"] error: NULL];
    [fm copyItemAtPath: car toPath: [resources stringByAppendingPathComponent: @"Other.car"] error: NULL];
    NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
            [NSString stringWithFormat: @"org.darlinghq.test.coreui.%s", flavor], @"CFBundleIdentifier", @"CoreUITest", @"CFBundleName",
            @"BNDL", @"CFBundlePackageType", nil];
    [info writeToFile: [dir stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
    return dir;
}

static void testCatalog(Class catalogClass, NSString *car, BOOL catalyst) {
    const char *flavor = catalyst ? "catalyst" : "mac";
    NSError *error = nil;
    id catalog = [[catalogClass alloc] initWithURL: [NSURL fileURLWithPath: car] error: &error];
    CHECK(catalog != nil, "%s: initWithURL:error: failed: %s", flavor, [[error description] UTF8String]);
    if (catalog == nil)
        return;

    // The appearances the catalog names.
    NSArray *appearances = [catalog appearanceNames];
    NSString *darkName = catalyst ? @"UIAppearanceDark" : @"NSAppearanceNameDarkAqua";
    NSString *anyName = catalyst ? @"UIAppearanceAny" : @"NSAppearanceNameSystem";
    CHECK([appearances containsObject: darkName], "%s: appearanceNames %s", flavor, [[appearances description] UTF8String]);
    // Every asset, whatever its kind.
    NSArray *images = [catalog allImageNames];
    NSArray *expectedNames = [NSArray arrayWithObjects: @"Blob", @"GrayColor", @"Mask", @"Mood", @"Packed", @"PairColor", @"PlainColor",
                                                        @"Scales", @"Vector", nil];
    CHECK([images isEqualToArray: expectedNames], "%s: allImageNames %s", flavor, [[images description] UTF8String]);

    // Colors: the value made for the appearance asked for, if the catalog has that appearance, else the default
    // one. An asset without a value for an appearance the catalog has gives nothing for it.
    id light = [catalog colorWithName: @"PairColor" displayGamut: 0 deviceIdiom: 0 appearanceName: anyName];
    id dark = [catalog colorWithName: @"PairColor" displayGamut: 0 deviceIdiom: 0 appearanceName: darkName];
    id unlisted = [catalog colorWithName: @"PairColor" displayGamut: 0 deviceIdiom: 0 appearanceName: @"NSAppearanceNameAqua"];
    id otherDark = [catalog colorWithName: @"PairColor" displayGamut: 0 deviceIdiom: 0
                           appearanceName: catalyst ? @"NSAppearanceNameDarkAqua" : @"UIAppearanceDark"];
    CHECK(colorIs(light, 1, 0, 0, 1), "%s: PairColor any is not red", flavor);
    CHECK(colorIs(unlisted, 1, 0, 0, 1), "%s: PairColor for an unlisted appearance is not red", flavor);
    CHECK(colorIs(otherDark, 1, 0, 0, 1), "%s: PairColor for the other framework's dark is not red", flavor);
    CHECK(colorIs(dark, 0, 0, 1, 1), "%s: PairColor dark is not blue", flavor);
    CHECK([[dark appearance] isEqualToString: darkName], "%s: dark appearance %s", flavor, [[dark appearance] UTF8String]);
    CHECK([[light appearance] isEqualToString: anyName], "%s: any appearance %s", flavor, [[light appearance] UTF8String]);
    CHECK([[light name] isEqualToString: @"PairColor"] && [light systemColorName] == nil, "%s: PairColor name", flavor);
    id plain = [catalog colorWithName: @"PlainColor" displayGamut: 0 deviceIdiom: 0 appearanceName: anyName];
    CHECK(colorIs(plain, 0, 0.5, 0, 0.75), "%s: PlainColor", flavor);
    CHECK([catalog colorWithName: @"PlainColor" displayGamut: 0 deviceIdiom: 0 appearanceName: darkName] == nil,
          "%s: PlainColor has a dark value", flavor);
    id gray = [catalog colorWithName: @"GrayColor" displayGamut: 0 deviceIdiom: 0 appearanceName: anyName];
    CHECK(gray != nil && CGColorGetNumberOfComponents([gray cgColor]) == 2 &&
          near(CGColorGetComponents([gray cgColor])[0], 0.25), "%s: GrayColor", flavor);
    CHECK([catalog colorWithName: @"Missing" displayGamut: 0 deviceIdiom: 0 appearanceName: anyName] == nil,
          "%s: a missing color is found", flavor);
    CHECK([catalog colorWithName: @"Scales" displayGamut: 0 deviceIdiom: 0 appearanceName: anyName] == nil,
          "%s: an image set is a color", flavor);

    // Images: the largest rendition up to the scale asked for, else the smallest one. actool keeps only the 1x
    // and 2x renditions for the Mac.
    id one = [catalog imageWithName: @"Scales" scaleFactor: 1];
    id two = [catalog imageWithName: @"Scales" scaleFactor: 2];
    CHECK(one != nil && scaleOf(one) == 1 && CGImageGetWidth([one image]) == 4 && isColor([one image], 255, 0, 0),
          "%s: Scales@1x", flavor);
    CHECK(two != nil && scaleOf(two) == 2 && CGImageGetWidth([two image]) == 8 && isColor([two image], 0, 255, 0) &&
          near([two size].width, 4) && near([two size].height, 4),
          "%s: Scales@2x", flavor);
    CHECK(![one isTemplate] && ![one isVectorBased], "%s: Scales is a template or vector", flavor);
    id three = [catalog imageWithName: @"Scales" scaleFactor: 3];
    CHECK(three != nil && scaleOf(three) == 2 && isColor([three image], 0, 255, 0), "%s: Scales@3x", flavor);
    id between = [catalog imageWithName: @"Scales" scaleFactor: 1.5];
    CHECK(between != nil && scaleOf(between) == 1, "%s: Scales@1.5x has scale %g", flavor, scaleOf(between));
    id small = [catalog imageWithName: @"Scales" scaleFactor: 0.5];
    CHECK(small != nil && scaleOf(small) == 1, "%s: Scales@0.5x has scale %g", flavor, scaleOf(small));
    NSArray *all = [catalog imagesWithName: @"Scales"];
    CHECK([all count] == 2, "%s: imagesWithName: %lu", flavor, (unsigned long) [all count]);
    CHECK([catalog imageWithName: @"Missing" scaleFactor: 1] == nil, "%s: a missing image is found", flavor);
    CHECK([catalog imageWithName: @"PairColor" scaleFactor: 1] == nil, "%s: a color is an image", flavor);
    CHECK([catalog imageWithName: @"Scales" scaleFactor: 1 deviceIdiom: 0 appearanceName: darkName] == nil,
          "%s: Scales has a dark image", flavor);

    id moodLight = [catalog imageWithName: @"Mood" scaleFactor: 2 deviceIdiom: 0 appearanceName: anyName];
    id moodDark = [catalog imageWithName: @"Mood" scaleFactor: 2 deviceIdiom: 0 appearanceName: darkName];
    CHECK(isColor([moodLight image], 255, 255, 0), "%s: Mood light is not yellow", flavor);
    CHECK(isColor([moodDark image], 255, 0, 255), "%s: Mood dark is not magenta", flavor);
    CHECK([[moodDark appearance] isEqualToString: darkName], "%s: Mood dark appearance", flavor);

    id mask = [catalog imageWithName: @"Mask" scaleFactor: 1];
    CHECK(mask != nil && [mask isTemplate], "%s: Mask is not a template", flavor);

    // The PDF of a set that keeps its vector data.
    id vector = [catalog namedVectorImageWithName: @"Vector" scaleFactor: 1 displayGamut: 0 layoutDirection: 0
                                   appearanceName: anyName];
    CHECK(vector != nil && [vector pdfDocument] != NULL && CGPDFDocumentGetNumberOfPages([vector pdfDocument]) == 1,
          "%s: Vector has no PDF document", flavor);
    if (vector != nil && [vector pdfDocument] != NULL) {
        CGRect box = CGPDFPageGetBoxRect(CGPDFDocumentGetPage([vector pdfDocument], 1), kCGPDFMediaBox);
        CHECK(near(box.size.width, 10) && near(box.size.height, 10), "%s: Vector PDF is %gx%g", flavor,
              box.size.width, box.size.height);
    }
    CHECK([catalog namedVectorImageWithName: @"Scales" scaleFactor: 1 displayGamut: 0 layoutDirection: 0
                             appearanceName: anyName] == nil, "%s: a bitmap set has a vector image", flavor);

    // Data.
    id data = [catalog dataWithName: @"Blob"];
    NSData *expected = [@"{\"darling\": \"coreui\"}\n" dataUsingEncoding: NSUTF8StringEncoding];
    CHECK(data != nil && [[data data] isEqualToData: expected], "%s: Blob data", flavor);
    CHECK([[data utiType] isEqualToString: @"public.json"], "%s: Blob type %s", flavor, [[data utiType] UTF8String]);
    // A data set that is stored compressed.
    NSMutableString *lines = [NSMutableString string];
    for (long i = 0; i < 6000; i++)
        [lines appendFormat: @"line %ld of %ld\n", i, i * i % 9973];
    id packed = [catalog dataWithName: @"Packed"];
    CHECK([[packed data] isEqualToData: [lines dataUsingEncoding: NSUTF8StringEncoding]], "%s: Packed data, %lu bytes",
          flavor, (unsigned long) [[packed data] length]);
    CHECK([catalog dataWithName: @"Scales"] == nil && [catalog dataWithName: @"Missing"] == nil,
          "%s: data of another kind or name", flavor);

    // The catalogs of a bundle.
    NSString *bundlePath = makeBundle(car, flavor);
    NSBundle *bundle = [NSBundle bundleWithPath: bundlePath];
    id byBundle = [catalogClass defaultUICatalogForBundle: bundle];
    CHECK(byBundle != nil && byBundle == [catalogClass defaultUICatalogForBundle: bundle],
          "%s: defaultUICatalogForBundle: is not one catalog", flavor);
    CHECK(isColor([[byBundle imageWithName: @"Scales" scaleFactor: 1] image], 255, 0, 0), "%s: bundle catalog image", flavor);
    id named = [[catalogClass alloc] initWithName: @"Other" fromBundle: bundle error: &error];
    CHECK(named != nil && colorIs([named colorWithName: @"PairColor" displayGamut: 0 deviceIdiom: 0 appearanceName: darkName],
                                  0, 0, 1, 1), "%s: initWithName:fromBundle:error:", flavor);
    [named release];
    [[NSFileManager defaultManager] removeItemAtPath: bundlePath error: NULL];
    [catalog release];
}

int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc < 2) {
            fprintf(stderr, "usage: %s <fixture directory>\n", argv[0]);
            return 2;
        }
        dlopen("/System/Library/PrivateFrameworks/CoreUI.framework/CoreUI", RTLD_NOW);
        Class catalogClass = NSClassFromString(@"CUICatalog");
        if (catalogClass == Nil) {
            printf("FAIL: no CUICatalog\n");
            return 1;
        }
        NSString *dir = [NSString stringWithUTF8String: argv[1]];
        testCatalog(catalogClass, [dir stringByAppendingPathComponent: @"Assets-mac.car"], NO);
        testCatalog(catalogClass, [dir stringByAppendingPathComponent: @"Assets-catalyst.car"], YES);

        // Errors: no file, and a file that is not a catalog.
        NSError *error = nil;
        id missing = [[catalogClass alloc] initWithURL: [NSURL fileURLWithPath: @"/nonexistent/Assets.car"] error: &error];
        CHECK(missing == nil && error != nil, "a missing file gives a catalog or no error");
        NSString *junk = [NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat: @"coreui-junk-%d.car", getpid()]];
        [[@"BOMStore but not really" dataUsingEncoding: NSUTF8StringEncoding] writeToFile: junk atomically: YES];
        error = nil;
        id damaged = [[catalogClass alloc] initWithURL: [NSURL fileURLWithPath: junk] error: &error];
        CHECK(damaged == nil, "a damaged file gives a catalog");
        [[NSFileManager defaultManager] removeItemAtPath: junk error: NULL];
        CHECK([catalogClass defaultUICatalogForBundle: [NSBundle bundleWithPath: NSTemporaryDirectory()]] == nil,
              "a bundle without Assets.car has a catalog");
    }
    if (failures == 0)
        printf("PASS\n");
    return failures == 0 ? 0 : 1;
}
