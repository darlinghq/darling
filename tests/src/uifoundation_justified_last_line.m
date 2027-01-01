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

// The last line of a justified paragraph goes to the right only where the paragraph sets the right-to-left writing
// direction.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *latin = @"one two three four five six seven eight nine ten eleven twelve end";
        struct {
            const char *name;
            NSString *text;
            NSWritingDirection direction;
            NSUInteger line;
            BOOL right;
        } cases[] = {
            {"right to left", latin, NSWritingDirectionRightToLeft, 1, YES},
            {"natural", latin, NSWritingDirectionNatural, 1, NO},
            {"left to right", latin, NSWritingDirectionLeftToRight, 1, NO},
            {"before a newline", [latin stringByAppendingString: @"\nx"], NSWritingDirectionRightToLeft, 1, YES},
            {"before a line separator", [latin stringByAppendingString: @"\u2028x"], NSWritingDirectionRightToLeft, 1,
                    YES},
            {"only line", @"one two", NSWritingDirectionRightToLeft, 0, YES},
        };
        int failures = 0;
        for (int i = 0; i < 6; i++) {
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setAlignment: NSJustifiedTextAlignment];
            [style setBaseWritingDirection: cases[i].direction];
            NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: cases[i].text
                    attributes: @{ NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 13],
                                   NSParagraphStyleAttributeName: style }] autorelease];
            NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
            NSTextContainer *container =
                    [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)] autorelease];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];

            NSUInteger glyph = 0;
            NSRange range;
            for (NSUInteger line = 0; line < cases[i].line; line++) {
                [manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &range];
                // A justified line is made of several fragments with the same rect.
                CGFloat y = NSMinY([manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: NULL]);
                while (NSMinY([manager lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &range]) == y)
                    glyph = NSMaxRange(range);
            }
            CGFloat x = [manager locationForGlyphAtIndex: glyph].x;
            // The last line of the paragraph, up to where the next one starts.
            NSUInteger end = [cases[i].text rangeOfCharacterFromSet: [NSCharacterSet newlineCharacterSet]].location;
            end = MIN(end, [cases[i].text length]);
            CGFloat width = [[cases[i].text substringWithRange: NSMakeRange(glyph, end - glyph)]
                    sizeWithAttributes: @{ NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 13] }].width;
            CGFloat expected = cases[i].right ? 195 - width : 5;
            if (fabs(x - expected) > 2) {
                failures++;
                printf("FAIL %s: the last line starts at %.2f, expected %.2f\n", cases[i].name, x, expected);
            }
        }
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
