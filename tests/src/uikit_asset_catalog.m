// ARGS: tests/coreui-asset-catalog
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UIKit's named assets from a compiled asset catalog: tests/coreui-asset-catalog/Assets-catalyst.car (actool
 * output for src/make-xcassets.py, see the README there) as the Assets.car of a bundle. UIColor colorNamed:
 * with light and dark values, UIImage imageNamed: choosing the scale and the appearance (through the image's
 * UIImageAsset), template and vector image sets, NSDataAsset, and catalog colors and images named in a nib
 * (CatalogViews.nib, ibtool output for src/CatalogViews.xib). An image view and a view with a catalog color
 * follow an override of the user interface style. Passes on macOS 26.7.3 (Mac Catalyst, x86_64), where the
 * expectations were observed. Needs a display.
 *
 * Usage: uikit_asset_catalog <fixture directory>
 * Build: clang -target x86_64-apple-ios14.0-macabi -fobjc-arc -framework UIKit
 */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// NSDataAsset is looked up by name: Darling's UIKit headers do not declare it yet (on macOS the class is in
// UIFoundation; in Darling it is AppKit's, which UIKit loads).
@interface NSObject (CatalogDataAsset)
- (instancetype)initWithName:(NSString *)name bundle:(NSBundle *)bundle;
- (NSData *)data;
- (NSString *)typeIdentifier;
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

static NSString *makeBundle(NSString *fixtures) {
    NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat: @"UIKitCatalog-%d.bundle", getpid()]];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *resources = [dir stringByAppendingPathComponent: @"Contents/Resources"];
    [fm createDirectoryAtPath: resources withIntermediateDirectories: YES attributes: nil error: NULL];
    [fm copyItemAtPath: [fixtures stringByAppendingPathComponent: @"Assets-catalyst.car"]
                toPath: [resources stringByAppendingPathComponent: @"Assets.car"] error: NULL];
    [fm copyItemAtPath: [fixtures stringByAppendingPathComponent: @"CatalogViews.nib"]
                toPath: [resources stringByAppendingPathComponent: @"CatalogViews.nib"] error: NULL];
    NSDictionary *info = @{ @"CFBundleIdentifier": @"org.darlinghq.test.uikit-catalog", @"CFBundleName": @"UIKitCatalog",
                            @"CFBundlePackageType": @"BNDL" };
    [info writeToFile: [dir stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
    return dir;
}

// The color of the middle pixel of the pixels, as 8-bit sRGB.
static BOOL pixelsAre(CGImageRef image, int r, int g, int b) {
    if (image == NULL)
        return NO;
    unsigned char p[4] = { 0 };
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(p, 1, 1, 8, 4, space,
                                                 (CGBitmapInfo) kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    CGContextDrawImage(context, CGRectMake(-(double) (w / 2), -(double) (h / 2), w, h), image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return abs(p[0] - r) < 40 && abs(p[1] - g) < 40 && abs(p[2] - b) < 40 && p[3] > 200;
}

static BOOL rgba(UIColor *color, CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    CGFloat cr, cg, cb, ca;
    if (color == nil || ![color getRed: &cr green: &cg blue: &cb alpha: &ca])
        return NO;
    return fabs(cr - r) < 0.02 && fabs(cg - g) < 0.02 && fabs(cb - b) < 0.02 && fabs(ca - a) < 0.02;
}

// The views need an application: the rest of the test runs once it has launched. UIApplicationMain never
// returns, so the test exits from here.
static NSString *bundlePath;
static NSBundle *catalogBundle;
static UIImage *moodLightImage;
static UIColor *catalogColor;

@interface CatalogAppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation CatalogAppDelegate {
    UIWindow *window;
}

// Lets the window take in a change of its traits: views update on the next layout pass.
- (void)settle {
    [window layoutIfNeeded];
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.2]];
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    UITraitCollection *light = [UITraitCollection traitCollectionWithUserInterfaceStyle: UIUserInterfaceStyleLight];
    UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle: UIUserInterfaceStyleDark];
        // An image view shows the variant for its traits, and follows a change of style.
        window = [[UIWindow alloc] initWithFrame: CGRectMake(0, 0, 100, 100)];
        UIImageView *imageView = [[UIImageView alloc] initWithImage: moodLightImage];
        UIView *colored = [[UIView alloc] initWithFrame: CGRectMake(0, 0, 10, 10)];
        [colored setBackgroundColor: catalogColor];
        [window addSubview: imageView];
        [window addSubview: colored];
        [window makeKeyAndVisible];
        [window setOverrideUserInterfaceStyle: UIUserInterfaceStyleLight];
        [self settle];
        CGColorRef background = [[colored layer] backgroundColor];
        CHECK(pixelsAre((__bridge CGImageRef) [[imageView layer] contents], 255, 255, 0), "image view light is not yellow");
        CHECK(background && rgba([UIColor colorWithCGColor: background], 1, 0, 0, 1), "view light is not red");
        [window setOverrideUserInterfaceStyle: UIUserInterfaceStyleDark];
        [self settle];
        background = [[colored layer] backgroundColor];
        CHECK(pixelsAre((__bridge CGImageRef) [[imageView layer] contents], 255, 0, 255), "image view dark is not magenta");
        CHECK(background && rgba([UIColor colorWithCGColor: background], 0, 0, 1, 1), "view dark is not blue");
        [window setOverrideUserInterfaceStyle: UIUserInterfaceStyleLight];
        [self settle];
        CHECK(pixelsAre((__bridge CGImageRef) [[imageView layer] contents], 255, 255, 0), "image view back to light");

        // A nib naming catalog colors and an image.
        UINib *nib = [UINib nibWithNibName: @"CatalogViews" bundle: catalogBundle];
        NSArray *objects = [nib instantiateWithOwner: nil options: nil];
        UIView *root = [objects firstObject];
        CHECK([root isKindOfClass: [UIView class]], "nib has no view");
        UIImageView *nibImage = nil;
        UILabel *nibLabel = nil;
        for (UIView *view in [root subviews]) {
            if ([view isKindOfClass: [UIImageView class]])
                nibImage = (UIImageView *) view;
            if ([view isKindOfClass: [UILabel class]])
                nibLabel = (UILabel *) view;
        }
        CHECK(rgba([[root backgroundColor] resolvedColorWithTraitCollection: light], 1, 0, 0, 1) &&
              rgba([[root backgroundColor] resolvedColorWithTraitCollection: dark], 0, 0, 1, 1),
              "nib view background is not PairColor");
        CHECK(rgba([[nibLabel textColor] resolvedColorWithTraitCollection: light], 0, 0.5, 0, 0.75),
              "nib label color is not PlainColor");
        CHECK([nibImage image] != nil && CGSizeEqualToSize([[nibImage image] size], CGSizeMake(4, 4)), "nib image");
        [[NSFileManager defaultManager] removeItemAtPath: bundlePath error: NULL];
    if (failures == 0)
        printf("PASS\n");
    exit(failures == 0 ? 0 : 1);
    return YES;
}

