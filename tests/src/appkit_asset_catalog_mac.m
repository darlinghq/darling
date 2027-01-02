// ARGS: tests/coreui-asset-catalog
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * AppKit's named assets from tests/coreui-asset-catalog/Assets-mac.car (actool output for macOS 10.14, which
 * stores small images as palette images and the template image as a "deepmap" gray image; see the README
 * there) as the Assets.car of a bundle: NSImage with a representation per scale, the dark variant drawn under
 * the dark appearance, the template flag, NSColor colorNamed: following the appearance, and NSDataAsset.
 * Passes on macOS 26.7.3 (x86_64), where the expectations were observed. Needs a display.
 *
 * Usage: appkit_asset_catalog_mac <fixture directory>
 * Build: clang -framework AppKit (no ARC)
 */
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// (the fallback for macOS before 11 sets the current appearance)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

// Runs the block with the appearance as the current drawing appearance.
static void withAppearance(NSAppearance *appearance, void (^block)(void)) {
    if ([appearance respondsToSelector: @selector(performAsCurrentDrawingAppearance:)]) {
        [appearance performAsCurrentDrawingAppearance: block];
        return;
    }
    NSAppearance *saved = [NSAppearance currentAppearance];
    [NSAppearance setCurrentAppearance: appearance];
    block();
    [NSAppearance setCurrentAppearance: saved];
}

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

// The middle pixel of the image drawn at its size under the appearance, as 8-bit sRGB.
static BOOL drawnAs(NSImage *image, NSAppearance *appearance, int r, int g, int b) {
    __block BOOL ok = NO;
    void (^draw)(void) = ^{
        NSSize size = [image size];
        NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: (NSInteger) size.width
            pixelsHigh: (NSInteger) size.height bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO
            colorSpaceName: NSDeviceRGBColorSpace bytesPerRow: 0 bitsPerPixel: 32] autorelease];
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithBitmapImageRep: rep]];
        [image drawInRect: NSMakeRect(0, 0, size.width, size.height)];
        [NSGraphicsContext restoreGraphicsState];
        NSColor *c = [[rep colorAtX: (NSInteger) size.width / 2 y: (NSInteger) size.height / 2]
                colorUsingColorSpace: [NSColorSpace sRGBColorSpace]];
        ok = c != nil && fabs([c redComponent] * 255 - r) < 40 && fabs([c greenComponent] * 255 - g) < 40 &&
             fabs([c blueComponent] * 255 - b) < 40 && [c alphaComponent] > 0.8;
    };
    withAppearance(appearance, draw);
    return ok;
}

static BOOL colorIs(NSColor *color, NSAppearance *appearance, double r, double g, double b, double a) {
    __block NSColor *resolved = nil;
    void (^resolve)(void) = ^{
        resolved = [[color colorUsingColorSpace: [NSColorSpace sRGBColorSpace]] retain];
    };
    withAppearance(appearance, resolve);
    BOOL ok = resolved != nil && fabs([resolved redComponent] - r) < 0.02 && fabs([resolved greenComponent] - g) < 0.02 &&
              fabs([resolved blueComponent] - b) < 0.02 && fabs([resolved alphaComponent] - a) < 0.02;
    [resolved release];
    return ok;
}

int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc < 2) {
            fprintf(stderr, "usage: %s <fixture directory>\n", argv[0]);
            return 2;
        }
        [NSApplication sharedApplication];
        NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat: @"AppKitCatalogMac-%d.bundle", getpid()]];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *resources = [dir stringByAppendingPathComponent: @"Contents/Resources"];
        [fm createDirectoryAtPath: resources withIntermediateDirectories: YES attributes: nil error: NULL];
        [fm copyItemAtPath: [[NSString stringWithUTF8String: argv[1]] stringByAppendingPathComponent: @"Assets-mac.car"]
                    toPath: [resources stringByAppendingPathComponent: @"Assets.car"] error: NULL];
        NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys: @"org.darlinghq.test.appkit-catalog-mac",
                @"CFBundleIdentifier", @"BNDL", @"CFBundlePackageType", nil];
        [info writeToFile: [dir stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
        NSBundle *bundle = [NSBundle bundleWithPath: dir];
        NSAppearance *aqua = [NSAppearance appearanceNamed: NSAppearanceNameAqua];
        NSAppearance *dark = [NSAppearance appearanceNamed: @"NSAppearanceNameDarkAqua"];

        // A representation per scale, 4 points each; the 1x one is red, the 2x one green.
        NSImage *scales = [bundle imageForResource: @"Scales"];
        CHECK(scales != nil && NSEqualSizes([scales size], NSMakeSize(4, 4)), "Scales");
        NSInteger widest = 0, narrowest = 1000;
        for (NSImageRep *rep in [scales representations]) {
            widest = MAX(widest, [rep pixelsWide]);
            narrowest = MIN(narrowest, [rep pixelsWide]);
            if ([rep isKindOfClass: [NSBitmapImageRep class]]) {
                NSColor *c = [[(NSBitmapImageRep *) rep colorAtX: [rep pixelsWide] / 2 y: [rep pixelsHigh] / 2]
                        colorUsingColorSpace: [NSColorSpace sRGBColorSpace]];
                BOOL red = [c redComponent] > 0.8 && [c greenComponent] < 0.2;
                BOOL green = [c greenComponent] > 0.8 && [c redComponent] < 0.2;
                CHECK([rep pixelsWide] == 4 ? red : green, "Scales rep %ld wide has the wrong color", (long) [rep pixelsWide]);
            }
        }
        CHECK(narrowest == 4 && widest == 8, "Scales reps %ld..%ld pixels wide", (long) narrowest, (long) widest);

        // The variant for the appearance it is drawn under.
        NSImage *mood = [bundle imageForResource: @"Mood"];
        CHECK(drawnAs(mood, aqua, 255, 255, 0), "Mood under aqua is not yellow");
        CHECK(drawnAs(mood, dark, 255, 0, 255), "Mood under dark aqua is not magenta");

        NSImage *mask = [bundle imageForResource: @"Mask"];
        CHECK(mask != nil && [mask isTemplate] && NSEqualSizes([mask size], NSMakeSize(6, 6)), "Mask");

        // Colors follow the appearance they are resolved under.
        NSColor *pair = [NSColor colorNamed: @"PairColor" bundle: bundle];
        CHECK(colorIs(pair, aqua, 1, 0, 0, 1), "PairColor under aqua");
        CHECK(colorIs(pair, dark, 0, 0, 1, 1), "PairColor under dark aqua");
        CHECK(colorIs([NSColor colorNamed: @"PlainColor" bundle: bundle], dark, 0, 0.5, 0, 0.75), "PlainColor");

        NSDataAsset *blob = [[[NSDataAsset alloc] initWithName: @"Blob" bundle: bundle] autorelease];
        CHECK([[blob typeIdentifier] isEqualToString: @"public.json"] &&
              [[blob data] isEqualToData: [@"{\"darling\": \"coreui\"}\n" dataUsingEncoding: NSUTF8StringEncoding]], "Blob");

        [fm removeItemAtPath: dir error: NULL];
    }
    if (failures == 0)
        printf("PASS\n");
    return failures == 0 ? 0 : 1;
}
