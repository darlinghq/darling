// Source code in a text view: a multi-line string in a fixed-pitch font lays out as one line fragment per line, evenly
// stacked, with glyphs one pitch apart; temporary attributes (how an editor colours syntax) change the drawn colour
// without touching the storage; NSTextView draws the result. Expectations follow from the documented meaning of the
// NSLayoutManager and NSTextView calls, not from system values.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.51; }

static NSString *kSource = @"import Foundation\n\nstruct Point {\n    let x: Int  // coordinate\n    func describe() -> String { \"x=\\(x)\" }\n}\nprint(Point(x: 1).describe())\nlet done = true";

// Draws into a flipped 600x300 bitmap and counts red and black pixels, and red ones below `redLimit`.
static void draw(void (^drawing)(void), int redLimit, int *red, int *black, int *redBelow)
{
    int w = 600, h = 300;
    unsigned char *px = calloc(w * h, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
    CGContextTranslateCTM(ctx, 0, h);
    CGContextScaleCTM(ctx, 1, -1);
    NSGraphicsContext *gc = [NSGraphicsContext graphicsContextWithGraphicsPort:ctx flipped:YES];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:gc];
    drawing();
    [NSGraphicsContext restoreGraphicsState];
    *red = *black = *redBelow = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char *p = px + (y * w + x) * 4;
            if (p[0] > 200 && p[1] < 80 && p[2] < 80) { (*red)++; if (y > redLimit) (*redBelow)++; }
            if (p[0] < 60 && p[1] < 60 && p[2] < 60) (*black)++;
        }
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
    free(px);
}

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        NSTextStorage *storage = [[[NSTextStorage alloc] initWithString:kSource
                                                             attributes:@{ NSFontAttributeName : font,
                                                                           NSForegroundColorAttributeName : [NSColor blackColor] }] autorelease];
        NSLayoutManager *layout = [[[NSLayoutManager alloc] init] autorelease];
        NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize:NSMakeSize(600, 1e7)] autorelease];
        [layout addTextContainer:container];
        [storage addLayoutManager:layout];

        NSRange glyphs = [layout glyphRangeForTextContainer:container];
        expect(glyphs.length == [kSource length], "every character has a glyph");
        __block int fragments = 0;
        __block CGFloat pitch = 0, previousY = 0;
        __block BOOL even = YES;
        [layout enumerateLineFragmentsForGlyphRange:glyphs usingBlock:^(NSRect rect, NSRect used, NSTextContainer *c, NSRange range, BOOL *stop) {
            if (fragments == 1) pitch = rect.origin.y - previousY;
            if (fragments > 1 && !near(rect.origin.y, previousY + pitch)) even = NO;
            previousY = rect.origin.y;
            fragments++;
        }];
        expect(fragments == 8, "one line fragment per source line");
        expect(even && pitch > 5, "line fragments are evenly stacked");
        CGFloat lineHeight = [layout defaultLineHeightForFont:font];
        expect(near([layout usedRectForTextContainer:container].size.height, 8 * lineHeight), "the used height is eight lines");

        NSPoint p0 = [layout locationForGlyphAtIndex:0], p1 = [layout locationForGlyphAtIndex:1], p5 = [layout locationForGlyphAtIndex:5];
        expect(p1.x - p0.x > 6 && near(p5.x - p0.x, 5 * (p1.x - p0.x)), "glyphs of a fixed-pitch line are evenly spaced");
        NSRect six = [layout boundingRectForGlyphRange:NSMakeRange(0, 6) inTextContainer:container];
        expect(near(six.size.width, 6 * (p1.x - p0.x)), "the bounding rect of six glyphs is six pitches wide");
        NSRect lineRect = [layout lineFragmentRectForGlyphAtIndex:0 effectiveRange:NULL];
        expect([layout glyphIndexForPoint:NSMakePoint(lineRect.origin.x + p0.x + 3.5 * (p1.x - p0.x), 2) inTextContainer:container] == 3,
               "glyphIndexForPoint finds the glyph under the point");

        NSRange keyword = [kSource rangeOfString:@"import"];
        [layout addTemporaryAttribute:NSForegroundColorAttributeName value:[NSColor redColor] forCharacterRange:keyword];
        NSRange effective;
        id color = [layout temporaryAttribute:NSForegroundColorAttributeName atCharacterIndex:2 effectiveRange:&effective];
        expect([color isEqual:[NSColor redColor]] && NSEqualRanges(effective, keyword), "the temporary attribute covers the keyword");
        expect([[storage attribute:NSForegroundColorAttributeName atIndex:2 effectiveRange:NULL] isEqual:[NSColor blackColor]], "the storage keeps its own colour");
        int red, black, redBelow;
        draw(^{ [layout drawGlyphsForGlyphRange:glyphs atPoint:NSZeroPoint]; }, (int) lineHeight + 2, &red, &black, &redBelow);
        expect(red > 10, "the temporary colour is drawn on the keyword");
        expect(black > 50, "the rest of the text keeps the storage colour");
        expect(redBelow == 0, "only the first line is red");

        NSTextView *view = [[[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 600, 300)] autorelease];
        [view setRichText:NO];
        [view setFont:font];
        [view setString:kSource];
        [[view textContainer] setWidthTracksTextView:NO];
        [[view textContainer] setContainerSize:NSMakeSize(600, 1e7)];
        [[view textStorage] addAttribute:NSForegroundColorAttributeName value:[NSColor redColor] range:keyword];
        NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect:[view bounds]];
        [view cacheDisplayInRect:[view bounds] toBitmapImageRep:rep];
        int viewRed = 0, viewDark = 0;
        NSInteger spp = [rep samplesPerPixel];
        for (NSInteger y = 0; y < [rep pixelsHigh]; y++)
            for (NSInteger x = 0; x < [rep pixelsWide]; x++) {
                unsigned char *p = [rep bitmapData] + y * [rep bytesPerRow] + x * spp;
                if (p[0] > 200 && p[1] < 80 && p[2] < 80) viewRed++;
                if (p[0] < 80 && p[1] < 80 && p[2] < 80) viewDark++;
            }
        expect(viewRed > 10 && viewDark > 50, "the text view draws its coloured text");
    }
    return failures ? 1 : 0;
}
