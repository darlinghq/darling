// Kerning and tracking add their value after each glyph that a layout manager lays out: to the width of the text, the glyph
// locations, wrapping, hit testing and drawing, in right-to-left text too, where the room is also at the right of the glyph.
// Widths are compared with those of the same text without the attribute.
// Everything here holds on macOS 26.7.3 too.
// Built without ARC: clang -framework AppKit -framework CoreText uifoundation-layoutmanager-kerning.m
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (cond) printf("PASS "); else { printf("FAIL "); ++failures; } printf(__VA_ARGS__); printf("\n"); } while (0)
static BOOL same(double a, double b) { return fabs(a - b) < 0.01; }

@interface Layout : NSObject {
@public
    NSTextStorage *storage;
    NSLayoutManager *manager;
    NSTextContainer *container;
}
@end
@implementation Layout
@end

#ifndef FONT_NAME
#define FONT_NAME "Helvetica"
#endif
static NSFont *font;
static NSWritingDirection direction = NSWritingDirectionNatural;

// Lays the text out; the attribute applies to `range`, or to all of the text when it is empty. Nothing is freed.
static Layout *layout(NSString *text, NSString *key, double value, NSRange range, CGFloat width)
{
    Layout *l = [Layout new];
    NSMutableParagraphStyle *style = [[NSMutableParagraphStyle new] autorelease];
    [style setBaseWritingDirection: direction];
    l->storage = [[NSTextStorage alloc] initWithString: text attributes: [NSDictionary dictionaryWithObjectsAndKeys: font,
        NSFontAttributeName, style, NSParagraphStyleAttributeName, nil]];
    if (key != nil)
        [l->storage addAttribute: key value: [NSNumber numberWithDouble: value] range: range.length > 0 ? range : NSMakeRange(0, [text length])];
    l->manager = [NSLayoutManager new];
    [l->manager setUsesScreenFonts: NO];
    l->container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, 1000)];
    [l->container setLineFragmentPadding: 0];
    [l->manager addTextContainer: l->container];
    [l->storage addLayoutManager: l->manager];
    [l->manager glyphRangeForTextContainer: l->container];
    return l;
}
static Layout *line(NSString *text, NSString *key, double value) { return layout(text, key, value, NSMakeRange(0, 0), 1000); }
static double width(Layout *l)
{
    [l->manager glyphRangeForTextContainer: l->container]; // does the layout
    return [l->manager usedRectForTextContainer: l->container].size.width;
}
static double at(Layout *l, NSUInteger glyph) { return [l->manager locationForGlyphAtIndex: glyph].x; }
static NSUInteger under(Layout *l, CGFloat x)
{
    return [l->manager glyphIndexForPoint: NSMakePoint(x, 5) inTextContainer: l->container fractionOfDistanceThroughGlyph: NULL];
}

// Where a glyph is displayed: what selecting it alone covers.
static NSRect box(Layout *l, NSUInteger glyph)
{
    NSUInteger count = 0;
    NSRect *rects = [l->manager rectArrayForGlyphRange: NSMakeRange(glyph, 1) withinSelectedGlyphRange: NSMakeRange(glyph, 1)
                                       inTextContainer: l->container rectCount: &count];
    return count > 0 ? rects[0] : NSZeroRect;
}

// Every glyph of `range` gets `value` wider, and moves by that much for each of them that is displayed to the left of it.
// `order` has the glyphs from left to right.
static void bidi(const char *what, NSString *text, NSString *key, const int *order, NSRange range)
{
    const double value = 3;
    Layout *bare = line(text, nil, 0), *wide = layout(text, key, value, range, 1000);
    BOOL places = YES, locations = YES, hits = YES;
    double moved = 0;
    for (NSUInteger i = 0; i < [text length]; ++i) {
        NSUInteger glyph = order[i];
        NSRect was = box(bare, glyph), is = box(wide, glyph);
        double grown = NSLocationInRange(glyph, range) ? value : 0;
        places = places && same(NSMinX(is), NSMinX(was) + moved) && same(NSWidth(is), NSWidth(was) + grown);
        locations = locations && same(at(wide, glyph), NSMinX(is));
        CGFloat left = 0, right = 0;
        NSUInteger first = [wide->manager glyphIndexForPoint: NSMakePoint(NSMinX(is) + 0.5, 5) inTextContainer: wide->container
                              fractionOfDistanceThroughGlyph: &left];
        NSUInteger last = [wide->manager glyphIndexForPoint: NSMakePoint(NSMaxX(is) - 0.5, 5) inTextContainer: wide->container
                             fractionOfDistanceThroughGlyph: &right];
        BOOL rightToLeft = [text characterAtIndex: glyph] >= 0x590 || (i > 0 && order[i - 1] > order[i]);
        // Half a point inside an edge: that part of the width the font gives the glyph.
        CGFloat edge = 0.5 / NSWidth(is);
        hits = hits && first == glyph && last == glyph && fabs(left - (rightToLeft ? 1 - edge : edge)) < 0.01 &&
               fabs(right - (rightToLeft ? edge : 1 - edge)) < 0.01;
        moved += grown;
    }
    CHECK(same(width(wide), width(bare) + moved), "%s: the text is %.0f wider", what, moved);
    CHECK(places, "%s: each glyph is wider, and moved by those at its left", what);
    CHECK(locations, "%s: its location is there", what);
    CHECK(hits, "%s: and so is it for a point", what);
}

