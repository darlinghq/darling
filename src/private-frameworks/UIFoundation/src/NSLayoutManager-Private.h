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

#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTypesetter.h>

// The room that the kerning or tracking of a text adds after each glyph, and whether the font may kern pairs of glyphs.
typedef struct {
    CGFloat spacing;
    BOOL pairs;
} _UIFKerning;

_UIFKerning _UIFKerningForAttributes(NSDictionary *attributes);

// The room that a glyph takes after `previous`, for the advance (of the glyph after `previous`) that its font gives. A glyph
// without an advance, such as a mark, gets no spacing.
static inline CGFloat _UIFKernedAdvance(_UIFKerning kerning, CGFloat advance) {
    return advance != 0 ? advance + kerning.spacing : 0;
}

static inline CGFloat _UIFGlyphAdvance(NSFont *font, _UIFKerning kerning, NSGlyph glyph, NSGlyph previous) {
    BOOL ignore;
    return _UIFKernedAdvance(kerning, [font positionOfGlyph: glyph
                                            precededByGlyph: kerning.pairs ? previous : NSNullGlyph
                                                  isNominal: &ignore].x);
}

@interface NSLayoutManager (UIFoundationLineHeight)
- (CGFloat) _lineHeightForFont: (NSFont *) font;
- (BOOL) _attachmentLinesHaveFontRoom;
- (BOOL) _naturalAlignmentIsLeft;
- (BOOL) _paragraphSpacingAfterLastLineFits;
- (NSDictionary *) _lineMetricsAttributesAtIndex: (NSUInteger) index;
@end

@interface NSTypesetter (UIFoundationBaseline)
// How far the baseline offset and the superscript level of the attributes raise the text.
- (CGFloat) _raiseForAttributes: (NSDictionary *) attributes inLayoutManager: (NSLayoutManager *) layoutManager;
@end

@class _UIFGlyphSequence;

@interface NSLayoutManager (UIFoundationGlyphSequences)
// The sequence that holds the character, nil for a character that is laid out by itself. See NSGlyphSequence.h.
- (_UIFGlyphSequence *) _glyphSequenceAtCharacterIndex: (NSUInteger) charIndex;
@end

@interface NSLayoutManager (UIFoundationScreenFonts)
// The font that layout and drawing use in place of a font of the text: its screen variant when usesScreenFonts.
- (NSFont *) _layoutFontForFont: (NSFont *) font;
@end

@interface NSLayoutManager (UIFoundationTextStorageMove)
// Tells the text views of this layout manager that it now works on textStorage (nil: none): their storage, selection,
// display and size follow. A nil storage only invalidates the display; the views are not sized against no text.
- (void) _updateTextViewsForTextStorage: (NSTextStorage *) textStorage;
@end

@interface NSTypesetter (UIFoundationPartialLayout)
// Lays out whole lines from startGlyphIndex, below the line fragment of the glyph before it, until the line holding the glyph
// before endGlyphIndex is done (NSNotFound: the end of the text), or maxNumLines lines are (0: no limit), or the container is
// full. *nextGlyph is the first glyph not laid out. The extra line fragment is only set when the end of the text was reached.
- (void) _layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                 startingAtGlyphIndex: (NSUInteger) startGlyphIndex
               endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
             maxNumberOfLineFragments: (NSUInteger) maxNumLines
                       nextGlyphIndex: (NSUInteger *) nextGlyph;
// An edit moved the glyphs from glyphIndex on by delta: the typesetter's own per glyph data (bidi levels) moves with them.
- (void) _movePerGlyphDataFromIndex: (NSUInteger) glyphIndex by: (NSInteger) delta;
@end


@interface NSLayoutManager (UIFoundationTypesetterLayout)
- (NSRange) _layoutCharactersInRange: (NSRange) range usingTypesetter: (NSTypesetter *) typesetter
              maximumNumberOfLineFragments: (NSUInteger) limit;
@end

@interface NSLayoutManager (UIFoundationTextStorage)
// The text storage, which is not retained, is being deallocated.
- (void) _textStorageIsGone: (NSTextStorage *) textStorage;
@end

@interface NSLayoutManager (UIFoundationTextBlockLayout)
- (void) _addLine: (NSRange) range toTextBlock: (NSTextBlock *) block depth: (NSUInteger) depth bounds: (NSRect) bounds
           layout: (NSRect) layout inTextContainer: (NSTextContainer *) container;
@end

@interface NSLayoutManager (UIFoundationContainerLayout)
- (NSTextContainer *) _laidTextContainerBeforeGlyphAtIndex: (NSUInteger) index
                                                lineCount: (NSUInteger *) lineCount
                                            endsContainer: (BOOL *) endsContainer;
- (void) _setContainerLineCount: (NSUInteger) lineCount lastGlyph: (NSUInteger) glyphIndex;
- (NSUInteger) _truncateLine: (NSRange) line availableRect: (NSRect) available mode: (NSLineBreakMode) mode
                    alignment: (NSTextAlignment) alignment baseLevel: (uint8_t) baseLevel
                     baseline: (CGFloat) baseline typesetter: (NSTypesetter *) typesetter;
- (void) _setContainerEndAtGlyphIndex: (NSUInteger) glyphIndex closed: (BOOL) closed;
// What truncatedGlyphRangeInLineFragmentForGlyphAtIndex: answers, and what the ellipsis replaces (length 0: nothing).
- (NSRange) _truncatedRangeAtGlyphIndex: (NSUInteger) glyphIndex;
- (NSRange) _hiddenRangeAtGlyphIndex: (NSUInteger) glyphIndex;
- (void) _finishedLayoutWithFullContainers;
@end
