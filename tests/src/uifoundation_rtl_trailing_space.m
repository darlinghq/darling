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

// A wrapped line of left-to-right text in a right-to-left paragraph: the space it ends with hangs outside the text,
// which starts and ends at the same places as macOS has it.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *text = @"A right to left paragraph of only Latin words that wraps to more lines.";
        NSFont *font = [NSFont fontWithName: @"Helvetica" size: 12];
        struct { const char *name; NSTextAlignment alignment; } cases[] = {
            {"natural", NSNaturalTextAlignment}, {"left", NSLeftTextAlignment}, {"right", NSRightTextAlignment},
            {"center", NSCenterTextAlignment}, {"justified", NSJustifiedTextAlignment},
        };
        int failures = 0;
        for (int i = 0; i < 5; i++) {
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setAlignment: cases[i].alignment];
            [style setBaseWritingDirection: NSWritingDirectionRightToLeft];
            NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text
                    attributes: @{ NSFontAttributeName: font, NSParagraphStyleAttributeName: style }] autorelease];
            NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
            NSTextContainer *container =
                    [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)] autorelease];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];

            // The first line ends with a word and the space it was broken after.
            NSUInteger end = 1;
            while (end < [text length] && NSMinY([manager lineFragmentRectForGlyphAtIndex: end effectiveRange: NULL]) == 0)
                end++;
            CGFloat line = [[text substringToIndex: end - 1]
                    sizeWithAttributes: @{ NSFontAttributeName: font }].width;
            CGFloat x = [manager locationForGlyphAtIndex: 0].x, expected = 195 - line;
            if (cases[i].alignment == NSLeftTextAlignment || cases[i].alignment == NSJustifiedTextAlignment)
                expected = 5;
            else if (cases[i].alignment == NSCenterTextAlignment)
                expected = 100 - line / 2;
            if (fabs(x - expected) > 1) {
                failures++;
                printf("FAIL %s: the first line starts at %.2f, expected %.2f\n", cases[i].name, x, expected);
            }
        }
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
