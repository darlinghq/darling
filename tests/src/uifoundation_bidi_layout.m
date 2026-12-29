/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// CFLAGS: -framework AppKit
// NSLayoutManager displays bidirectional text in the order of the Unicode Bidirectional Algorithm, and its hit testing,
// selection rectangles and alignment follow. The expected orders are black-box observations of macOS 26.7.3.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <math.h>

static int failures;
static void expect(BOOL ok, int number, NSString *what)
{
    printf("%s case %d %s\n", ok ? "PASS" : "FAIL", number, [what UTF8String]);
    if (!ok)
        failures++;
}

struct testCase {
    NSString *string;
    NSWritingDirection direction;
    const char *order; // characters from left to right, "r" after those displayed right to left
};

static void runCase(int number, struct testCase test)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setBaseWritingDirection: test.direction];
    NSFont *font = [NSFont fontWithName: @"Helvetica" size: 20];
    NSDictionary *attributes = @{ NSFontAttributeName: font,
            NSParagraphStyleAttributeName: style };
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: test.string attributes: attributes] autorelease];
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(400, 1000)] autorelease];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager glyphRangeForTextContainer: container];

    NSArray *wanted = [[NSString stringWithUTF8String: test.order] componentsSeparatedByString: @" "];
    NSUInteger length = [test.string length];
    NSRect boxes[64];
    NSMutableArray *order = [NSMutableArray array];
    for (NSUInteger i = 0; i < length; i++) {
        // Where the glyph is displayed: what selecting it alone covers.
        NSUInteger count = 0;
        NSRect *rects = [manager rectArrayForGlyphRange: NSMakeRange(i, 1) withinSelectedGlyphRange: NSMakeRange(i, 1)
                                        inTextContainer: container rectCount: &count];
        boxes[i] = count ? rects[0] : NSZeroRect;
        [order addObject: @(i)];
    }
    NSRect *b = boxes;
    [order sortUsingComparator: ^(id x, id y) {
        return NSMidX(b[[x intValue]]) < NSMidX(b[[y intValue]]) ? NSOrderedAscending : NSOrderedDescending;
    }];
    NSMutableString *got = [NSMutableString string];
    for (NSUInteger v = 0; v < length && v < [wanted count]; v++)
        [got appendFormat: v ? @" %@%@" : @"%@%@", order[v], [wanted[v] hasSuffix: @"r"] ? @"r" : @""];
    expect([got isEqualToString: [wanted componentsJoinedByString: @" "]], number,
            [NSString stringWithFormat: @"order %@ (expected %s)", got, test.order]);

    // Natural alignment is left unless the paragraph's writing direction is set to right to left.
    NSRect used = [manager usedRectForTextContainer: container];
    expect((used.origin.x > 100) == (test.direction == NSWritingDirectionRightToLeft), number, @"alignment");

    // Next to the middle of a character: it, with the distance measured from its leading edge.
    BOOL hits = YES;
    for (NSString *item in wanted) {
        NSUInteger i = [item intValue];
        BOOL rightToLeft = [item hasSuffix: @"r"];
        for (int side = 0; side < 2; side++) {
            CGFloat fraction = -1;
            NSPoint point = NSMakePoint(NSMidX(boxes[i]) + (side ? 1.5 : -1.5), NSMidY(boxes[i]));
            NSUInteger glyph = [manager glyphIndexForPoint: point inTextContainer: container
                            fractionOfDistanceThroughGlyph: &fraction];
            if (glyph != i || (fraction > 0.5) != ((side == 1) != rightToLeft)) {
                printf("     hit on %s side of %lu: %lu %.2f\n", side ? "right" : "left", (unsigned long) i,
                        (unsigned long) glyph, fraction);
                hits = NO;
            }
        }
    }
    expect(hits, number, @"hit testing");

    // A selection covers the selected characters and no others, wherever they are displayed.
    // For the line with the percentage macOS also covers characters between the parts of such a selection; it is
    // not compared here.
    for (NSUInteger from = 0; from < length && number != 6; from += 2) {
        NSRange selection = NSMakeRange(from, MIN((NSUInteger) 4, length - from));
        NSUInteger count = 0;
        NSRect *rects = [manager rectArrayForGlyphRange: selection withinSelectedGlyphRange: selection
                                        inTextContainer: container rectCount: &count];
        NSRect copy[64];
        for (NSUInteger r = 0; r < count && r < 64; r++)
            copy[r] = rects[r];
        BOOL covers = YES;
        for (NSUInteger i = 0; i < length; i++) {
            BOOL inside = NO;
            for (NSUInteger r = 0; r < count && r < 64; r++)
                inside = inside || (NSMidX(boxes[i]) > NSMinX(copy[r]) && NSMidX(boxes[i]) < NSMaxX(copy[r]));
            if (inside != NSLocationInRange(i, selection))
                covers = NO;
        }
        expect(covers, number, [NSString stringWithFormat: @"selection %@", NSStringFromRange(selection)]);
    }

    // A point past the end of a left-to-right paragraph that ends left to right is after its last character.
    if ([[wanted lastObject] intValue] == (int) length - 1) {
        CGFloat fraction = 0;
        NSUInteger glyph = [manager glyphIndexForPoint: NSMakePoint(390, NSMidY(boxes[0])) inTextContainer: container
                        fractionOfDistanceThroughGlyph: &fraction];
        expect(glyph + (fraction > 0.5) == length, number, @"hit past the end");
    }
}

