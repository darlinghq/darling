// CFLAGS: -framework AppKit
//
// The height of a line and the place of its baseline, with the line height attributes of the paragraph style,
// NSBaselineOffsetAttributeName, NSSuperscriptAttributeName and attachments. Observed on macOS 26 (black-box):
//  - a line is as high as the most that its glyphs need above the baseline plus the most that they need below it. An offset adds to
//    one of the two; an attachment needs what its bounds, or its cell's baseline offset and size, say;
//  - a superscript level is an offset of two fifths of the height of a line of the font, rounded up;
//  - lineHeightMultiple, minimumLineHeight and maximumLineHeight change that height in this order;
//  - what is added or taken is above the glyphs.
// The expected values derive from a plain line of the same font.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, name) do { if (!(cond)) { failures++; printf("FAIL %s: %s\n", name, #cond); } } while (0)
#define NEAR(a, b) (fabs((double) (a) - (double) (b)) < 0.01)

@interface SizedCell : NSTextAttachmentCell {
@public
    CGFloat y, height;
}
@end
@implementation SizedCell
- (NSSize) cellSize { return NSMakeSize(10, height); }
- (NSPoint) cellBaselineOffset { return NSMakePoint(0, y); }
- (void) drawWithFrame: (NSRect) frame inView: (NSView *) view characterIndex: (NSUInteger) index layoutManager: (NSLayoutManager *) manager {
    [[NSColor redColor] set];
    NSRectFill(frame);
}
@end

static NSFont *font;
static NSMutableAttributedString *text;
static NSMutableParagraphStyle *style;
static NSTextStorage *storage;
static NSLayoutManager *manager;
static CGFloat above, below; // of a plain line, from its baseline

static void start(NSString *string) {
    text = [[[NSMutableAttributedString alloc] initWithString: string
                                                   attributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]] autorelease];
    style = [[[NSMutableParagraphStyle alloc] init] autorelease];
}

static void set(NSString *name, id value, NSUInteger location, NSUInteger length) {
    [text addAttribute: name value: value range: NSMakeRange(location, length)];
}

static void attach(CGFloat y, CGFloat height, NSUInteger location) {
    NSTextAttachment *attachment = [[[NSTextAttachment alloc] init] autorelease];
    SizedCell *cell = [[[SizedCell alloc] initTextCell: @""] autorelease];
    cell->y = y;
    cell->height = height;
    [attachment setAttachmentCell: cell];
    set(NSAttachmentAttributeName, attachment, location, 1);
}

static void layOutIn(CGFloat width, CGFloat height) {
    [text addAttribute: NSParagraphStyleAttributeName value: style range: NSMakeRange(0, [text length])];
    storage = [[NSTextStorage alloc] initWithAttributedString: text];
    manager = [[NSLayoutManager alloc] init];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, height)] autorelease];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager ensureLayoutForTextContainer: container];
}

static void layOut(CGFloat width) { layOutIn(width, 1e6); }

static NSRect line(NSUInteger glyph) { return [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL]; }
static CGFloat y(NSUInteger glyph) { return [manager locationForGlyphAtIndex: glyph].y; }

// The line of the first glyph has this height, and its glyphs without an offset are this far above its bottom. The typesetter
// answers that distance for every glyph.
static void expectLine(const char *name, CGFloat height, CGFloat bottom) {
    if (!NEAR(line(0).size.height, height) || !NEAR(line(0).size.height - y(0), bottom)) {
        failures++;
        printf("FAIL %s: height %g and %g below the baseline, expected %g and %g\n", name, line(0).size.height, line(0).size.height - y(0),
               height, bottom);
    }
    NSRange glyphs;
    [manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: &glyphs];
    for (NSUInteger i = 0; i < glyphs.length; i++) {
        CGFloat offset = [[manager typesetter] baselineOffsetInLayoutManager: manager glyphIndex: i];
        if (!NEAR(offset, bottom)) {
            failures++;
            printf("FAIL %s: baseline offset %g of glyph %lu, expected %g\n", name, offset, (unsigned long) i, bottom);
        }
    }
}

static void expectString(const char *name, CGFloat height) {
    if (!NEAR([text size].height, height)) {
        failures++;
        printf("FAIL %s: height %g, expected %g\n", name, [text size].height, height);
    }
}

