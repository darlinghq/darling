// CFLAGS: -framework AppKit
//
// The head indents, the tail indent and the first line indent of a paragraph in the lines that NSLayoutManager makes. The
// expected values were observed on macOS 26, where this test passes too. Widths of text are measured, not assumed.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
static NSTextStorage *storage;
static NSLayoutManager *manager;
static NSTextContainer *container;
static NSFont *font;

static void expectNear(const char *name, const char *what, CGFloat got, CGFloat expected) {
    if (fabs(got - expected) > 0.6) {
        failures++;
        printf("FAIL %s: %s at %.2f, expected %.2f\n", name, what, got, expected);
    }
}

static NSMutableParagraphStyle *styleWith(CGFloat first, CGFloat head, CGFloat tail) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setFirstLineHeadIndent: first];
    [style setHeadIndent: head];
    [style setTailIndent: tail];
    return style;
}

static void layOut(NSString *text, NSParagraphStyle *style) {
    NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: font, NSFontAttributeName, style,
                                                                           NSParagraphStyleAttributeName, nil];
    [storage setAttributedString: [[[NSAttributedString alloc] initWithString: text attributes: attributes] autorelease]];
    [manager glyphRangeForTextContainer: container];
}

static NSRange lineOf(NSUInteger glyph) {
    NSRange line;
    [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &line];
    // Attribute runs and spaces can split a line into fragments.
    CGFloat y = NSMinY([manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL]);
    NSUInteger end = NSMaxRange(line), start = line.location;
    while (end < [manager numberOfGlyphs] && NSMinY([manager lineFragmentRectForGlyphAtIndex: end effectiveRange: NULL]) == y)
        end++;
    while (start > 0 && NSMinY([manager lineFragmentRectForGlyphAtIndex: start - 1 effectiveRange: NULL]) == y)
        start--;
    return NSMakeRange(start, end - start);
}

// Every line reaches from one end of the container to the other, whatever the indents and the alignment.
static void expectWholeLines(const char *name, CGFloat width) {
    for (NSUInteger glyph = 0; glyph < [manager numberOfGlyphs];) {
        NSRange line = lineOf(glyph);
        expectNear(name, "start of the fragment", NSMinX([manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL]), 0);
        glyph = NSMaxRange(line);
        expectNear(name, "end of the fragment", NSMaxX([manager lineFragmentRectForGlyphAtIndex: glyph - 1 effectiveRange: NULL]), width);
    }
}

static CGFloat startOf(NSUInteger glyph) {
    return [manager locationForGlyphAtIndex: glyph].x;
}

