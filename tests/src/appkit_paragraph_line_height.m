/*
 * Copyright (C) 2026 Darling contributors
 *
 * The line height multiple and the minimum and maximum line height of a paragraph style set the height of its lines.
 * The multiple applies first. What they add to a line, or take from it, is above the text: the distance from the
 * baseline to the bottom of the line stays. Passes on macOS 26.7.3 (arm64).
 */
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static NSLayoutManager *layOut(NSAttributedString *text, CGFloat width, CGFloat height) {
    NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString: text];
    NSLayoutManager *manager = [[NSLayoutManager alloc] init];
    NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, height)];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager ensureLayoutForTextContainer: container];
    return manager;
}

static NSAttributedString *styled(NSAttributedString *text, CGFloat multiple, CGFloat minimum, CGFloat maximum) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setLineHeightMultiple: multiple];
    [style setMinimumLineHeight: minimum];
    [style setMaximumLineHeight: maximum];
    NSMutableAttributedString *copy = [[text mutableCopy] autorelease];
    [copy addAttribute: NSParagraphStyleAttributeName value: style range: NSMakeRange(0, [copy length])];
    return copy;
}

// Compares every line with the same line without a style, whose height is what the rules start from.
static void compare(const char *name, NSAttributedString *text, CGFloat width, CGFloat multiple, CGFloat minimum,
                    CGFloat maximum) {
    NSLayoutManager *plain = layOut(text, width, 10000);
    NSLayoutManager *manager = layOut(styled(text, multiple, minimum, maximum), width, 10000);
    NSUInteger glyph = 0, lines = 0, count = [manager numberOfGlyphs];
    CGFloat top = 0;
    while (glyph < count) {
        NSRange range, plainRange;
        NSRect before = [plain lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &plainRange];
        NSRect after = [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &range];
        CGFloat height = before.size.height * (multiple > 0 ? multiple : 1);
        if (maximum > 0)
            height = fmin(height, maximum);
        height = fmax(height, minimum);
        // Only for the first line: Darling's locations are relative to the container, not to the line.
        CGFloat baseline = lines > 0 ? 0 : [plain locationForGlyphAtIndex: glyph].y + height - before.size.height;
        CGFloat placed = lines > 0 ? 0 : [manager locationForGlyphAtIndex: glyph].y;
        if (fabs(after.size.height - height) > 0.01 || fabs(after.origin.y - top) > 0.01 || fabs(placed - baseline) > 0.01) {
            printf("FAIL %s, line %lu: top %g, height %g, baseline %g, expected %g, %g, %g\n", name, (unsigned long) lines,
                   after.origin.y, after.size.height, placed, top, height, baseline);
            failures++;
        }
        top += height;
        // Fragments of one line are next to each other.
        CGFloat line = after.origin.y;
        do
            glyph = NSMaxRange(range);
        while (glyph < count && [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &range].origin.y == line);
        lines++;
    }
    if (lines < 2) {
        printf("FAIL %s: %lu line(s)\n", name, (unsigned long) lines);
        failures++;
    }
}

int main(void) {
    @autoreleasepool {
        NSDictionary *small = @{NSFontAttributeName : [NSFont systemFontOfSize: 12]};
        NSDictionary *large = @{NSFontAttributeName : [NSFont systemFontOfSize: 24]};
        NSAttributedString *paragraphs = [[NSAttributedString alloc] initWithString: @"H\nH\nH" attributes: small];
        NSAttributedString *wrapped =
                [[NSAttributedString alloc] initWithString: @"one two three four five six seven" attributes: small];
        NSMutableAttributedString *mixed = [[NSMutableAttributedString alloc] initWithString: @"one " attributes: small];
        [mixed appendAttributedString: [[NSAttributedString alloc] initWithString: @"two " attributes: large]];
        [mixed appendAttributedString: [[NSAttributedString alloc] initWithString: @"three\nfour" attributes: small]];

        struct {
            const char *name;
            NSAttributedString *text;
            CGFloat width;
        } texts[] = {{"paragraphs", paragraphs, 1000}, {"wrapped", wrapped, 70}, {"two fonts", mixed, 1000}};
        for (int i = 0; i < 3; i++) {
            char name[100];
            struct {
                const char *name;
                CGFloat multiple, minimum, maximum;
            } styles[] = {{"no style", 0, 0, 0},     {"minimum 40", 0, 40, 0},  {"minimum 5", 0, 5, 0},
                          {"maximum 10", 0, 0, 10},  {"maximum 100", 0, 0, 100}, {"exactly 32.5", 0, 32.5, 32.5},
                          {"exactly 10", 0, 10, 10}, {"multiple 2", 2, 0, 0},   {"multiple 0.5", 0.5, 0, 0},
                          {"multiple 2, maximum 20", 2, 0, 20}, {"multiple 0.5, minimum 12", 0.5, 12, 0}};
            for (unsigned j = 0; j < sizeof(styles) / sizeof(styles[0]); j++) {
                snprintf(name, sizeof(name), "%s, %s", texts[i].name, styles[j].name);
                compare(name, texts[i].text, texts[i].width, styles[j].multiple, styles[j].minimum, styles[j].maximum);
            }
        }

        // Three lines of 10 points fit a container of 30, however tall their font is.
        NSLayoutManager *manager = layOut(styled(paragraphs, 0, 10, 10), 1000, 30);
        NSTextContainer *container = [[manager textContainers] objectAtIndex: 0];
        NSUInteger glyphs = [manager glyphRangeForTextContainer: container].length;
        CGFloat last = [manager lineFragmentRectForGlyphAtIndex: 4 effectiveRange: NULL].origin.y;
        if (glyphs != 5 || last != 20) {
            printf("FAIL a container of 30 points: %lu glyphs, last line at %g\n", (unsigned long) glyphs, last);
            failures++;
        }
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
