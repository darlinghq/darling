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

// The first and the last column with ink when the glyphs of a line are drawn.
static void ink(NSLayoutManager *manager, NSRange glyphs, NSRect line, int *left, int *right) {
    NSBitmapImageRep *bitmap = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: 240 pixelsHigh: 40
            bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO colorSpaceName: NSDeviceRGBColorSpace
            bytesPerRow: 0 bitsPerPixel: 0] autorelease];
    [NSGraphicsContext saveGraphicsState];
    CGContextRef context = [[NSGraphicsContext graphicsContextWithBitmapImageRep: bitmap] graphicsPort];
    CGContextTranslateCTM(context, 0, 40);
    CGContextScaleCTM(context, 1, -1);
    [NSGraphicsContext setCurrentContext:
            [NSGraphicsContext graphicsContextWithGraphicsPort: context flipped: YES]];
    [manager drawGlyphsForGlyphRange: glyphs atPoint: NSMakePoint(20, 4 - NSMinY(line))];
    [NSGraphicsContext restoreGraphicsState];
    *left = 1000;
    *right = -1000;
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 240; x++)
            if ([bitmap bitmapData][y * [bitmap bytesPerRow] + x * 4 + 3] > 80) {
                *left = MIN(*left, x - 20);
                *right = MAX(*right, x - 19);
            }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSString *texts[] = {
            @"Latin \u05E9\u05DC\u05D5\u05DD 123 \u0627\u0644\u0633\u0644\u0627\u0645 (end).\n"
                    @"\u05D0\u05D1\u05D2 abc \u05D3\u05D4\u05D5 and more words to wrap the line around here.\n",
            @"Only Latin words here, with punctuation. And more words to wrap the line around, twice or so.\n",
        };
        int failures = 0;
        // The Latin text is laid out left to right only: in a right-to-left paragraph such a line is placed one space
        // to the left, however it is aligned, which is not about justification.
        for (int run = 0; run < 3; run++) {
            int direction = run & 1;
            NSString *text = texts[run >> 1];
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
                // Where the ink is: the white space at the end of a line is not part of the justified text.
                int left, right;
                ink(manager, NSMakeRange(start, glyph - start), used, &left, &right);
                // The text starts and ends at the line fragment padding of 5, give or take the glyphs' side bearings.
                if (left >= 3 && left <= 8 && right >= 192 && right <= 197)
                    full++;
                else
                    printf("FAIL: direction %d: line {%lu,%lu} from %d to %d\n", direction, (unsigned long) start,
                            (unsigned long) (glyph - start), left, right);
            }
            if (wrapped == 0 || full != wrapped)
                failures++;
            printf("direction %d: %d of %d wrapped lines fill the container\n", direction, full, wrapped);
        }
        return failures != 0;
    }
}
