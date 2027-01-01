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

// Text of scripts whose letters join or move is measured and laid out as CoreText shapes it, in labels and text views.
// As on macOS, a glyph index stays a character index: characters that share glyphs give them to the first one.

#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expect(const char *what, const char *which, BOOL good) {
    if (!good) {
        failures++;
        printf("FAIL %s: %s\n", which, what);
    }
}

// The width of the text as one line of CoreText, with the fonts that the text system puts in for it.
static CGFloat lineWidth(NSString *string, NSFont *font) {
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: string
                                                         attributes: @{NSFontAttributeName: font}] autorelease];
    [storage fixAttributesInRange: NSMakeRange(0, [string length])];
    CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) storage);
    CGFloat width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
    CFRelease(line);
    return width;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSFont *font = [NSFont systemFontOfSize: 24];
        NSDictionary *attributes = @{NSFontAttributeName: font};

        const char *names[] = {"lam-alef", "Arabic", "Arabic with marks", "Hebrew with points", "Devanagari", "Thai",
                               "Arabic among Latin"};
        NSString *texts[] = {@"\u0644\u0627", @"\u0627\u0644\u0633\u0644\u0627\u0645 \u0639\u0644\u064A\u0643\u0645",
                             @"\u0628\u064E\u0651", @"\u05E9\u05B8\u05C1\u05DC\u05D5\u05B9\u05DD",
                             @"\u0939\u093F\u0928\u094D\u0926\u0940", @"\u0E17\u0E35\u0E48\u0E19\u0E49",
                             @"ab \u0644\u0627 cd (\u0644\u0627)"};
        for (int i = 0; i < 7; i++) {
            CGFloat shaped = lineWidth(texts[i], font);
            expect("measured as CoreText shapes it", names[i],
                   fabs([texts[i] sizeWithAttributes: attributes].width - shaped) < 1);
            NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: texts[i] attributes: attributes] autorelease];
            NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
            NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(1000, 1000)]
                    autorelease];
            [container setLineFragmentPadding: 0];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];
            // macOS adds a glyph to the longer Arabic sentence, so that one is not counted.
            if (i != 1)
                expect("one glyph index for each character", names[i], [manager numberOfGlyphs] == [texts[i] length]);
            expect("laid out as CoreText shapes it", names[i],
                   fabs([manager usedRectForTextContainer: container].size.width - shaped) < 1);

            if (i == 0) {
                NSRange actual;
                [manager characterRangeForGlyphRange: NSMakeRange(1, 1) actualGlyphRange: &actual];
                expect("the second letter has no glyph of its own", names[i],
                       [manager propertyForGlyphAtIndex: 1] == NSGlyphPropertyNull &&
                       [manager propertyForGlyphAtIndex: 0] != NSGlyphPropertyNull);
                expect("the two are one range of glyphs", names[i], NSEqualRanges(actual, NSMakeRange(0, 2)));
            }
            if (i == 1) {
                // The first word is at the right of the second.
                expect("from right to left", names[i],
                       [manager locationForGlyphAtIndex: 0].x > [manager locationForGlyphAtIndex: 1].x &&
                       [manager locationForGlyphAtIndex: 1].x > [manager locationForGlyphAtIndex: 7].x);
            }
        }

        // Marks take no room.
        expect("marks add nothing to the width", "Arabic with marks",
               fabs([@"\u0628\u064E\u0651" sizeWithAttributes: attributes].width -
                    [@"\u0628" sizeWithAttributes: attributes].width) < 1);

        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
