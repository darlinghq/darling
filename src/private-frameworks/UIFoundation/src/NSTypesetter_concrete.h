/* Copyright (c) 2006-2007 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import <AppKit/NSFont.h>
#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTypesetter.h>
#import "NSLayoutManager-Private.h"

@class NSRangeArray;

// The distance from the top of a line of the font to its baseline: the ascender rounded to the nearest point.
//
// QUIRK: macOS places the baseline at the rounded ascender, not the rounded-up one. Not documented. Evidence:
// black-box observation of -[NSLayoutManager defaultBaselineOffsetForFont:] and of the rows text is drawn in
// on macOS 10.14.4 and 26.7.3 (tier 2), for the system font at every size from 6 to 36 points. Some fonts with
// screen metrics, Helvetica for one, have a lower baseline there; that is not covered.
// Test: appkit_layout_baseline
static inline CGFloat NSLineBaselineOffsetForFont(NSFont *font) {
    return floor([font ascender] + 0.5);
}

// AppKit's NSTextContainer.h does not declare the macOS 10.11+ variant yet; UIFoundation
// implements it in NSTextContainer.m.
@interface NSTextContainer (UIFoundationLineFragment)
- (NSRect) lineFragmentRectForProposedRect: (NSRect) proposedRect
                                   atIndex: (NSUInteger) characterIndex
                          writingDirection: (NSWritingDirection) baseWritingDirection
                             remainingRect: (NSRect *) remainingRect;
@end

@interface NSTypesetter_concrete : NSTypesetter {
    IMP _layoutNextFragment;

    NSUInteger _nextGlyphLocation;
    NSUInteger _numberOfGlyphs;
    NSRange _glyphCacheRange;
    NSUInteger _glyphCacheCapacity;
    NSGlyph *_glyphCache;
    unichar *_characterCache;

    NSUInteger _bidiLevelsCapacity;
    uint8_t *_bidiLevels;
    uint8_t _currentBidiLevel;
    uint8_t _currentParagraphBidiLevel;

    BOOL _paragraphBreak;
    // Set when a line fragment layout ended the line (a break, a wrap or the end of the text).
    BOOL _lineCompleted;

    NSTextContainer *_container;
    NSSize _containerSize;

    NSDictionary *_attributes;
    NSRange _attributesRange;
    NSRange _attributesGlyphRange;
    NSFont *_font;
    CGFloat _fontAscender;
    CGFloat _fontDefaultLineHeight;
    NSPoint (*_positionOfGlyph)(NSFont *, SEL, NSGlyph, NSGlyph, BOOL *);
    _UIFKerning _kerning;
    NSTextAlignment _alignment;
    NSLineBreakMode _lineBreakMode;
    CGFloat _whitespaceAdvancement;

    NSRange _lineRange;
    NSRangeArray *_glyphRangesInLine;
    NSGlyph _previousGlyph;
    NSRect _scanRect;
    NSRect _wordWrapScanRect;
    NSRect _fullLineRect;
    CGFloat _maxAscender;
    CGFloat _maxDescender;
    CGFloat _lineHeight; // as the paragraph style wants it; the container can have less room

    NSRange _wordWrapRange;
    CGFloat _wordWrapWidth;
    CGFloat _wordWrapSpaceWidth;
    NSGlyph _wordWrapPreviousGlyph;

    NSTypesetter *_targetTypesetter;
    NSRect _lineProposedRect;
    NSRect _lineInitialRect;
    NSRange _paragraphGlyphRange;
    NSRange _paragraphSeparatorGlyphRange;
}

+ (NSTypesetter_concrete *) _activeEngineForTypesetter: (NSTypesetter *) target;
+ (void) _computeLineFragmentRect: (NSRectPointer) lineFragmentRect
                         usedRect: (NSRectPointer) lineFragmentUsedRect
                    remainingRect: (NSRectPointer) remainingRect
                 forTextContainer: (NSTextContainer *) container
                     proposedRect: (NSRect) proposedRect
                          atIndex: (NSUInteger) characterIndex
                 writingDirection: (NSWritingDirection) writingDirection
                      lineSpacing: (CGFloat) lineSpacing
           paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
            paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter;
- (NSRange) _activeParagraphGlyphRange;
- (NSRange) _activeParagraphSeparatorGlyphRange;
- (void) _layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                 startingAtGlyphIndex: (NSUInteger) glyphIndex
               endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
             maxNumberOfLineFragments: (NSUInteger) maxNumLines
                       nextGlyphIndex: (NSUInteger *) nextGlyph
                        forTypesetter: (NSTypesetter *) target;
- (void) _computeLineFragmentRect: (NSRectPointer) lineFragmentRect
                         usedRect: (NSRectPointer) lineFragmentUsedRect
                    remainingRect: (NSRectPointer) remainingRect
          forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                     proposedRect: (NSRect) proposedRect
                      lineSpacing: (CGFloat) lineSpacing
           paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
            paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter;

@end
