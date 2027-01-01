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


// Emoji sequences in NSLayoutManager. The expected values are those observed on macOS 26.7.3 (black-box): glyph indexes
// are character indexes, the first character of a sequence has its glyph, the others have null glyphs, and a range with
// part of a sequence gets all of it.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *name, const char *what) {
    if (!ok) {
        printf("FAIL: %s: %s\n", name, what);
        failures++;
    }
}

// The width of one emoji of the font that was found.
static CGFloat emojiWidth;

// sequence is what stands between "a" and "b"
static void checkSequence(const char *name, NSString *sequence) {
    NSString *text = [NSString stringWithFormat: @"a%@b", sequence];
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text
            attributes: @{ NSFontAttributeName: [NSFont systemFontOfSize: 20] }] autorelease];
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(1000, 100)] autorelease];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager ensureLayoutForTextContainer: container];

    NSUInteger length = [sequence length], after = 1 + length;
    expect([manager numberOfGlyphs] == [text length], name, "as many glyphs as characters");
    expect([manager glyphAtIndex: 1] != 0, name, "the first character has a glyph");
    expect([manager propertyForGlyphAtIndex: 1] == 0, name, "and no property");
    for (NSUInteger i = 2; i < after; i++) {
        expect([manager glyphAtIndex: i] == 0, name, "a null glyph");
        expect([manager propertyForGlyphAtIndex: i] == NSGlyphPropertyNull, name, "with the null property");
        expect([manager characterIndexForGlyphAtIndex: i] == i, name, "of its character");
        expect([manager locationForGlyphAtIndex: i].x == [manager locationForGlyphAtIndex: after].x, name,
                "where the sequence ends");
    }
    NSRange actual = NSMakeRange(0, 0);
    NSRange glyphs = [manager glyphRangeForCharacterRange: NSMakeRange(1, 1) actualCharacterRange: &actual];
    expect(NSEqualRanges(glyphs, NSMakeRange(1, length)) && NSEqualRanges(actual, glyphs), name,
            "the range of one of its characters is all of it");

    // one picture, not one for each of its parts
    CGFloat width = [manager locationForGlyphAtIndex: after].x - [manager locationForGlyphAtIndex: 1].x;
    expect(width > 10 && fabs(width - emojiWidth) < 1, name, "it takes the room of one picture");
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        emojiWidth = [@"\U0001F600" sizeWithAttributes: @{ NSFontAttributeName: [NSFont systemFontOfSize: 20] }].width;
        checkSequence("family", @"\U0001F468\u200D\U0001F469\u200D\U0001F467");
        checkSequence("flag", @"\U0001F1E8\U0001F1FF");
        checkSequence("keycap", @"1\uFE0F\u20E3");
        checkSequence("skin tone", @"\U0001F44D\U0001F3FD");
        checkSequence("variation selector", @"\u00A9\uFE0F");
    }
    printf(failures ? "FAILED\n" : "ALL PASSED\n");
    return failures != 0;
}