static void styled(const char *name, CGFloat multiple, CGFloat minimum, CGFloat maximum, CGFloat height) {
    start(@"First\nSecond");
    [style setLineHeightMultiple: multiple];
    [style setMinimumLineHeight: minimum];
    [style setMaximumLineHeight: maximum];
    layOut(200);
    expectLine(name, height, below);
    CHECK(NEAR(line(6).origin.y, height), name);
    CHECK(NEAR(line(6).size.height, height), name);
}

static void raised(const char *name, CGFloat offset) {
    start(@"First\nSecond");
    set(NSBaselineOffsetAttributeName, [NSNumber numberWithDouble: offset], 2, 2);
    layOut(200);
    expectLine(name, above + below + fabs(offset), below + MAX(-offset, 0));
    CHECK(NEAR(y(2), y(0) - offset), name);
    CHECK(NEAR(y(4), y(0)), name);
    CHECK(NEAR(line(6).size.height, above + below), name);
}

static void leveled(const char *name, id level, CGFloat offset, CGFloat raise) {
    start(@"First\nSecond");
    set(NSSuperscriptAttributeName, level, 2, 2);
    if (offset != 0)
        set(NSBaselineOffsetAttributeName, [NSNumber numberWithDouble: offset], 2, 2);
    layOut(200);
    expectLine(name, above + below + fabs(raise), below + MAX(-raise, 0));
    CHECK(NEAR(y(2), y(0) - raise), name);
    CHECK(NEAR(y(4), y(0)), name);
    expectString(name, 2 * (above + below) + fabs(raise));
}

static void attached(const char *name, CGFloat offset, CGFloat height, CGFloat raise) {
    start(@"ab\uFFFCcd\nnext");
    attach(offset, height, 2);
    set(NSBaselineOffsetAttributeName, [NSNumber numberWithDouble: raise], 2, 1);
    layOut(200);
    CGFloat bottom = MAX(below, MAX(-raise, 0) - offset);
    expectLine(name, MAX(above, offset + height + MAX(raise, 0)) + bottom, bottom);
    CHECK(NEAR(y(2), y(0) - offset - raise), name);
    CHECK(NEAR(y(3), y(0)), name);
}

// Draws the text into a flipped bitmap and answers the rows that are red just right of the start of the glyph.
static NSRange drawnRows(NSUInteger glyph) {
    NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: 100 pixelsHigh: 100
            bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO colorSpaceName: NSDeviceRGBColorSpace
            bytesPerRow: 400 bitsPerPixel: 32] autorelease];
    CGContextRef context = [[NSGraphicsContext graphicsContextWithBitmapImageRep: bitmap] CGContext];
    CGContextTranslateCTM(context, 0, 100);
    CGContextScaleCTM(context, 1, -1);
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithCGContext: context flipped: YES]];
    [manager drawGlyphsForGlyphRange: NSMakeRange(0, [manager numberOfGlyphs]) atPoint: NSZeroPoint];
    [NSGraphicsContext restoreGraphicsState];
    NSRange rows = NSMakeRange(0, 0);
    int column = (int) [manager locationForGlyphAtIndex: glyph].x + 5;
    for (int row = 0; row < 100; row++) {
        const unsigned char *pixel = [bitmap bitmapData] + row * 400 + column * 4;
        if (pixel[0] < 60 || pixel[1] > pixel[0] / 2) // a thin line can be drawn faintly
            continue;
        if (rows.length == 0)
            rows.location = row;
        rows.length = row + 1 - rows.location;
    }
    return rows;
}