static NSRect selectionOf(NSLayoutManager *manager, NSTextContainer *container, NSUInteger i)
{
    NSUInteger count = 0;
    NSRect *rects = [manager rectArrayForGlyphRange: NSMakeRange(i, 1) withinSelectedGlyphRange: NSMakeRange(i, 1)
                                    inTextContainer: container rectCount: &count];
    return count ? rects[0] : NSZeroRect;
}

// A wrapped line of a right-to-left paragraph: the space it ends with is at its left and takes no room.
static void runWrapped(int number, NSWritingDirection direction, NSString *before)
{
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setBaseWritingDirection: direction];
    NSDictionary *attributes = @{ NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 20],
            NSParagraphStyleAttributeName: style };
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: [before stringByAppendingString:
                                                                @"\u05D0\u05D1\u05D2 aaa bbb ccc ddd eee fff"]
                                                         attributes: attributes] autorelease];
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(130, 1000)] autorelease];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager glyphRangeForTextContainer: container];

    NSUInteger at = [before length];
    NSRect first = selectionOf(manager, container, at + 0), a = selectionOf(manager, container, at + 4);
    NSRect space = selectionOf(manager, container, at + 11), b = selectionOf(manager, container, at + 8);
    expect(NSMinY(selectionOf(manager, container, at + 12)) > NSMinY(a) && NSMinY(a) == NSMinY(first), number,
            @"wraps after the second word");
    expect(NSMinX(space) <= NSMinX(a) && NSMinX(a) < NSMinX(b) && NSMinX(b) < NSMinX(first), number,
            @"order of the wrapped line");
    if (direction == NSWritingDirectionRightToLeft)
        expect(fabs(NSMaxX(first) - 130) < 0.01, number, @"ends at the right margin");
    else
        expect(fabs(NSMinX(a)) < 0.01, number, @"starts at the left margin");
}

// A TextKit 1 text view, which asking for its layout manager makes of any text view, lays an Arabic or Hebrew paragraph
// of natural direction out at the left too (black-box, macOS 26.7.3, and 10.14.4 measured without a window). The
// TextKit 2 view of macOS 26 aligns it right.
static void runTextView(int number, NSString *string)
{
    NSTextView *view = [[[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 400, 200)] autorelease];
    NSLayoutManager *manager = [view layoutManager];
    [view setString: string];
    [manager ensureLayoutForTextContainer: [view textContainer]];
    NSRect used = [manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL];
    expect(used.origin.x < 1, number, @"alignment in a text view");
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        const NSWritingDirection natural = NSWritingDirectionNatural;
        struct testCase cases[] = {
            { @"abc \u05D0\u05D1\u05D2 def", natural,
              "0 1 2 3 6r 5r 4r 7 8 9 10" },
            { @"\u05D0\u05D1\u05D2 abc \u05D3\u05D4\u05D5", natural,
              "10r 9r 8r 7r 4 5 6 3r 2r 1r 0r" },
            { @"\u05E9\u05DC\u05D5\u05DD 123 \u05E2\u05D5\u05DC\u05DD", natural,
              "12r 11r 10r 9r 8r 5 6 7 4r 3r 2r 1r 0r" },
            { @"a (\u05D1\u05D2) d", natural,
              "0 1 2 4r 3r 5 6 7" },
            { @"\u05D0\u05D1 (cd) \u05D4", natural,
              "8r 7r 6r 4 5 3r 2r 1r 0r" },
            { @"Hello!", NSWritingDirectionRightToLeft,
              "5r 0 1 2 3 4" },
            { @"x \u05D0\u05D1 1.5% y", natural,
              "0 1 5 6 7 8 4r 3r 2r 9 10" },
            { @"\u05D0\u05D1\u05D2", NSWritingDirectionLeftToRight,
              "2r 1r 0r" },
        };
        for (int i = 0; i < (int) (sizeof(cases) / sizeof(*cases)); i++)
            runCase(i, cases[i]);
        runWrapped(8, NSWritingDirectionNatural, @"");
        runWrapped(9, NSWritingDirectionRightToLeft, @"");
        // A later paragraph is split at its changes of direction like the first.
        runWrapped(10, NSWritingDirectionNatural, @"one \u05E9\u05DC four\n");
        runTextView(11, @"\u0627\u0644\u0633\u0644\u0627\u0645");
        runTextView(12, @"\u05E9\u05DC\u05D5\u05DD");
    }
    if (failures) {
        printf("FAILED %d\n", failures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
