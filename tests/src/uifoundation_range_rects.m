// CFLAGS: -framework AppKit
// The rects of a range of glyphs, as the selection, a background colour and boundingRectForGlyphRange: use them. All of it also
// holds on macOS 26.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
static NSTextStorage *storage;
static NSLayoutManager *manager;
static NSTextContainer *container;
static NSFont *font;

static void layOut(NSString *text, NSParagraphStyle *style) {
    NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: font, NSFontAttributeName, style,
                                                                           NSParagraphStyleAttributeName, nil];
    [storage setAttributedString: [[[NSAttributedString alloc] initWithString: text attributes: attributes] autorelease]];
    [manager glyphRangeForTextContainer: container];
}

static void color(NSUInteger location, NSUInteger length) {
    [storage addAttribute: NSForegroundColorAttributeName value: [NSColor redColor] range: NSMakeRange(location, length)];
    [manager glyphRangeForTextContainer: container];
}

static CGFloat startOf(NSUInteger glyph) {
    return [manager locationForGlyphAtIndex: glyph].x;
}

static CGFloat endOf(NSUInteger glyph) {
    return startOf(glyph) + [@"W" sizeWithAttributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]].width;
}

static NSRect lineOf(NSUInteger glyph) {
    return [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL];
}

static NSRect usedOf(NSUInteger glyph) {
    return [manager lineFragmentUsedRectForGlyphAtIndex: glyph effectiveRange: NULL];
}

// Keeps what is filled behind the text.
@interface BackgroundManager : NSLayoutManager
@end

static NSRange filled;
static NSUInteger fills;

@implementation BackgroundManager
- (void) fillBackgroundRectArray: (const NSRect *) rects count: (NSUInteger) count forCharacterRange: (NSRange) range color: (NSColor *) color {
    filled = range;
    fills++;
}
@end

// The rects of one line, joined: one for every run of the text would be fine too.
static NSRect rectInLine(NSRange range, NSRange selected, NSUInteger glyph) {
    NSUInteger count = 0;
    NSRect *rects = [manager rectArrayForGlyphRange: range withinSelectedGlyphRange: selected inTextContainer: container rectCount: &count];
    NSRect line = lineOf(glyph), joined = NSZeroRect;
    BOOL found = NO;
    for (NSUInteger i = 0; i < count; i++) {
        if (NSMinY(rects[i]) < NSMinY(line) - 0.01 || NSMinY(rects[i]) >= NSMaxY(line) - 0.01)
            continue;
        if (found) {
            CGFloat right = MAX(NSMaxX(joined), NSMaxX(rects[i])), bottom = MAX(NSMaxY(joined), NSMaxY(rects[i]));
            joined.origin.x = MIN(NSMinX(joined), NSMinX(rects[i]));
            joined.origin.y = MIN(NSMinY(joined), NSMinY(rects[i]));
            joined.size = NSMakeSize(right - joined.origin.x, bottom - joined.origin.y);
        } else {
            joined = rects[i];
        }
        found = YES;
    }
    return joined;
}

