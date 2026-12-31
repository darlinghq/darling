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

// How indented paragraphs are measured, and where the empty line after a final newline is, as observed on macOS 26.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expectNear(const char *what, CGFloat value, CGFloat expected) {
    if (fabs(value - expected) > 0.6) {
        failures++;
        printf("FAIL %s: %.2f, expected %.2f\n", what, value, expected);
    }
}

static NSDictionary *attributesWith(CGFloat first, CGFloat head, CGFloat tail, NSTextAlignment alignment) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setFirstLineHeadIndent: first];
    [style setHeadIndent: head];
    [style setTailIndent: tail];
    [style setAlignment: alignment];
    return @{ NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 12], NSParagraphStyleAttributeName: style };
}

// The width of all lines of the text together, laid out without line fragment padding.
static CGFloat widthOfLines(NSString *text, NSDictionary *attributes, CGFloat width) {
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text attributes: attributes] autorelease];
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, 1000)] autorelease];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager ensureLayoutForTextContainer: container];
    return [manager usedRectForTextContainer: container].size.width;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *words = @"one two three four five six seven eight nine ten eleven twelve thirteen.";

        // A positive tail indent does not wrap a string that is measured without a size, but does wrap it in a rect
        // of a given width.
        NSSize plain = [words sizeWithAttributes: attributesWith(0, 0, 0, NSLeftTextAlignment)];
        NSDictionary *narrow = attributesWith(0, 0, 150, NSLeftTextAlignment);
        NSSize size = [words sizeWithAttributes: narrow];
        expectNear("size with a tail indent, width", size.width, plain.width);
        expectNear("size with a tail indent, height", size.height, plain.height);
        NSRect wrapped = [words boundingRectWithSize: NSMakeSize(400, 0) options: NSStringDrawingUsesLineFragmentOrigin
                                          attributes: narrow];
        if (wrapped.size.width > 150 || wrapped.size.height < 2 * plain.height) {
            failures++;
            printf("FAIL bounding rect with a tail indent: %.2f x %.2f\n", wrapped.size.width, wrapped.size.height);
        }

        // Indented lines: as wide as all of them together.
        struct { CGFloat first, head, tail, width; } cases[] = {
            {30, 15, -20, 200}, {0, 40, 0, 200}, {60, 0, 0, 400}, {80, 80, 0, 300},
        };
        for (int i = 0; i < 4; i++) {
            NSDictionary *attributes = attributesWith(cases[i].first, cases[i].head, cases[i].tail, NSLeftTextAlignment);
            NSRect bounds = [words boundingRectWithSize: NSMakeSize(cases[i].width, 0)
                                                options: NSStringDrawingUsesLineFragmentOrigin attributes: attributes];
            // The space that ends the widest line may count or not, and it counts in full where it reaches past the
            // width that the indents leave (macOS 26.7: 64.7 for a line of 61.4 and its space in 61.5 points).
            CGFloat together = widthOfLines(words, attributes, cases[i].width);
            expectNear("width of indented lines", bounds.size.width, MIN(MAX(bounds.size.width, together - 3.4), together + 3.4));
            expectNear("x of indented lines", bounds.origin.x, 0);
        }

        // The used rect of the empty last line is placed like a line without text: padding on both sides of the
        // insertion point.
        struct { NSTextAlignment alignment; CGFloat tail, x; } empty[] = {
            {NSLeftTextAlignment, 0, 10}, {NSRightTextAlignment, -20, 170}, {NSCenterTextAlignment, -20, 90},
        };
        for (int i = 0; i < 3; i++) {
            NSTextView *view = [[[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 200, 100)] autorelease];
            [[view textStorage] setAttributedString: [[[NSAttributedString alloc] initWithString: @"one\n"
                    attributes: attributesWith(10, 25, empty[i].tail, empty[i].alignment)] autorelease]];
            NSLayoutManager *manager = [view layoutManager];
            [manager ensureLayoutForTextContainer: [view textContainer]];
            NSRect used = [manager extraLineFragmentUsedRect];
            expectNear("x of the empty last line", used.origin.x, empty[i].x);
            expectNear("width of the empty last line", used.size.width, 10);

        }

        // A right-to-left line is made of runs whose last one is not at its right end.
        NSDictionary *helvetica = @{ NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 12] };
        NSString *hebrew = @"\u05e9\u05dc\u05d5\u05dd \u05e9\u05dc\u05d5\u05dd \u05e9\u05dc\u05d5\u05dd \u05e9\u05dc\u05d5\u05dd \u05e9\u05dc\u05d5\u05dd";
        CGFloat hebrewWidth = [hebrew boundingRectWithSize: NSMakeSize(100, 0) options: NSStringDrawingUsesLineFragmentOrigin
                                            attributes: helvetica].size.width;
        CGFloat word = [@"\u05e9\u05dc\u05d5\u05dd" sizeWithAttributes: helvetica].width;
        if (hebrewWidth < 2 * word) {
            failures++;
            printf("FAIL width of wrapped right-to-left text: %.2f, expected at least %.2f\n", hebrewWidth, 2 * word);
        }

        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
