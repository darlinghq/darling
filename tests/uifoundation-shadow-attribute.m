/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * NSShadow and NSShadowAttributeName: -[NSShadow set] puts the shadow into the current graphics context (it used to send a
 * selector that colours do not have), and an attributed string drawn with a shadow attribute draws that shadow offset
 * from its glyphs, for the characters carrying the attribute. The shadow offset is in the base space of the context
 * (a negative height is downwards on screen) whether or not the drawing is flipped. Drawn with drawAtPoint: and
 * drawInRect:, as a cell of a grid draws its placeholder text.
 */
#import <Cocoa/Cocoa.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } else printf("PASS %s\n", #cond); } while (0)

static NSBitmapImageRep *render(BOOL withShadow, BOOL flipped, BOOL inRect, NSString *text) {
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:60 pixelsHigh:40 bitsPerSample:8 samplesPerPixel:4
        hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    NSGraphicsContext *gc = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:gc];
    CGContextRef cg = gc.CGContext;
    if (flipped) { CGContextTranslateCTM(cg, 0, 40); CGContextScaleCTM(cg, 1, -1); }
    gc = [NSGraphicsContext graphicsContextWithCGContext:cg flipped:flipped];
    [NSGraphicsContext setCurrentContext:gc];
    [[NSColor colorWithCalibratedWhite:0.85 alpha:1] set];
    NSRectFill(NSMakeRect(0, 0, 60, 40));
    NSShadow *shadow = [[NSShadow alloc] init];
    shadow.shadowOffset = NSMakeSize(0, -3);
    shadow.shadowBlurRadius = 0;
    shadow.shadowColor = [NSColor colorWithCalibratedWhite:0 alpha:1];
    NSMutableDictionary *attrs = [@{NSFontAttributeName: [NSFont systemFontOfSize:30], NSForegroundColorAttributeName: [NSColor whiteColor]} mutableCopy];
    if (withShadow) attrs[NSShadowAttributeName] = shadow;
    NSAttributedString *s = [[NSAttributedString alloc] initWithString:text attributes:attrs];
    if (inRect) [s drawInRect:NSMakeRect(0, 2, 60, 38)]; else [s drawAtPoint:NSMakePoint(15, 2)];
    [NSGraphicsContext restoreGraphicsState];
    return rep;
}

// Number of pixels clearly darker than the grey background, and the mean row of them counted from the top of the bitmap.
static int darkPixels(NSBitmapImageRep *rep, double *meanRow) {
    int n = 0; double rows = 0;
    for (int y = 0; y < rep.pixelsHigh; y++) for (int x = 0; x < rep.pixelsWide; x++) {
        unsigned char *p = rep.bitmapData + y * rep.bytesPerRow + x * 4;
        if (p[0] < 120) { n++; rows += y; }
    }
    *meanRow = n ? rows / n : 0;
    return n;
}

static double whiteRow(NSBitmapImageRep *rep) {
    int n = 0; double rows = 0;
    for (int y = 0; y < rep.pixelsHigh; y++) for (int x = 0; x < rep.pixelsWide; x++) {
        unsigned char *p = rep.bitmapData + y * rep.bytesPerRow + x * 4;
        if (p[0] > 240) { n++; rows += y; }
    }
    return n ? rows / n : 0;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        double rowPlain, rowShadow;
        for (int flipped = 0; flipped < 2; flipped++) for (int inRect = 0; inRect < 2; inRect++) {
            printf("flipped=%d inRect=%d\n", flipped, inRect);
            int plain = darkPixels(render(NO, flipped, inRect, @"H"), &rowPlain);
            CHECK(plain == 0);                       // white text on grey: nothing dark without a shadow
            int shadowed = darkPixels(render(YES, flipped, inRect, @"H"), &rowShadow);
            CHECK(shadowed > 20);                    // with the attribute the black shadow is drawn
            // the shadow offset (0,-3) is downwards in the bitmap (whose first row is its top), whether or not the
            // coordinate system is flipped: the shadow shows below the glyph's own pixels
            double textRow = whiteRow(render(YES, flipped, inRect, @"H"));
            CHECK(rowShadow > textRow + 3);
        }
        // a run without the attribute casts no shadow although another run has it
        NSBitmapImageRep *rep = render(YES, NO, NO, @"");
        double r; CHECK(darkPixels(rep, &r) == 0);
    }
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
