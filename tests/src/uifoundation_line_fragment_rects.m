// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// All glyphs of a line have a line fragment rectangle of the same height at the same place, however many fonts, colours and
// directions the line has. The expected values derive from a plain line, so the test also runs on macOS.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static BOOL near(CGFloat a, CGFloat b) { return fabs(a - b) < 0.01; }

static NSDictionary *attributesWith(NSTextAlignment alignment, NSWritingDirection direction) {
    NSFont *font = [NSFont fontWithName: @"Helvetica" size: 20];
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setLineSpacing: 5];
    [style setParagraphSpacingBefore: 3];
    [style setParagraphSpacing: 7];
    [style setAlignment: alignment];
    [style setBaseWritingDirection: direction];
    return [NSDictionary dictionaryWithObjectsAndKeys: font, NSFontAttributeName, style, NSParagraphStyleAttributeName, nil];
}

static NSLayoutManager *layOut(NSTextStorage *storage, CGFloat width) {
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, 1e6)] autorelease];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager ensureLayoutForTextContainer: container];
    return manager;
}

// Colours two letters of each line, so that it has several parts.
static NSTextStorage *coloured(NSString *string, NSDictionary *attributes, NSUInteger lineLength) {
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: string attributes: attributes] autorelease];
    for (NSUInteger start = 0; start < [string length]; start += lineLength)
        [storage addAttribute: NSForegroundColorAttributeName value: [NSColor redColor] range: NSMakeRange(start + 1, 2)];
    return storage;
}

static void checkLines(const char *name, NSString *string, NSUInteger lineLength, NSTextAlignment alignment, NSWritingDirection direction) {
    NSDictionary *attributes = attributesWith(alignment, direction);
    NSTextStorage *storage = coloured(string, attributes, lineLength);
    NSLayoutManager *manager = layOut(storage, 300);

    // Hebrew letters can come from another font with another height; the wrapped lines below check the height itself.
    CGFloat height = [manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL].size.height - 5, top = 0;
    for (NSUInteger start = 0; start < [string length]; start += lineLength) {
        // Spacing before the first paragraph of a container does not count.
        CGFloat before = start > 0 ? 3 : 0, expected = before + height + 5 + 7;
        for (NSUInteger glyph = start; glyph < start + lineLength; glyph++) {
            NSRect line = [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL];
            NSRect used = [manager lineFragmentUsedRectForGlyphAtIndex: glyph effectiveRange: NULL];
            if (!near(line.origin.y, top) || !near(line.size.height, expected)) {
                printf("FAIL %s: glyph %lu has a line at %g, height %g, expected %g and %g\n", name, (unsigned long) glyph, line.origin.y,
                       line.size.height, top, expected);
                failures++;
            }
            if (!near(line.origin.x, 0) || !near(line.size.width, 300)) {
                printf("FAIL %s: glyph %lu has a line from %g, width %g, expected the whole line\n", name, (unsigned long) glyph,
                       line.origin.x, line.size.width);
                failures++;
            }
            if (!near(used.origin.y, top + before) || !near(used.size.height, height + 5)) {
                printf("FAIL %s: glyph %lu has a used part at %g, height %g, expected %g and %g\n", name, (unsigned long) glyph,
                       used.origin.y, used.size.height, top + before, height + 5);
                failures++;
            }
        }
        top += expected;
    }
}

// The lines of a wrapped paragraph have line spacing, and only the first and the last have paragraph spacing.
static void checkWrapped(NSDictionary *attributes, CGFloat height) {
    NSTextStorage *storage = coloured(@"aaaa aaaa aaaa\n", attributes, 5);
    CGFloat word = [[storage attributedSubstringFromRange: NSMakeRange(0, 4)] size].width;
    NSLayoutManager *manager = layOut(storage, word * 1.5);
    for (NSUInteger glyph = 0; glyph < 15; glyph++) {
        NSRect line = [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL];
        CGFloat top = glyph / 5 * (height + 5), expected = height + 5 + (glyph >= 10 ? 7 : 0);
        if (!near(line.origin.y, top) || !near(line.size.height, expected)) {
            printf("FAIL wrapped: glyph %lu has a line at %g, height %g, expected %g and %g\n", (unsigned long) glyph, line.origin.y,
                   line.size.height, top, expected);
            failures++;
        }
    }
}

// An edit moves the lines after it to where a new layout has them.
static void checkEdited(NSDictionary *attributes) {
    NSTextStorage *storage = coloured(@"abcde\nabcde\nabcde\nabcde\n", attributes, 6);
    NSLayoutManager *manager = layOut(storage, 300);
    [storage replaceCharactersInRange: NSMakeRange(8, 0) withString: @"xy\nz"];
    [manager ensureLayoutForTextContainer: [[manager textContainers] objectAtIndex: 0]];
    NSTextStorage *copy = [[[NSTextStorage alloc] initWithAttributedString: storage] autorelease];
    NSLayoutManager *fresh = layOut(copy, 300);
    for (NSUInteger glyph = 0; glyph < [storage length]; glyph++) {
        NSRect line = [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL];
        NSRect expected = [fresh lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL];
        if (!near(line.origin.y, expected.origin.y) || !near(line.size.height, expected.size.height)) {
            printf("FAIL edited: glyph %lu has a line at %g, height %g, expected %g and %g\n", (unsigned long) glyph, line.origin.y,
                   line.size.height, expected.origin.y, expected.size.height);
            failures++;
        }
    }
}

int main(void) {
    @autoreleasepool {
        checkLines("left", @"abcde\nabcde\nabcde\n", 6, NSLeftTextAlignment, NSWritingDirectionLeftToRight);
        checkLines("centered", @"abcde\nabcde\n", 6, NSCenterTextAlignment, NSWritingDirectionLeftToRight);
        checkLines("right", @"abcde\nabcde\n", 6, NSRightTextAlignment, NSWritingDirectionLeftToRight);
        checkLines("justified", @"ab de\nab de\n", 6, NSJustifiedTextAlignment, NSWritingDirectionLeftToRight);
        checkLines("two directions", @"\u05D0\u05D1\u05D2 ab\n\u05D0\u05D1\u05D2 ab\n", 7, NSNaturalTextAlignment, NSWritingDirectionRightToLeft);
        NSDictionary *attributes = attributesWith(NSLeftTextAlignment, NSWritingDirectionLeftToRight);
        NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
        checkWrapped(attributes, [manager defaultLineHeightForFont: [attributes objectForKey: NSFontAttributeName]]);
        checkEdited(attributes);
    }
    if (failures == 0)
        printf("PASS\n");
    else
        printf("%d failures\n", failures);
    return failures != 0;
}
