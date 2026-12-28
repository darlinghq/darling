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
    if (_shared != nil) {
        [_shared release];
        [super dealloc];
        return;
    }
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

// The characters of the scripts whose letters change their shape or place next to each other: Hebrew, Arabic and the
// scripts around them, those of India and South-East Asia, and the presentation forms of Hebrew and Arabic.
static inline BOOL needsShaping(unichar c) {
    return (c >= 0x0590 && c <= 0x109F) || (c >= 0x1780 && c <= 0x18AF) || (c >= 0xFB1D && c <= 0xFDFF) ||
            (c >= 0xFE70 && c <= 0xFEFC);
}

// The clusters of a run that CoreText shaped, for those of these scripts. A cluster is the characters that share glyphs,
// widened so that it never ends inside a composed character sequence.
static void addClustersOfRun(CTRunRef run, NSString *string, NSUInteger offset, NSMutableArray *sequences) {
    CFIndex count = CTRunGetGlyphCount(run);
    CFRange covered = CTRunGetStringRange(run);
    CTFontRef runFont = (CTFontRef) CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
    if (count == 0 || covered.length == 0 || runFont == NULL)
        return;
    BOOL rightToLeft = (CTRunGetStatus(run) & kCTRunStatusRightToLeft) != 0;
    CGGlyph *glyphs = malloc(count * sizeof(CGGlyph));
    CGPoint *positions = malloc(count * sizeof(CGPoint));
    CGSize *advances = malloc(count * sizeof(CGSize));
    CFIndex *indices = malloc(count * sizeof(CFIndex));
    CFIndex *lowest = malloc(count * sizeof(CFIndex));
    CGFloat *pens = malloc(count * sizeof(CGFloat));
    CTRunGetGlyphs(run, CFRangeMake(0, 0), glyphs);
    CTRunGetPositions(run, CFRangeMake(0, 0), positions);
    CTRunGetAdvances(run, CFRangeMake(0, 0), advances);
    CTRunGetStringIndices(run, CFRangeMake(0, 0), indices);

    // Where the pen is before each glyph; the position of a glyph can be off that.
    pens[0] = positions[0].x;
    for (CFIndex i = 1; i < count; i++)
        pens[i] = pens[i - 1] + advances[i - 1].width;

    // The glyphs in the order of the text, which is from the right for a run from right to left.
#define AT(k) (rightToLeft ? count - 1 - (k) : (k))
    lowest[count - 1] = indices[AT(count - 1)];
    for (CFIndex k = count - 2; k >= 0; k--)
        lowest[k] = MIN(indices[AT(k)], lowest[k + 1]);

    CFIndex first = 0, highest = 0, start = covered.location;
    for (CFIndex k = 0; k < count; k++) {
        highest = MAX(highest, indices[AT(k)]);
        if (k + 1 < count) {
            // A cluster ends where all that follows is of later characters, and a new composed sequence begins there.
            CFIndex next = lowest[k + 1];
            if (next <= highest ||
                [string rangeOfComposedCharacterSequenceAtIndex: offset + next].location != offset + next)
                continue;
        }
        CFIndex end = k + 1 < count ? lowest[k + 1] : covered.location + covered.length;
        NSRange range = NSMakeRange(offset + start, end - start);
        BOOL shaped = NO;
        for (NSUInteger c = range.location; c < NSMaxRange(range) && !shaped; c++)
            shaped = needsShaping([string characterAtIndex: c]);
        if (shaped) {
            _UIFGlyphSequence *sequence = [[[_UIFGlyphSequence alloc] init] autorelease];
            CFIndex glyphCount = k + 1 - first;
            CFIndex left = rightToLeft ? count - 1 - k : first;
            sequence->_range = range;
            sequence->_glyphs = calloc(glyphCount, sizeof(CGGlyph));
            sequence->_positions = calloc(glyphCount, sizeof(CGPoint));
            sequence->_fonts = calloc(glyphCount, sizeof(CTFontRef));
            for (CFIndex i = left; i < left + glyphCount; i++) {
                sequence->_glyphs[sequence->_count] = glyphs[i];
                sequence->_positions[sequence->_count] = CGPointMake(positions[i].x - pens[left], positions[i].y);
                sequence->_fonts[sequence->_count++] = (CTFontRef) CFRetain(runFont);
                sequence->_width += advances[i].width;
            }
            [sequences addObject: sequence];
        }
        first = k + 1;
        start = end;
    }
#undef AT
    free(glyphs);
    free(positions);
    free(advances);
    free(indices);
    free(lowest);
    free(pens);
}

static BOOL separatesWords(unichar c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029;
}

// The clusters of one word, with ranges from its start.
static NSArray *shapeWord(NSAttributedString *word) {
    NSMutableArray *clusters = [NSMutableArray array];
    CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) word);
    if (line == NULL)
        return clusters;
    CFArrayRef runs = CTLineGetGlyphRuns(line);
    for (CFIndex r = 0; r < CFArrayGetCount(runs); r++)
        addClustersOfRun((CTRunRef) CFArrayGetValueAtIndex(runs, r), [word string], 0, clusters);
    CFRelease(line);
    return clusters;
}