// The rect in the line of the glyph, for a selection and for any other range.
static void expectRect(const char *name, NSRange range, NSUInteger glyph, CGFloat left, CGFloat right, CGFloat top, CGFloat bottom) {
    for (int selected = 0; selected < 2; selected++) {
        NSRect rect = rectInLine(range, selected ? range : NSMakeRange(NSNotFound, 0), glyph);
        if (fabs(NSMinX(rect) - left) > 0.05 || fabs(NSMaxX(rect) - right) > 0.05 || fabs(NSMinY(rect) - top) > 0.05 ||
            fabs(NSMaxY(rect) - bottom) > 0.05) {
            failures++;
            printf("FAIL %s, %s: x %.2f to %.2f, y %.2f to %.2f, expected x %.2f to %.2f, y %.2f to %.2f\n", name,
                   selected ? "selected" : "plain", NSMinX(rect), NSMaxX(rect), NSMinY(rect), NSMaxY(rect), left, right, top, bottom);
        }
    }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        font = [NSFont fontWithName: @"Helvetica" size: 20];
        storage = [[NSTextStorage alloc] init];
        manager = [[BackgroundManager alloc] init];
        [storage addLayoutManager: manager];
        container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(100, 10000)];
        [manager addTextContainer: container];

        for (int centered = 0; centered < 2; centered++) {
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setAlignment: centered ? NSCenterTextAlignment : NSLeftTextAlignment];
            [style setLineSpacing: 4];
            [style setParagraphSpacing: 7];
            CGFloat left = [container lineFragmentPadding], right = 100 - left;

            // A range ends at its last letter, also where another run follows, or the end of the line.
            layOut(@"WWWW\nWW", style);
            color(1, 1);
            expectRect("run in a line", NSMakeRange(1, 1), 0, startOf(1), endOf(1), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("first run", NSMakeRange(0, 1), 0, startOf(0), endOf(0), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("two runs", NSMakeRange(0, 2), 0, startOf(0), endOf(1), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("up to the newline", NSMakeRange(2, 2), 0, startOf(2), endOf(3), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("last line", NSMakeRange(5, 2), 5, startOf(5), endOf(6), NSMinY(usedOf(5)), NSMaxY(usedOf(5)));

            // The newline fills the rest of its line, without the padding.
            expectRect("with the newline", NSMakeRange(2, 3), 0, startOf(2), right, NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("only the newline", NSMakeRange(4, 1), 0, startOf(4), right, NSMinY(usedOf(0)), NSMaxY(usedOf(0)));

            // A range over two lines leaves no gap between them.
            expectRect("goes on", NSMakeRange(1, 5), 0, startOf(1), right, NSMinY(lineOf(0)), NSMaxY(lineOf(0)));
            expectRect("comes from the line before", NSMakeRange(1, 5), 5, left, endOf(5), NSMinY(usedOf(5)), NSMaxY(usedOf(5)));

            // Lines that wrap, with and without the space between them.
            layOut(@"WWW WWW WWW", style);
            expectRect("wrapped, without the space", NSMakeRange(0, 3), 0, startOf(0), endOf(2), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("wrapped, only the space", NSMakeRange(3, 1), 0, startOf(3), startOf(3) +
                       [@" " sizeWithAttributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]].width,
                       NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
            expectRect("three lines, the first", NSMakeRange(2, 7), 0, startOf(2), right, NSMinY(lineOf(0)), NSMaxY(lineOf(0)));
            expectRect("three lines, the second", NSMakeRange(2, 7), 4, left, right, NSMinY(lineOf(4)), NSMaxY(lineOf(4)));
            expectRect("three lines, the third", NSMakeRange(2, 7), 8, left, endOf(8), NSMinY(usedOf(8)), NSMaxY(usedOf(8)));

            // An empty line.
            layOut(@"W\n\nW", style);
            expectRect("empty line", NSMakeRange(2, 1), 2, startOf(2), right, NSMinY(usedOf(2)), NSMaxY(usedOf(2)));

            // Spacing before a paragraph belongs to its own line.
            [style setParagraphSpacingBefore: 9];
            layOut(@"WW\nWW\nWW", style);
            expectRect("spacing before, first line", NSMakeRange(1, 7), 0, startOf(1), right, NSMinY(lineOf(0)), NSMaxY(lineOf(0)));
            expectRect("spacing before, line between", NSMakeRange(1, 7), 3, left, right, NSMinY(lineOf(3)), NSMaxY(lineOf(3)));
            expectRect("spacing before, last line", NSMakeRange(1, 7), 6, left, endOf(7), NSMinY(lineOf(6)), NSMaxY(usedOf(6)));
            expectRect("spacing before, only the last line", NSMakeRange(6, 2), 6, startOf(6), endOf(7), NSMinY(usedOf(6)), NSMaxY(usedOf(6)));
        }

        // A tab is as wide as its room, also at the end of a range.
        NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
        layOut(@"W\tW", style);
        expectRect("tab", NSMakeRange(1, 1), 0, startOf(1), startOf(2), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
        expectRect("letter and tab", NSMakeRange(0, 2), 0, startOf(0), startOf(2), NSMinY(usedOf(0)), NSMaxY(usedOf(0)));

        // Right to left: the line ends on the left.
        [style setAlignment: NSCenterTextAlignment];
        [style setBaseWritingDirection: NSWritingDirectionRightToLeft];
        layOut(@"\u05D0\n\u05D1\u05D2", style);
        CGFloat width = [@"\u05D0" sizeWithAttributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]].width;
        CGFloat padding = [container lineFragmentPadding];
        expectRect("right to left, letter", NSMakeRange(0, 1), 0, startOf(0), startOf(0) + width, NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
        expectRect("right to left, with the newline", NSMakeRange(0, 2), 0, padding, startOf(0) + width, NSMinY(usedOf(0)), NSMaxY(usedOf(0)));
        expectRect("right to left, next line", NSMakeRange(0, 3), 2, startOf(2), 100 - padding, NSMinY(usedOf(2)), NSMaxY(usedOf(2)));

        // Both directions in a line: a rect never grows over text that is not in the range.
        [style setAlignment: NSLeftTextAlignment];
        [style setBaseWritingDirection: NSWritingDirectionLeftToRight];
        layOut(@"WW \u05D0\u05D1\u05D2 \u05D3\u05D4\u05D5\u05D6\u05D7", style);
        expectRect("Hebrew from the line before", NSMakeRange(4, 4), 7, startOf(7), 100 - padding, NSMinY(usedOf(7)), NSMaxY(usedOf(7)));
        [style setLineBreakMode: NSLineBreakByCharWrapping];
        layOut(@"WWW\u05D0\u05D1\u05D0\u05D1\u05D0\u05D1\u05D0\u05D1", style);
        NSRange line;
        [manager lineFragmentRectForGlyphAtIndex: 3 effectiveRange: &line];
        NSUInteger last = NSMaxRange(line) - 1;
        while (last + 1 < [manager numberOfGlyphs] && NSMinY(lineOf(last + 1)) == NSMinY(lineOf(3)))
            last++;
        NSRect hebrew = rectInLine(NSMakeRange(3, [manager numberOfGlyphs] - 3), NSMakeRange(NSNotFound, 0), 3);
        if (fabs(NSMinX(hebrew) - startOf(last)) > 0.05) {
            failures++;
            printf("FAIL Hebrew after Latin that goes on: from x %.2f, expected %.2f\n", NSMinX(hebrew), startOf(last));
        }
        [style setLineBreakMode: NSLineBreakByWordWrapping];
        [style setBaseWritingDirection: NSWritingDirectionRightToLeft];
        layOut(@"\u05D0\u05D1\u05D2 WW WW \u05D3\u05D4", style);
        expectRect("Latin from the line before", NSMakeRange(0, 8), 7, startOf(7), endOf(7), NSMinY(usedOf(7)), NSMaxY(usedOf(7)));

        // A background is not divided where only the text colour changes.
        layOut(@"WWW WWW", [NSParagraphStyle defaultParagraphStyle]);
        [storage addAttribute: NSBackgroundColorAttributeName value: [NSColor yellowColor] range: NSMakeRange(0, 6)];
        color(4, 1);
        NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: 100 pixelsHigh: 100
                bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO colorSpaceName: NSCalibratedRGBColorSpace
                bytesPerRow: 0 bitsPerPixel: 0] autorelease];
        [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithBitmapImageRep: bitmap]];
        [manager drawBackgroundForGlyphRange: NSMakeRange(0, 7) atPoint: NSZeroPoint];
        if (fills != 1 || !NSEqualRanges(filled, NSMakeRange(0, 6))) {
            failures++;
            printf("FAIL background: %lu parts, the last %lu+%lu\n", (unsigned long) fills, (unsigned long) filled.location,
                   (unsigned long) filled.length);
        }

        // The bounding rect joins them.
        layOut(@"WWWW\nWW", [NSParagraphStyle defaultParagraphStyle]);
        color(1, 1);
        NSRect bounds = [manager boundingRectForGlyphRange: NSMakeRange(1, 1) inTextContainer: container];
        if (fabs(NSMinX(bounds) - startOf(1)) > 0.05 || fabs(NSMaxX(bounds) - endOf(1)) > 0.05) {
            failures++;
            printf("FAIL bounding rect: x %.2f to %.2f\n", NSMinX(bounds), NSMaxX(bounds));
        }
        printf(failures ? "%d checks failed\n" : "PASS\n", failures);
    }
    return failures ? 1 : 0;
}
