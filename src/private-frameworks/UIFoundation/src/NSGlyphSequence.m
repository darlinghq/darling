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


#import "NSGlyphSequence.h"
#import "NSLayoutManager-Private.h"
#import <AppKit/NSAttributedString.h>
#import <AppKit/NSFont.h>
#include <stdlib.h>

@implementation _UIFGlyphSequence
- (void) dealloc {
    for (NSUInteger i = 0; i < _count; i++)
        CFRelease(_fonts[i]);
    free(_glyphs);
    free(_positions);
    free(_fonts);
    [super dealloc];
}
@end

// Whether a composed character sequence is one of emoji: a keycap, or a picture character with something that makes one
// picture of it and what follows (a joiner, a variation selector, a skin tone, the second letter of a flag).
static BOOL isEmojiSequence(const unichar *characters, NSUInteger length) {
    BOOL picture = NO, joined = NO;
    for (NSUInteger i = 0; i < length; i++) {
        unichar c = characters[i];
        unichar low = c == 0xD83C && i + 1 < length ? characters[i + 1] : 0;
        if (c == 0x20E3)
            return YES;
        if ((c >= 0xD83C && c <= 0xD83E) || (c >= 0x2300 && c <= 0x2BFF) || c == 0x00A9 || c == 0x00AE)
            picture = YES;
        if (c == 0x200D || c == 0xFE0E || c == 0xFE0F || (low >= 0xDDE6 && low <= 0xDDFF) || (low >= 0xDFFB && low <= 0xDFFF))
            joined = YES;
    }
    return picture && joined;
}

static _UIFGlyphSequence *layOutSequence(NSAttributedString *text, NSRange range, NSLayoutManager *layoutManager) {
    NSMutableAttributedString *part =
            [[[NSMutableAttributedString alloc] initWithAttributedString: [text attributedSubstringFromRange: range]] autorelease];
    NSFont *font = [layoutManager _layoutFontForFont: NSFontAttributeInDictionary([part attributesAtIndex: 0 effectiveRange: NULL])];
    [part addAttribute: NSFontAttributeName value: font range: NSMakeRange(0, range.length)];

    CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) part);
    if (line == NULL)
        return nil;
    CFArrayRef runs = CTLineGetGlyphRuns(line);
    NSUInteger count = 0;
    for (CFIndex r = 0; r < CFArrayGetCount(runs); r++)
        count += CTRunGetGlyphCount((CTRunRef) CFArrayGetValueAtIndex(runs, r));

    _UIFGlyphSequence *sequence = [[[_UIFGlyphSequence alloc] init] autorelease];
    sequence->_range = range;
    sequence->_width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
    sequence->_glyphs = calloc(count, sizeof(CGGlyph));
    sequence->_positions = calloc(count, sizeof(CGPoint));
    sequence->_fonts = calloc(count, sizeof(CTFontRef));
    for (CFIndex r = 0; r < CFArrayGetCount(runs); r++) {
        CTRunRef run = (CTRunRef) CFArrayGetValueAtIndex(runs, r);
        CFIndex glyphs = CTRunGetGlyphCount(run);
        CTFontRef runFont = (CTFontRef) CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
        if (runFont == NULL)
            runFont = (CTFontRef) font;
        CTRunGetGlyphs(run, CFRangeMake(0, 0), sequence->_glyphs + sequence->_count);
        CTRunGetPositions(run, CFRangeMake(0, 0), sequence->_positions + sequence->_count);
        for (CFIndex i = 0; i < glyphs; i++)
            sequence->_fonts[sequence->_count++] = (CTFontRef) CFRetain(runFont);
    }
    CFRelease(line);
    return count > 0 ? sequence : nil;
}

NSArray *_UIFGlyphSequencesInParagraph(NSAttributedString *text, NSRange paragraph, NSLayoutManager *layoutManager) {
    NSString *string = [text string];
    unichar buffer[256];
    NSMutableArray *sequences = nil;
    NSUInteger done = paragraph.location;

    for (NSUInteger at = paragraph.location; at < NSMaxRange(paragraph); at += sizeof(buffer) / sizeof(*buffer)) {
        NSUInteger length = MIN(sizeof(buffer) / sizeof(*buffer), NSMaxRange(paragraph) - at);
        [string getCharacters: buffer range: NSMakeRange(at, length)];
        for (NSUInteger i = 0; i < length; i++) {
            unichar c = buffer[i];
            // the characters that a sequence of emoji cannot do without
            if (at + i < done || !(c == 0x200D || c == 0x20E3 || c == 0xFE0E || c == 0xFE0F || c == 0xD83C))
                continue;
            NSRange range = [string rangeOfComposedCharacterSequenceAtIndex: at + i];
            done = NSMaxRange(range);
            if (range.length < 2 || range.length > 32)
                continue;
            unichar characters[32];
            [string getCharacters: characters range: range];
            if (!isEmojiSequence(characters, range.length))
                continue;
            _UIFGlyphSequence *sequence = layOutSequence(text, range, layoutManager);
            if (sequence == nil)
                continue;
            if (sequences == nil)
                sequences = [NSMutableArray array];
            [sequences addObject: sequence];
        }
    }
    return sequences;
}