int main(void) {
    @autoreleasepool {
        font = [NSFont fontWithName: @"Helvetica" size: 20];
        start(@"First");
        layOut(200);
        above = y(0);
        below = line(0).size.height - above;
        CGFloat plain = above + below;

        styled("no attributes", 0, 0, 0, plain);
        styled("half", 0.5, 0, 0, plain * 0.5);
        styled("one and a half", 1.5, 0, 0, plain * 1.5);
        styled("negative multiple", -1, 0, 0, plain);
        styled("small minimum", 0, 5, 0, plain);
        styled("minimum", 0, 60, 0, 60);
        styled("large maximum", 0, 0, 60, plain);
        styled("maximum", 0, 0, 12, 12);
        styled("minimum over maximum", 0, 60, 50, 50);
        styled("multiple and maximum", 3, 0, 50, 50);
        styled("multiple and minimum", 0.5, 18, 0, 18);

        start(@"First\n");
        [style setLineHeightMultiple: 1.5];
        layOut(200);
        CHECK(NEAR([manager extraLineFragmentRect].size.height, plain * 1.5), "the line after the last newline");

        start(@"First\nSecond");
        [style setLineHeightMultiple: 1.5];
        [style setLineSpacing: 5];
        [style setParagraphSpacingBefore: 3];
        [style setParagraphSpacing: 7];
        layOut(200);
        CHECK(NEAR(line(0).size.height, plain * 1.5 + 5 + 7), "with spacing");
        CHECK(NEAR(y(0), plain * 1.5 - below), "with spacing");
        NSRect used = [manager lineFragmentUsedRectForGlyphAtIndex: 6 effectiveRange: NULL];
        CHECK(NEAR(used.origin.y, line(6).origin.y + 3) && NEAR(used.size.height, plain * 1.5), "with spacing");

        raised("raised", 6);
        raised("raised far", 30);
        raised("raised by a fraction", 0.7);
        raised("lowered", -6);

        start(@"First");
        set(NSBaselineOffsetAttributeName, [NSNumber numberWithInt: 6], 2, 2);
        [style setLineHeightMultiple: 1.5];
        layOut(200);
        expectLine("raised, one and a half", (plain + 6) * 1.5, below);
        CHECK(NEAR(y(2), y(0) - 6), "raised, one and a half");

        CGFloat step = plain * 2 / 5;
        leveled("superscript", @1, 0, ceil(step));
        leveled("subscript", @-1, 0, ceil(-step));
        leveled("second superscript", @2, 0, ceil(2 * step));
        leveled("second subscript", @-2, 0, ceil(-2 * step));
        leveled("superscript of a fraction", @1.7, 0, ceil(step));
        leveled("no superscript", @0, 0, 0);
        leveled("raised superscript", @1, 5, ceil(step) + 5);
        leveled("raised subscript", @-1, 5, ceil(-step) + 5);

        // The height of the raised text's own font counts, also for an attachment.
        NSFont *small = [NSFont fontWithName: @"Helvetica" size: 10];
        CGFloat smallStep = ceil([[[[NSLayoutManager alloc] init] autorelease] defaultLineHeightForFont: small] * 2 / 5);
        start(@"First");
        set(NSFontAttributeName, small, 2, 1);
        set(NSSuperscriptAttributeName, @1, 2, 1);
        layOut(200);
        CHECK(NEAR(y(2), y(0) - smallStep) && NEAR(line(0).size.height, plain), "small superscript");
        start(@"ab\uFFFCcd");
        attach(4, 40, 2);
        set(NSSuperscriptAttributeName, @1, 2, 1);
        layOut(200);
        expectLine("superscript attachment", 44 + ceil(step) + below, below);
        CHECK(NEAR(y(2), y(0) - 4 - ceil(step)), "superscript attachment");

        attached("small attachment", 0, 10, 0);
        attached("tall attachment", 0, 40, 0);
        attached("attachment with an offset", 4, 40, 0);
        attached("attachment with a negative offset", -10, 40, 0);
        attached("attachment below", -10, 10, 0);
        attached("raised attachment", 0, 40, 6);
        attached("lowered attachment", 0, 40, -6);
        attached("lowered attachment with an offset", 4, 40, -6);

        start(@"\uFFFC\nnext");
        attach(0, 10, 0);
        layOut(200);
        expectLine("only an attachment", 10, 0);
        CHECK(NEAR(line(2).origin.y, 10), "only an attachment");

        // A string of only an attachment is measured with the room of the font.
        start(@"\uFFFC");
        attach(0, 10, 0);
        expectString("string of a small attachment", plain);
        start(@"\uFFFC");
        attach(0, 40, 0);
        expectString("string of a tall attachment", 40 + below);

        start(@"\uFFFC");
        attach(0, 0, 0);
        layOut(200);
        CHECK([manager firstUnlaidCharacterIndex] == 1, "an attachment without a size is laid out");

        // The newline of a line adds nothing to it.
        start(@"First\nnext");
        set(NSFontAttributeName, [NSFont fontWithName: @"Helvetica" size: 60], 5, 1);
        layOut(200);
        expectLine("newline in a large font", plain, below);

        // A tall fragment that wraps to the next line leaves nothing in the line before.
        start(@"aaaa bbbbbbbb");
        set(NSBaselineOffsetAttributeName, [NSNumber numberWithInt: 30], 9, 4);
        CGFloat width = [[text attributedSubstringFromRange: NSMakeRange(0, 10)] size].width;
        layOut(width);
        expectLine("before a wrapped word", plain, below);
        CHECK(NEAR(line(5).origin.y, plain) && NEAR(line(5).size.height, plain + 30), "a wrapped word");

        // A word that goes to the next line whole leaves nothing in the line before either, and a tall one before it stays.
        start(@"aaaa bbbb");
        set(NSFontAttributeName, [NSFont fontWithName: @"Helvetica" size: 60], 5, 4);
        layOut([[text attributedSubstringFromRange: NSMakeRange(0, 6)] size].width - 5);
        expectLine("before a wrapped large word", plain, below);
        start(@"aaaabbbb");
        set(NSFontAttributeName, [NSFont fontWithName: @"Helvetica" size: 60], 4, 4);
        [style setLineBreakMode: NSLineBreakByCharWrapping];
        layOut([[text attributedSubstringFromRange: NSMakeRange(0, 4)] size].width + 5);
        CHECK(NEAR(line(4).origin.y, plain), "wrapped before a large character");
        expectLine("wrapped before a large character", plain, below);
        start(@"aaaa bbbb ccdd");
        set(NSBaselineOffsetAttributeName, [NSNumber numberWithInt: 10], 0, 4);
        set(NSBaselineOffsetAttributeName, [NSNumber numberWithInt: 30], 12, 2);
        layOut([[text attributedSubstringFromRange: NSMakeRange(0, 12)] size].width + 3);
        CHECK(NEAR(line(0).size.height, plain + 10) && NEAR(y(0), above), "raised word before a wrapped one");
        CHECK(NEAR([[manager typesetter] baselineOffsetInLayoutManager: manager glyphIndex: 0], below), "raised word before a wrapped one");
        CHECK(NEAR(line(10).origin.y, plain + 10), "raised word before a wrapped one");

        // An attachment is drawn upwards from its place in the line.
        start(@"ab\uFFFCcd");
        attach(4, 40, 2);
        [style setLineHeightMultiple: 1.5];
        layOut(200);
        NSRange rows = drawnRows(2);
        if (fabs(NSMaxRange(rows) - y(2)) > 1 || fabs(rows.location - (y(2) - 40)) > 1) {
            failures++;
            printf("FAIL drawn attachment: rows %lu to %lu, expected %g to %g\n", (unsigned long) rows.location,
                   (unsigned long) NSMaxRange(rows), y(2) - 40, y(2));
        }

        // Underline and strikethrough keep their distance from the baseline of the text.
        for (int i = 0; i < 2; i++) {
            CGFloat distance = 0;
            for (int variant = 0; variant < 4; variant++) {
                start(@"\u00A0\u00A0\u00A0");
                set(i == 0 ? NSUnderlineStyleAttributeName : NSStrikethroughStyleAttributeName, [NSNumber numberWithInt: 1], 0, 3);
                set(NSForegroundColorAttributeName, [NSColor redColor], 0, 3);
                if (variant == 1)
                    [style setLineHeightMultiple: 2];
                if (variant > 1)
                    set(NSBaselineOffsetAttributeName, [NSNumber numberWithInt: variant == 2 ? 10 : -10], 0, 3);
                layOut(200);
                rows = drawnRows(0);
                CGFloat here = rows.location - y(0);
                if (variant == 0)
                    distance = here;
                if (rows.length == 0 || fabs(here - distance) > 1) {
                    failures++;
                    printf("FAIL decoration %d, variant %d: %g from the baseline, expected %g\n", i, variant, here, distance);
                }
            }
        }
    }
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
