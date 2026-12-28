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

// Justified layout of right-to-left paragraphs with mixed directions: the layout finishes, and the room a line has
// left goes to its spaces, so every wrapped line reaches both ends of the container.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *text = @"Latin \u05E9\u05DC\u05D5\u05DD 123 \u0627\u0644\u0633\u0644\u0627\u0645 (end).\n"
                @"\u05D0\u05D1\u05D2 abc \u05D3\u05D4\u05D5 and more words to wrap the line around here.\n";
        int failures = 0;
        for (int direction = 0; direction < 2; direction++) {
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setAlignment: NSJustifiedTextAlignment];
            [style setBaseWritingDirection: direction ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight];
            NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text
                    attributes: @{ NSFontAttributeName: [NSFont systemFontOfSize: 14],
                            NSParagraphStyleAttributeName: style }] autorelease];
            NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
            NSTextContainer *container =
                    [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)] autorelease];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];

            // A line may be laid out in several parts, which have the same top.
            int wrapped = 0, full = 0;
            for (NSUInteger glyph = 0; glyph < [manager numberOfGlyphs];) {
                NSRange part;
                NSRect used = [manager lineFragmentUsedRectForGlyphAtIndex: glyph effectiveRange: &part];
                NSUInteger start = glyph;
                glyph = NSMaxRange(part);
                while (glyph < [manager numberOfGlyphs]) {
                    NSRect next = [manager lineFragmentUsedRectForGlyphAtIndex: glyph effectiveRange: &part];
                    if (NSMinY(next) != NSMinY(used))
                        break;
                    used = NSUnionRect(used, next);
                    glyph = NSMaxRange(part);
                }
                // The last line of a paragraph is not stretched.
                if ([text characterAtIndex: glyph - 1] == '\n')
                    continue;
                wrapped++;
                if (fabs(NSMinX(used)) < 1 && fabs(NSMaxX(used) - 200) < 1)
                    full++;
                else
                    printf("FAIL: direction %d: line {%lu,%lu} from %.2f to %.2f\n", direction, (unsigned long) start,
                            (unsigned long) (glyph - start), NSMinX(used), NSMaxX(used));
            }
            if (wrapped == 0 || full != wrapped)
                failures++;
            printf("direction %d: %d of %d wrapped lines fill the container\n", direction, full, wrapped);
        }
        return failures != 0;
    }
}