@end

int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc < 2) {
            fprintf(stderr, "usage: %s <fixture directory>\n", argv[0]);
            return 2;
        }
        bundlePath = makeBundle([NSString stringWithUTF8String: argv[1]]);
        NSBundle *bundle = [NSBundle bundleWithPath: bundlePath];
        UITraitCollection *light = [UITraitCollection traitCollectionWithUserInterfaceStyle: UIUserInterfaceStyleLight];
        UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle: UIUserInterfaceStyleDark];
        UITraitCollection *scale1 = [UITraitCollection traitCollectionWithDisplayScale: 1];
        UITraitCollection *scale2 = [UITraitCollection traitCollectionWithDisplayScale: 2];
        UITraitCollection *dark2 = [UITraitCollection traitCollectionWithTraitsFromCollections: @[ dark, scale2 ]];
        UITraitCollection *light2 = [UITraitCollection traitCollectionWithTraitsFromCollections: @[ light, scale2 ]];

        // Colors: a color with a dark value follows the user interface style it is resolved for.
        UIColor *pair = [UIColor colorNamed: @"PairColor" inBundle: bundle compatibleWithTraitCollection: nil];
        CHECK(pair != nil, "PairColor not found");
        CHECK(rgba([pair resolvedColorWithTraitCollection: light], 1, 0, 0, 1), "PairColor light is not red");
        CHECK(rgba([pair resolvedColorWithTraitCollection: dark], 0, 0, 1, 1), "PairColor dark is not blue");
        UIColor *pairDark = [UIColor colorNamed: @"PairColor" inBundle: bundle compatibleWithTraitCollection: dark];
        CHECK(rgba([pairDark resolvedColorWithTraitCollection: light], 1, 0, 0, 1) &&
              rgba([pairDark resolvedColorWithTraitCollection: dark], 0, 0, 1, 1),
              "PairColor for dark traits does not follow the style");
        UIColor *plain = [UIColor colorNamed: @"PlainColor" inBundle: bundle compatibleWithTraitCollection: nil];
        CHECK(rgba([plain resolvedColorWithTraitCollection: light], 0, 0.5, 0, 0.75) &&
              rgba([plain resolvedColorWithTraitCollection: dark], 0, 0.5, 0, 0.75), "PlainColor");
        CGFloat white = -1, alpha = -1;
        UIColor *gray = [UIColor colorNamed: @"GrayColor" inBundle: bundle compatibleWithTraitCollection: nil];
        CHECK([[gray resolvedColorWithTraitCollection: light] getWhite: &white alpha: &alpha] && fabs(white - 0.25) < 0.02 &&
              fabs(alpha - 1) < 0.02, "GrayColor white %g alpha %g", white, alpha);
        CHECK([UIColor colorNamed: @"Missing" inBundle: bundle compatibleWithTraitCollection: nil] == nil, "Missing color found");
        CHECK([UIColor colorNamed: @"Scales" inBundle: bundle compatibleWithTraitCollection: nil] == nil, "image set is a color");
        CHECK([UIColor colorNamed: @"PairColor"] == nil, "PairColor found in the main bundle");

        // Images: the scale of the traits (the largest one up to it).
        UIImage *one = [UIImage imageNamed: @"Scales" inBundle: bundle compatibleWithTraitCollection: scale1];
        UIImage *two = [UIImage imageNamed: @"Scales" inBundle: bundle compatibleWithTraitCollection: scale2];
        UIImage *three = [UIImage imageNamed: @"Scales" inBundle: bundle
                compatibleWithTraitCollection: [UITraitCollection traitCollectionWithDisplayScale: 3]];
        CHECK(one != nil && [one scale] == 1 && CGSizeEqualToSize([one size], CGSizeMake(4, 4)) &&
              pixelsAre([one CGImage], 255, 0, 0), "Scales@1x scale %g", [one scale]);
        CHECK(two != nil && [two scale] == 2 && CGSizeEqualToSize([two size], CGSizeMake(4, 4)) &&
              pixelsAre([two CGImage], 0, 255, 0), "Scales@2x scale %g", [two scale]);
        CHECK(three != nil && [three scale] == 2 && pixelsAre([three CGImage], 0, 255, 0), "Scales@3x scale %g", [three scale]);
        CHECK([one renderingMode] == UIImageRenderingModeAutomatic, "Scales rendering mode %ld", (long) [one renderingMode]);
        CHECK([UIImage imageNamed: @"Missing" inBundle: bundle compatibleWithTraitCollection: nil] == nil, "Missing image found");
        CHECK([UIImage imageNamed: @"Scales" inBundle: bundle withConfiguration: [UIImageConfiguration configurationWithTraitCollection: scale2]]
                      .scale == 2, "imageNamed:inBundle:withConfiguration:");

        // An image set with a dark variant: the image for the traits, and the other one through its asset.
        UIImage *moodLight = [UIImage imageNamed: @"Mood" inBundle: bundle compatibleWithTraitCollection: light2];
        UIImage *moodDark = [UIImage imageNamed: @"Mood" inBundle: bundle compatibleWithTraitCollection: dark2];
        CHECK(pixelsAre([moodLight CGImage], 255, 255, 0), "Mood light is not yellow");
        CHECK(pixelsAre([moodDark CGImage], 255, 0, 255), "Mood dark is not magenta");
        CHECK([moodLight imageAsset] != nil, "Mood has no image asset");
        CHECK(pixelsAre([[[moodLight imageAsset] imageWithTraitCollection: dark2] CGImage], 255, 0, 255),
              "Mood's asset gives no dark image");
        CHECK(pixelsAre([[[moodDark imageAsset] imageWithTraitCollection: light2] CGImage], 255, 255, 0),
              "Mood's asset gives no light image");

        // A template image set.
        UIImage *mask = [UIImage imageNamed: @"Mask" inBundle: bundle compatibleWithTraitCollection: scale2];
        CHECK(mask != nil && [mask renderingMode] == UIImageRenderingModeAlwaysTemplate,
              "Mask rendering mode %ld", (long) [mask renderingMode]);

        // A vector image set: the 2x rendering.
        UIImage *vector = [UIImage imageNamed: @"Vector" inBundle: bundle compatibleWithTraitCollection: scale2];
        CHECK(vector != nil && CGSizeEqualToSize([vector size], CGSizeMake(10, 10)) && pixelsAre([vector CGImage], 0, 255, 255),
              "Vector size %gx%g", [vector size].width, [vector size].height);

        // Data.
        id blob = [[NSClassFromString(@"NSDataAsset") alloc] initWithName: @"Blob" bundle: bundle];
        CHECK([[blob data] isEqualToData: [@"{\"darling\": \"coreui\"}\n" dataUsingEncoding: NSUTF8StringEncoding]], "Blob data");
        CHECK([[blob typeIdentifier] isEqualToString: @"public.json"], "Blob type %s", [[blob typeIdentifier] UTF8String]);

        catalogBundle = bundle;
        moodLightImage = moodLight;
        catalogColor = pair;
        UIApplicationMain(argc, (char **) argv, nil, @"CatalogAppDelegate");
        puts("FAIL: UIApplicationMain returned");
    }
    return 1;
}