// An edit shapes the text again, but hardly any word of it is new: the clusters of words in one font are kept.
static NSArray *clustersOfWord(NSString *word, NSFont *font) {
    static NSCache *fonts;
    @synchronized([_UIFGlyphSequence class]) {
        if (fonts == nil) {
            fonts = [[NSCache alloc] init];
            [fonts setCountLimit: 16];
        }
    }
    NSCache *words = [[[fonts objectForKey: font] retain] autorelease];
    if (words == nil) {
        words = [[[NSCache alloc] init] autorelease];
        [words setCountLimit: 4096];
        [fonts setObject: words forKey: font];
    }
    NSArray *clusters = [[[words objectForKey: word] retain] autorelease];
    if (clusters == nil) {
        clusters = shapeWord([[[NSAttributedString alloc]
                initWithString: word attributes: [NSDictionary dictionaryWithObject: font forKey: NSFontAttributeName]]
                autorelease]);
        [words setObject: clusters forKey: word];
    }
    return clusters;
}

// Letters join the ones next to them, not across a space: the paragraph is shaped word by word.
static void addShapedClusters(NSAttributedString *text, NSRange paragraph, NSLayoutManager *layoutManager,
        NSMutableArray *sequences) {
    NSString *string = [text string];
    NSUInteger end = NSMaxRange(paragraph);
    for (NSUInteger start = paragraph.location; start < end;) {
        BOOL shaping = NO;
        NSUInteger after = start;
        for (; after < end; after++) {
            unichar c = [string characterAtIndex: after];
            if (separatesWords(c))
                break;
            shaping |= needsShaping(c);
        }
        if (shaping) {
            NSRange word = NSMakeRange(start, after - start);
            NSRange run;
            NSFont *font = [layoutManager _layoutFontForFont: NSFontAttributeInDictionary(
                    [text attributesAtIndex: start longestEffectiveRange: &run inRange: word])];
            NSArray *clusters;
            if (NSMaxRange(run) == after && font != nil) {
                clusters = clustersOfWord([string substringWithRange: word], font);
            } else {
                // More than one kind of attributes, so perhaps more than one font. Only the fonts are for CoreText: the
                // layout manager spaces the clusters itself.
                NSMutableAttributedString *part = [[[NSMutableAttributedString alloc]
                        initWithString: [string substringWithRange: word]] autorelease];
                for (NSUInteger at = 0; at < word.length; at = NSMaxRange(run)) {
                    NSDictionary *attributes = [text attributesAtIndex: start + at
                                                  longestEffectiveRange: &run
                                                                inRange: word];
                    run.location -= start;
                    [part addAttribute: NSFontAttributeName
                                 value: [layoutManager _layoutFontForFont: NSFontAttributeInDictionary(attributes)]
                                 range: NSMakeRange(at, NSMaxRange(run) - at)];
                }
                clusters = shapeWord(part);
            }
            for (_UIFGlyphSequence *cluster in clusters) {
                _UIFGlyphSequence *sequence = [[[_UIFGlyphSequence alloc] init] autorelease];
                sequence->_shared = [cluster retain];
                sequence->_range = NSMakeRange(start + cluster->_range.location, cluster->_range.length);
                sequence->_width = cluster->_width;
                sequence->_count = cluster->_count;
                sequence->_glyphs = cluster->_glyphs;
                sequence->_positions = cluster->_positions;
                sequence->_fonts = cluster->_fonts;
                [sequences addObject: sequence];
            }
        }
        start = after + 1;
    }
}

static NSInteger compareSequences(id first, id second, void *context) {
    NSUInteger a = ((_UIFGlyphSequence *) first)->_range.location, b = ((_UIFGlyphSequence *) second)->_range.location;
    return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
}

NSArray *_UIFGlyphSequencesInParagraph(NSAttributedString *text, NSRange paragraph, NSLayoutManager *layoutManager) {
    NSString *string = [text string];
    unichar buffer[256];
    NSMutableArray *sequences = nil;
    NSUInteger done = paragraph.location;
    BOOL shaping = NO;

    for (NSUInteger at = paragraph.location; at < NSMaxRange(paragraph); at += sizeof(buffer) / sizeof(*buffer)) {
        NSUInteger length = MIN(sizeof(buffer) / sizeof(*buffer), NSMaxRange(paragraph) - at);
        [string getCharacters: buffer range: NSMakeRange(at, length)];
        for (NSUInteger i = 0; i < length; i++) {
            unichar c = buffer[i];
            shaping |= needsShaping(c);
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
    if (shaping) {
        if (sequences == nil)
            sequences = [NSMutableArray array];
        addShapedClusters(text, paragraph, layoutManager, sequences);
        // The runs of the line are in the order they are displayed.
        [sequences sortUsingFunction: compareSequences context: NULL];
        if ([sequences count] == 0)
            return nil;
    }
    return sequences;
}
