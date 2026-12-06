// NSTextLineFragment (TextKit 2, public since macOS 12) lays one line out from an attributed string. A monospaced font
// makes every position a multiple of one advance, so the expectations follow from the documented meaning of each
// property and need no system values. Before this test the class forwarded every message to a stub that returned zero.
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

@interface NSTextLineFragment : NSObject
- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString range:(NSRange)range;
- (instancetype)initWithString:(NSString *)string attributes:(NSDictionary *)attributes range:(NSRange)range;
@property(readonly) NSAttributedString *attributedString;
@property(readonly) NSRange characterRange;
@property(readonly) CGRect typographicBounds;
@property(readonly) CGPoint glyphOrigin;
- (CGPoint)locationForCharacterAtIndex:(NSInteger)index;
- (NSInteger)characterIndexForPoint:(CGPoint)point;
- (CGFloat)fractionOfDistanceThroughGlyphForPoint:(CGPoint)point;
- (void)drawAtPoint:(CGPoint)point inContext:(CGContextRef)context;
@end

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.25; }

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        expect([font isFixedPitch], "the fixed-pitch font is fixed pitch");
        UniChar wChar = 'W';
        CGGlyph glyph;
        CGSize advance;
        CTFontGetGlyphsForCharacters((CTFontRef) font, &wChar, &glyph, 1);
        CTFontGetAdvancesForGlyphs((CTFontRef) font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        CGFloat cw = advance.width;

        NSString *source = @"let value = 42 // answer";
        NSAttributedString *text = [[[NSAttributedString alloc] initWithString:source attributes:@{ NSFontAttributeName : font }] autorelease];
        NSTextLineFragment *whole = [[[NSTextLineFragment alloc] initWithAttributedString:text range:NSMakeRange(0, [source length])] autorelease];
        expect(whole != nil, "initWithAttributedString:range:");
        if (whole == nil) return 1;
        expect([[whole attributedString] isEqual:text], "attributedString is the input");
        expect(NSEqualRanges([whole characterRange], NSMakeRange(0, [source length])), "characterRange is the whole string");
        CGRect bounds = [whole typographicBounds];
        expect(near(bounds.size.width, [source length] * cw), "typographic width is one advance per character");
        expect(bounds.origin.x == 0 && bounds.origin.y == 0, "typographic bounds start at the fragment origin");
        expect(bounds.size.height >= [font ascender] - [font descender] - 0.5, "typographic height covers ascent and descent");
        expect(near([whole glyphOrigin].y, [font ascender]) && [whole glyphOrigin].x == 0, "the glyph origin sits one ascent below the top");
        for (NSInteger i = 0; i <= (NSInteger) [source length]; i += 5)
            if (!near([whole locationForCharacterAtIndex:i].x, i * cw)) { expect(NO, "locationForCharacterAtIndex is index * advance"); break; }
        expect(near([whole locationForCharacterAtIndex:3].y, [whole glyphOrigin].y), "character locations lie on the baseline");
        expect([whole characterIndexForPoint:CGPointMake(4.25 * cw, 2)] == 4, "characterIndexForPoint finds the glyph under the point");
        expect([whole characterIndexForPoint:CGPointMake(-20, 2)] == 0, "a point left of the line gives the first character");
        expect([whole characterIndexForPoint:CGPointMake(1e4, 2)] == (NSInteger) [source length] - 1, "a point right of the line gives the last character");
        expect(near([whole fractionOfDistanceThroughGlyphForPoint:CGPointMake(4.25 * cw, 2)], 0.25), "fraction through the glyph");
        expect(near([whole fractionOfDistanceThroughGlyphForPoint:CGPointMake(7.75 * cw, 2)], 0.75), "fraction through another glyph");

        // A line that is the second half of a longer paragraph: indexes are those of the attributed string.
        NSTextLineFragment *tail = [[[NSTextLineFragment alloc] initWithAttributedString:text range:NSMakeRange(14, 9)] autorelease];
        expect(NSEqualRanges([tail characterRange], NSMakeRange(14, 9)), "characterRange is the line's part of the string");
        expect(near([tail typographicBounds].size.width, 9 * cw), "the width covers only the line's characters");
        expect(near([tail locationForCharacterAtIndex:14].x, 0), "the first character of the line is at x 0");
        expect(near([tail locationForCharacterAtIndex:17].x, 3 * cw), "locations are relative to the line start");
        expect([tail characterIndexForPoint:CGPointMake(2.5 * cw, 0)] == 16, "indexes from points are attributed-string indexes");
        expect([tail characterIndexForPoint:CGPointMake(-5, 0)] == 14, "a point left of the line gives the line's first character");

        NSTextLineFragment *viaString = [[[NSTextLineFragment alloc] initWithString:@"abc" attributes:@{ NSFontAttributeName : font } range:NSMakeRange(0, 3)] autorelease];
        expect(near([viaString typographicBounds].size.width, 3 * cw), "initWithString:attributes:range:");

        NSTextLineFragment *empty = [[[NSTextLineFragment alloc] initWithAttributedString:text range:NSMakeRange(5, 0)] autorelease];
        expect([empty typographicBounds].size.width == 0 && [empty typographicBounds].size.height > 0, "an empty line has no width but a font height");
        expect([empty characterIndexForPoint:CGPointMake(10, 0)] == 5, "an empty line gives its location");

        BOOL raised = NO;
        @try { (void) [[NSTextLineFragment alloc] initWithAttributedString:text range:NSMakeRange(20, 10)]; }
        @catch (NSException *e) { raised = [[e name] isEqual:NSRangeException]; }
        expect(raised, "a range outside the string raises NSRangeException");

        // Drawing: flipped context, glyphs below the point and upright.
        int w = 300, h = 60;
        unsigned char *px = calloc(w * h, 4);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
        CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
        CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
        CGContextTranslateCTM(ctx, 0, h);
        CGContextScaleCTM(ctx, 1, -1);
        CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
        CGAffineTransform marker = CGAffineTransformMake(2, 0, 0, 3, 0, 0);
        CGContextSetTextMatrix(ctx, marker);
        CGContextSetTextPosition(ctx, 7, 9);
        marker = CGContextGetTextMatrix(ctx);  // the text position is the matrix's translation
        [whole drawAtPoint:CGPointMake(5, 5) inContext:ctx];
        expect(CGAffineTransformEqualToTransform(CGContextGetTextMatrix(ctx), marker), "drawing leaves the text matrix alone");
        expect(CGContextGetTextPosition(ctx).x == 7 && CGContextGetTextPosition(ctx).y == 9, "drawing leaves the text position alone");
        int top = 0, bottom = 0;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (px[(y * w + x) * 4] < 128) { if (y < 30) top++; else bottom++; }
        expect(top > 30, "drawAtPoint:inContext: draws glyphs");
        expect(bottom == 0, "the glyphs lie within the line's height below the point");
        // 'l' is a tall letter: its ink must reach up to the top of the line rather than being mirrored below the baseline.
        int aboveBaseline = 0, belowBaseline = 0; int baseRow = (int) lround(5 + [whole glyphOrigin].y);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (px[(y * w + x) * 4] < 128) { if (y <= baseRow) aboveBaseline++; else belowBaseline++; }
        expect(aboveBaseline > 3 * belowBaseline, "most ink is above the baseline (upright text)");
        CGContextRelease(ctx);
        free(px);

        // A y-up context: the line hangs below the point, towards smaller y (the top of the bitmap is y = h).
        px = calloc(w * h, 4);
        ctx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
        CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
        CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
        CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
        [whole drawAtPoint:CGPointMake(5, h - 5) inContext:ctx];
        top = 0; bottom = 0;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (px[(y * w + x) * 4] < 128) { if (y < 30) top++; else bottom++; }
        expect(top > 30 && bottom == 0, "in a y-up context the glyphs hang below the point");
        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
        free(px);
    }
    return failures ? 1 : 0;
}