// The right edge of the last letter in the line of a glyph.
static CGFloat endOf(NSUInteger glyph) {
    NSUInteger last = NSMaxRange(lineOf(glyph)) - 1;
    while ([[storage string] characterAtIndex: last] != 'W')
        last--;
    return startOf(last) + [@"W" sizeWithAttributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]].width;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        font = [NSFont fontWithName: @"Helvetica" size: 20];
        if (font == nil)
            font = [NSFont systemFontOfSize: 20];
        NSDictionary *plain = [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName];
        CGFloat three = [@"WWW WWW WWW" sizeWithAttributes: plain].width;
        storage = [[NSTextStorage alloc] init];
        manager = [[NSLayoutManager alloc] init];
        [storage addLayoutManager: manager];
        container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(100, 10000)];
        [manager addTextContainer: container];

        // Three words fit in a line without indents, two in one with them. The first paragraph has two lines.
        NSString *text = @"WWW WWW WWW WWW\nWW\n";
        for (int padding = 0; padding <= 5; padding += 5) {
            CGFloat width = ceil(three) + 2 * padding + 6;
            [container setLineFragmentPadding: padding];
            [container setContainerSize: NSMakeSize(width, 10000)];

            struct { const char *name; CGFloat first, head, tail; } cases[] = {
                {"none", 0, 0, 0},
                {"first line", 30, 0, 0},
                {"hanging", 0, 30, 0},
                {"both", 20, 40, 0},
                {"tail from the end", 0, 0, -40},
                {"tail from the start", 0, 0, width - 2 * padding - 40},
                {"all", 20, 40, -20},
                {"a tail outside", 0, 0, width + 50},
                {"negative heads", -20, -10, 0},
            };
            for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
                const char *name = cases[i].name;
                CGFloat first = MAX(cases[i].first, 0), head = MAX(cases[i].head, 0), tail = cases[i].tail;
                CGFloat limit = tail > 0 ? MIN(padding + tail, width - padding) : width - padding + tail;
                NSMutableParagraphStyle *style = styleWith(cases[i].first, cases[i].head, tail);
                layOut(text, style);
                NSUInteger second = NSMaxRange(lineOf(0)), paragraph = 16;
                if (second != (first > 0 || limit < width - padding ? 8 : 12)) {
                    failures++;
                    printf("FAIL %s: the second line starts with character %lu\n", name, (unsigned long) second);
                    continue;
                }
                expectNear(name, "first line", startOf(0), padding + first);
                expectNear(name, "second line", startOf(second), padding + head);
                expectNear(name, "next paragraph", startOf(paragraph), padding + first);
                expectWholeLines(name, width);
                expectNear(name, "used part of the second line",
                           NSMinX([manager lineFragmentUsedRectForGlyphAtIndex: second effectiveRange: NULL]), head);
                // Without padding the used rect of the empty last line starts where text would. A tail indent outside the
                // container moves it out of there on macOS, which nothing should rely on.
                BOOL checksEmptyLine = padding == 0 && tail <= width;
                if (padding == 0 && second == 8) // the space that the line is broken after is part of it
                    expectNear(name, "width of the first line", [manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL].size.width,
                               [@"WWW WWW W" sizeWithAttributes: plain].width - [@"W" sizeWithAttributes: plain].width);
                if (checksEmptyLine)
                    expectNear(name, "empty last line", NSMinX([manager extraLineFragmentUsedRect]), first);

                [style setAlignment: NSRightTextAlignment];
                layOut(text, style);
                expectNear(name, "right aligned first line ends", endOf(0), limit);
                expectNear(name, "right aligned second line ends", endOf(NSMaxRange(lineOf(0))), limit);
                expectWholeLines(name, width);
                if (checksEmptyLine)
                    expectNear(name, "right aligned empty last line", NSMinX([manager extraLineFragmentUsedRect]), limit);

                [style setAlignment: NSCenterTextAlignment];
                layOut(text, style);
                expectWholeLines(name, width);
                expectNear(name, "middle of a centered line", (startOf(paragraph) + endOf(paragraph)) / 2, (padding + first + limit) / 2);
                if (checksEmptyLine)
                    expectNear(name, "centered empty last line", NSMinX([manager extraLineFragmentUsedRect]), (first + limit) / 2);

                [style setAlignment: NSJustifiedTextAlignment];
                layOut(text, style);
                expectNear(name, "justified first line", startOf(0), padding + first);
                expectNear(name, "justified first line ends", endOf(0), limit);
                expectWholeLines(name, width);

                // In a right-to-left paragraph the heads are on the right.
                [style setAlignment: NSNaturalTextAlignment];
                [style setBaseWritingDirection: NSWritingDirectionRightToLeft];
                layOut(text, style);
                expectNear(name, "right-to-left second line ends", endOf(NSMaxRange(lineOf(0))), width - padding - head);
                expectNear(name, "right-to-left paragraph ends", endOf(paragraph), width - padding - first);
                [style setAlignment: NSLeftTextAlignment];
                layOut(text, style);
                expectNear(name, "left aligned right-to-left line", startOf(paragraph), width - limit);
            }

            // The direction of the style decides where a paragraph is, not that of its letters.
            NSMutableParagraphStyle *style = styleWith(0, 0, 0);
            [style setBaseWritingDirection: NSWritingDirectionLeftToRight];
            layOut(@"\u05D0\u05D1", style);
            expectNear("Hebrew from left to right", "start", NSMinX([manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL]), 0);
            [style setBaseWritingDirection: NSWritingDirectionRightToLeft];
            layOut(@"\u05D0\u05D1", style);
            expectNear("Hebrew from right to left", "end", NSMaxX([manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL]), width);

            // A line broken inside a word is as wide as the letters that it keeps.
            for (int byCharacter = 0; byCharacter < 2; byCharacter++) {
                style = styleWith(0, 0, 0);
                [style setAlignment: NSRightTextAlignment];
                [style setLineBreakMode: byCharacter ? NSLineBreakByCharWrapping : NSLineBreakByWordWrapping];
                layOut(@"WWWWWWWWWWWWWWWW", style);
                expectNear(byCharacter ? "by character" : "long word", "first line ends", endOf(0), width - padding);
                expectNear(byCharacter ? "by character" : "long word", "second line ends", endOf(NSMaxRange(lineOf(0))), width - padding);
            }

            // Text added at the end is laid out from the middle of the paragraph.
            layOut(@"WWW WWW WWW WWW WWW", styleWith(20, 40, 0));
            [storage replaceCharactersInRange: NSMakeRange([storage length], 0) withString: @" WWW"];
            [manager glyphRangeForTextContainer: container];
            expectNear("added text", "second line", startOf(8), padding + 40);
            expectNear("added text", "third line", startOf(16), padding + 40);

            // A line separator does not start a paragraph.
            layOut(@"WW\u2028WW\n\nWW", styleWith(20, 40, 0));
            expectNear("line separator", "second line", startOf(3), padding + 40);
            expectNear("empty line", "text", startOf(6), padding + 20);

            // Nor does it end one: only a real paragraph has spacing before and after.
            unichar separators[] = {0x2028, 0x000B, 0x0085, 0x2029, '\n'};
            for (int i = 0; i < 5; i++) {
                BOOL paragraphs = i >= 3;
                NSString *separator = [NSString stringWithCharacters: &separators[i] length: 1];
                NSString *name = [NSString stringWithFormat: @"U+%04X", separators[i]];
                style = styleWith(20, 40, 0);
                [style setLineSpacing: 5];
                [style setParagraphSpacing: 9];
                [style setParagraphSpacingBefore: 3];
                layOut([NSString stringWithFormat: @"WW%@WW", separator], style);
                CGFloat line = [manager lineFragmentUsedRectForGlyphAtIndex: 3 effectiveRange: NULL].size.height;
                expectNear([name UTF8String], "height of the second line", [manager lineFragmentRectForGlyphAtIndex: 3 effectiveRange: NULL].size.height,
                           line + (paragraphs ? 3 : 0));
                expectNear([name UTF8String], "height of the first line", [manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL].size.height,
                           line + 5 + (paragraphs ? 9 : 0));
                expectNear([name UTF8String], "second line", startOf(3), padding + (paragraphs ? 20 : 40));
                // At the end of the text an empty line follows it.
                [style setParagraphSpacingBefore: 0];
                layOut([@"WW" stringByAppendingString: separator], style);
                expectNear([name UTF8String], "top of the empty last line", NSMinY([manager extraLineFragmentRect]), line + 5 + (paragraphs ? 9 : 0));
                expectNear([name UTF8String], "height of the empty last line", [manager extraLineFragmentRect].size.height, line);
                if (padding == 0)
                    expectNear([name UTF8String], "empty last line", NSMinX([manager extraLineFragmentUsedRect]), paragraphs ? 20 : 40);
            }

            // Indents that leave no room: one letter in a line, at the tail indent.
            struct { const char *name; CGFloat first, head, tail, start; } narrow[] = {
                {"beyond the line", width + 50, width + 50, 0, width - padding},
                {"head after tail", 100, 100, 60, padding + 60},
                {"tail before the line", 0, 0, -width - 100, padding},
            };
            for (size_t i = 0; i < sizeof(narrow) / sizeof(narrow[0]); i++) {
                layOut(@"WWWW", styleWith(narrow[i].first, narrow[i].head, narrow[i].tail));
                for (NSUInteger glyph = 0; glyph < 4; glyph++) {
                    expectNear(narrow[i].name, "letter", startOf(glyph), narrow[i].start);
                    if (lineOf(glyph).length != 1) {
                        failures++;
                        printf("FAIL %s: letter %lu is not alone in its line\n", narrow[i].name, (unsigned long) glyph);
                    }
                }
            }

            // The spaces before a word that does not fit keep the width of their own font.
            NSMutableParagraphStyle *right = styleWith(0, 0, 0);
            [right setAlignment: NSRightTextAlignment];
            layOut(@"WWW   WWWW", right);
            NSFont *large = [NSFont fontWithName: [font fontName] size: [font pointSize] * 4];
            [storage addAttribute: NSFontAttributeName value: large range: NSMakeRange(6, 4)];
            [manager glyphRangeForTextContainer: container];
            expectNear("larger next word", "first line", endOf(0), width - padding);
            if (lineOf(0).length != 6) {
                failures++;
                printf("FAIL larger next word: the first line has %lu letters\n", (unsigned long) lineOf(0).length);
            }

            // A container without a width.
            [container setContainerSize: NSMakeSize(0, 10000)];
            layOut(@"WWW WWW\nWW", styleWith(20, 40, 0));
            expectNear("no width", "first line", startOf(0), padding + 20);
            expectNear("no width", "next paragraph", startOf(8), padding + 20);
        }
        printf(failures ? "%d checks failed\n" : "PASS\n", failures);
    }
    return failures ? 1 : 0;
}