// The columns between the first and the last one with ink.
static int inkWidth(Layout *l)
{
    enum { W = 200, H = 40 };
    NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: W pixelsHigh: H bitsPerSample: 8 samplesPerPixel: 4
        hasAlpha: YES isPlanar: NO colorSpaceName: NSDeviceRGBColorSpace bytesPerRow: W * 4 bitsPerPixel: 32] autorelease];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithBitmapImageRep: rep]];
    [l->manager drawGlyphsForGlyphRange: [l->manager glyphRangeForTextContainer: l->container] atPoint: NSMakePoint(10, 10)];
    [[NSGraphicsContext currentContext] flushGraphics];
    [NSGraphicsContext restoreGraphicsState];
    int first = -1, last = -1;
    const unsigned char *data = [rep bitmapData];
    for (int x = 0; x < W; x++)
        for (int y = 0; y < H; y++)
            if (data[y * [rep bytesPerRow] + x * 4 + 3] > 64) {
                if (first < 0) first = x;
                last = x;
            }
    return last - first;
}

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    NSString *keys[] = {NSKernAttributeName, (NSString *) kCTTrackingAttributeName};
    const char *names[] = {"kerning", "tracking"};
    font = [NSFont fontWithName: @FONT_NAME size: 20];
    Layout *plain = line(@"AVAT", nil, 0);

    CHECK(width(plain) > 40, "the plain text has a width: %.2f", width(plain));
    for (int i = 0; i < 2; ++i) {
        Layout *wide = line(@"AVAT", keys[i], 3);
        Layout *part = layout(@"abcd", keys[i], 3, NSMakeRange(1, 1), 1000), *whole = line(@"abcd", nil, 0);
        CHECK(same(width(wide), width(plain) + 12), "%s 3 widens 4 glyphs by 12: %.2f", names[i], width(wide));
        CHECK(same(width(line(@"AVAT", keys[i], -2)), width(plain) - 8), "%s -2 narrows them by 8", names[i]);
        CHECK(same(at(wide, 0), 0) && same(at(wide, 1), at(plain, 1) + 3) && same(at(wide, 3), at(plain, 3) + 9), "%s moves the glyphs", names[i]);
        // Letters that no font kerns as a pair: hit testing next to a kerned pair is off by the amount of that pair.
        Layout *straight = line(@"HHHH", nil, 0), *spread = line(@"HHHH", keys[i], 3);
        CHECK(under(straight, at(straight, 1) + 1) == 1 && under(spread, at(spread, 1) - 1) == 0 && under(spread, at(spread, 1) + 1) == 1,
              "%s moves what is under a point", names[i]);
        CHECK(same(at(part, 1), at(whole, 1)) && same(at(part, 2), at(whole, 2) + 3) && same(width(part), width(whole) + 3), "%s of one glyph comes after it", names[i]);
        int ink = inkWidth(line(@"AVAT", nil, 0)), wideInk = inkWidth(wide);
        CHECK(abs(wideInk - ink - 9) <= 1, "%s is drawn: the ink is %d instead of %d wide", names[i], wideInk, ink);

        // the system font has a glyph for the mark; a mark in a fallback font would be laid out on its own
        NSFont *regular = font;
        font = [NSFont systemFontOfSize: 20];
        Layout *marked = line(@"xq\u0301y", keys[i], 3), *bare = line(@"xq\u0301y", nil, 0);
        CHECK(same(width(marked), width(bare) + 9), "a base and its mark get %s once", names[i]);
        CHECK(same(at(marked, 2), at(bare, 2) + 3) && same(at(marked, 3), at(bare, 3) + 6), "and stay together", names[i]);
        font = regular;

        CGFloat fits = width(line(@"ab cd", nil, 0)) + 10;
        NSRect last = [layout(@"ab cd", nil, 0, NSMakeRange(0, 0), fits)->manager lineFragmentRectForGlyphAtIndex: 4 effectiveRange: NULL];
        CHECK(NSMinY(last) == 0, "the plain text fits into the container");
        last = [layout(@"ab cd", keys[i], 3, NSMakeRange(0, 0), fits)->manager lineFragmentRectForGlyphAtIndex: 4 effectiveRange: NULL];
        CHECK(NSMinY(last) > 0, "%s wraps it", names[i]);
    }

    for (int i = 0; i < 2; ++i) {
        const int backwards[] = {3, 2, 1, 0}, mixed[] = {0, 1, 2, 5, 4, 3, 6, 7, 8};
        NSString *hebrew = @"\u05D0\u05D1\u05D2\u05D3", *both = @"ab \u05D0\u05D1\u05D2 cd";
        printf("%s\n", names[i]);
        bidi("right to left", hebrew, keys[i], backwards, NSMakeRange(0, 4));
        bidi("part of it", hebrew, keys[i], backwards, NSMakeRange(1, 2));
        bidi("both directions", both, keys[i], mixed, NSMakeRange(0, 9));
        bidi("only the right-to-left part", both, keys[i], mixed, NSMakeRange(3, 3));
        bidi("only a left-to-right part", both, keys[i], mixed, NSMakeRange(0, 2));

        // The space that a wrapped line ends with takes no room in it, and its own kerning counts, not that of the next word.
        NSString *wrapped = @"\u05D0\u05D1 cd mmmmmm";
        double space = NSWidth(box(line(@"a b", nil, 0), 1)), fits = width(line(@"\u05D0\u05D1 cd", keys[i], 3)) + 15;
        NSRange ranges[] = {NSMakeRange(0, 12), NSMakeRange(0, 6), NSMakeRange(6, 6)};
        for (int r = 0; r < 3; ++r) {
            direction = NSWritingDirectionRightToLeft;
            Layout *l = layout(wrapped, keys[i], 3, ranges[r], fits);
            CHECK(NSMinY(box(l, 6)) > 0 && same(NSMaxX(box(l, 0)), fits) && same(NSMaxX(box(l, 5)), NSMinX(box(l, 3))) &&
                      same(NSWidth(box(l, 5)), space + (r < 2 ? 3 : 0)), "a right-to-left line wraps at a space, %s kerned",
                  r == 0 ? "all" : r == 1 ? "what is before it" : "the next word");
            direction = NSWritingDirectionNatural;
        }

        // a mark stays on its base in right-to-left text too
        NSFont *regular = font;
        font = [NSFont fontWithName: @"Arial" size: 20];
        NSString *marked = @"\u05D1\u05B8\u05D2";
        Layout *near = line(marked, nil, 0), *far = line(marked, keys[i], 20);
        CHECK(same(width(far), width(near) + 40) && same(at(far, 0), at(near, 0) + 20) && same(at(far, 1), at(near, 1) + 20),
              "a right-to-left base and its mark move together, by 20: %.2f and %.2f", at(far, 0) - at(near, 0), at(far, 1) - at(near, 1));
        int ink = inkWidth(line(@"\u05D1\u05B8", nil, 0)), wideInk = inkWidth(line(@"\u05D1\u05B8", keys[i], 20));
        CHECK(abs(wideInk - ink) <= 1, "and are drawn together: %d and %d wide", wideInk, ink);
        font = regular;
    }

    Layout *unpaired = line(@"AVAT", NSKernAttributeName, 0), *both = line(@"AVAT", NSKernAttributeName, 5);
    CHECK(same(width(unpaired), width(line(@"A", nil, 0)) * 2 + width(line(@"V", nil, 0)) + width(line(@"T", nil, 0))), "kerning 0 switches pair kerning off: %.2f", width(unpaired));
    [both->storage addAttribute: (NSString *) kCTTrackingAttributeName value: [NSNumber numberWithInt: 0] range: NSMakeRange(0, 4)];
    CHECK(same(width(both), width(plain)), "tracking replaces kerning, also when it is 0");

    printf(failures ? "RESULT %d failure(s)\n" : "PASS: uifoundation-layoutmanager-kerning\n", failures);
    [pool release];
    return failures != 0;
}
