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

// CTLine shapes text in scripts that need it: glyphs in the order they are shown, with the character each one stands
// for, and placed by the font's tables. The fonts and the expected glyphs are those of HarfBuzz's in-house shaping
// tests (src/external/harfbuzz/test/shape/data/in-house), whose directory is the argument. The fonts are loaded at a
// size of one point per font unit, so the advances are those the .tests files give.

#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static NSString *directory;

static void expect(int ok, const char *what) {
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static CTFontRef fontNamed(NSString *name) {
    NSString *path = [directory stringByAppendingPathComponent: [@"fonts" stringByAppendingPathComponent: name]];
    CGDataProviderRef provider = CGDataProviderCreateWithFilename([path fileSystemRepresentation]);
    CGFontRef graphics = CGFontCreateWithDataProvider(provider);
    CGDataProviderRelease(provider);
    CTFontRef font = CTFontCreateWithGraphicsFont(graphics, CGFontGetUnitsPerEm(graphics), NULL, NULL);
    CGFontRelease(graphics);
    return font;
}

static CTLineRef lineWith(NSString *text, CTFontRef font, NSString *key, id value) {
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject: (id) font forKey: (id) kCTFontAttributeName];
    if (key != nil)
        [attributes setObject: value forKey: key];
    NSAttributedString *string = [[[NSAttributedString alloc] initWithString: text attributes: attributes] autorelease];
    return CTLineCreateWithAttributedString((CFAttributedStringRef) string);
}

// The glyphs of all runs of the line, from left to right.
static CFIndex glyphsOf(CTLineRef line, CGGlyph *glyphs, CGFloat *advances, CFIndex *indices, CFIndex capacity) {
    CFIndex count = 0;
    for (id run in (NSArray *) CTLineGetGlyphRuns(line)) {
        CTRunRef r = (CTRunRef) run;
        for (CFIndex i = 0; i < CTRunGetGlyphCount(r) && count < capacity; i++, count++) {
            CGSize advance;
            CTRunGetGlyphs(r, CFRangeMake(i, 1), &glyphs[count]);
            CTRunGetAdvances(r, CFRangeMake(i, 1), &advance);
            CTRunGetStringIndices(r, CFRangeMake(i, 1), &indices[count]);
            advances[count] = advance.width;
        }
    }
    return count;
}

static BOOL placed(CFIndex count, const CGFloat *advances, const CFIndex *indices, CFIndex expected,
                   const CGFloat *expectedAdvances, const CFIndex *expectedIndices) {
    if (count != expected)
        return NO;
    for (CFIndex i = 0; i < count; i++)
        if (fabs(advances[i] - expectedAdvances[i]) > 0.01 || indices[i] != expectedIndices[i])
            return NO;
    return YES;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 2) {
            fprintf(stderr, "usage: %s <in-house shaping test directory>\n", argv[0]);
            return 2;
        }
        directory = [NSString stringWithUTF8String: argv[1]];
        CGGlyph glyphs[32];
        CGFloat advances[32];
        CFIndex indices[32], count;

        // hebrew-diacritics.tests: right to left
        CTFontRef hebrew = fontNamed(@"b895f8ff06493cc893ec44de380690ca0074edfa.ttf");
        CTLineRef line = lineWith(@"\u05D3\u05D5\u05D3\u05D9", hebrew, nil, nil);
        count = glyphsOf(line, glyphs, advances, indices, 32);
        expect(placed(count, advances, indices, 4, (CGFloat[]) {454, 879, 484, 879}, (CFIndex[]) {3, 2, 1, 0}),
               "Hebrew is shown from right to left");
        expect(fabs(CTLineGetTypographicBounds(line, NULL, NULL, NULL) - 2696) < 0.01, "and has the sum of the advances");
        expect(fabs(CTLineGetOffsetForStringIndex(line, 0, NULL) - 2696) < 0.01 &&
                       fabs(CTLineGetOffsetForStringIndex(line, 1, NULL) - 1817) < 0.01 &&
                       fabs(CTLineGetOffsetForStringIndex(line, 4, NULL)) < 0.01,
               "the carets run from the right");
        CFRelease(line);
        line = lineWith(@"\u05D3\u05D5\u05D3\u05D9", hebrew, (id) kCTKernAttributeName, @5);
        expect(fabs(CTLineGetTypographicBounds(line, NULL, NULL, NULL) - 2716) < 0.01, "kerning adds to each glyph");
        CFRelease(line);

        // indic-init.tests: the vowel sign is shown before its consonant
        CTFontRef devanagari = fontNamed(@"07987093c6917f29102c0089db20b8f438499d9f.ttf");
        line = lineWith(@"\u0915\u093F", devanagari, nil, nil);
        count = glyphsOf(line, glyphs, advances, indices, 32);
        expect(placed(count, advances, indices, 2, (CGFloat[]) {250, 600}, (CFIndex[]) {1, 0}),
               "a Devanagari vowel sign moves before the consonant");
        UniChar sign = 0x093F;
        CGGlyph nominal = 0;
        CTFontGetGlyphsForCharacters(devanagari, &sign, &nominal, 1);
        expect(glyphs[0] != nominal, "and takes the form for the start of a word");
        expect(fabs(CTLineGetOffsetForStringIndex(line, 0, NULL)) < 0.01 &&
                       fabs(CTLineGetOffsetForStringIndex(line, 1, NULL) - 850) < 0.01,
               "a caret inside the syllable is at its end");
        CFRelease(line);

        // arabic-feature-order.tests: three letters, one glyph
        CTFontRef arabic = fontNamed(@"a919b33197965846f21074b24e30250d67277bce.ttf");
        line = lineWith(@"\u0644\u0644\u0647", arabic, nil, nil);
        count = glyphsOf(line, glyphs, advances, indices, 32);
        expect(placed(count, advances, indices, 1, (CGFloat[]) {1503}, (CFIndex[]) {0}), "Arabic letters form a ligature");
        expect(fabs(CTLineGetOffsetForStringIndex(line, 1, NULL) - 1002) < 0.01 &&
                       fabs(CTLineGetOffsetForStringIndex(line, 2, NULL) - 501) < 0.01,
               "the carets inside a ligature share its width");
        CFRelease(line);

        // text that needs no shaping is laid out as before, also next to text that does
        CTFontRef helvetica = CTFontCreateWithName(CFSTR("Helvetica"), 20, NULL);
        CTLineRef latin = lineWith(@"AVA To fi, ", helvetica, nil, nil);
        line = lineWith(@"AVA To fi, \u05D3\u05D5", helvetica, nil, nil);
        CGGlyph latinGlyphs[32];
        CGFloat latinAdvances[32];
        CFIndex latinIndices[32];
        CFIndex latinCount = glyphsOf(latin, latinGlyphs, latinAdvances, latinIndices, 32);
        count = glyphsOf(line, glyphs, advances, indices, 32);
        // how many glyphs the Latin text takes depends on the installed font (it may join "fi"); the two Hebrew letters
        // come with one each
        expect(latinCount > 0 && count == latinCount + 2 && memcmp(glyphs, latinGlyphs, latinCount * sizeof(CGGlyph)) == 0 &&
                       memcmp(advances, latinAdvances, latinCount * sizeof(CGFloat)) == 0,
               "Latin text next to Hebrew keeps its glyphs and advances");
        CFRelease(latin);
        CFRelease(line);
        CFRelease(helvetica);
    }
    printf(failures ? "FAILED\n" : "ALL PASSED\n");
    return failures != 0;
}
