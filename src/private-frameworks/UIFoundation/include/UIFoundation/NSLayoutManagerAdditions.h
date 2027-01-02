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

// NSLayoutManager, NSTextStorage and NSTextAttachment API (public) that the older class headers do not declare.

#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextStorage.h>
#import <CoreText/CoreText.h>

@interface NSLayoutManager (UIFoundationAdditions)
@property(readonly) BOOL hasNonContiguousLayout;
@property BOOL limitsLayoutForSuspiciousContents;
- (void) processEditingForTextStorage: (NSTextStorage *) textStorage edited: (NSTextStorageEditActions) editMask
                                range: (NSRange) newCharRange changeInLength: (NSInteger) delta
                     invalidatedRange: (NSRange) invalidatedCharRange;
- (void) ensureGlyphsForCharacterRange: (NSRange) charRange;
- (void) ensureGlyphsForGlyphRange: (NSRange) glyphRange;
- (void) ensureLayoutForBoundingRect: (NSRect) bounds inTextContainer: (NSTextContainer *) container;
- (void) setGlyphs: (const CGGlyph *) glyphs properties: (const NSGlyphProperty *) properties
    characterIndexes: (const NSUInteger *) characterIndexes font: (NSFont *) font forGlyphRange: (NSRange) glyphRange;
- (CGGlyph) CGGlyphAtIndex: (NSUInteger) glyphIndex isValidIndex: (BOOL *) isValidIndex;
- (CGGlyph) CGGlyphAtIndex: (NSUInteger) glyphIndex;
- (CGGlyph) glyphAtIndex: (NSUInteger) glyphIndex isValidIndex: (BOOL *) isValidIndex;
- (CGGlyph) glyphAtIndex: (NSUInteger) glyphIndex;
- (BOOL) isValidGlyphIndex: (NSUInteger) glyphIndex;
- (NSGlyphProperty) propertyForGlyphAtIndex: (NSUInteger) glyphIndex;
- (NSUInteger) getGlyphsInRange: (NSRange) glyphRange glyphs: (CGGlyph *) glyphs properties: (NSGlyphProperty *) properties
               characterIndexes: (NSUInteger *) characterIndexes bidiLevels: (unsigned char *) bidiLevels;
- (NSTextContainer *) textContainerForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                           withoutAdditionalLayout: (BOOL) flag;
- (NSRect) lineFragmentRectForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                   withoutAdditionalLayout: (BOOL) flag;
- (NSRect) lineFragmentUsedRectForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                       withoutAdditionalLayout: (BOOL) flag;
- (BOOL) notShownAttributeForGlyphAtIndex: (NSUInteger) glyphIndex;
- (BOOL) drawsOutsideLineFragmentForGlyphAtIndex: (NSUInteger) glyphIndex;
- (NSRange) truncatedGlyphRangeInLineFragmentForGlyphAtIndex: (NSUInteger) glyphIndex;
- (NSUInteger) getLineFragmentInsertionPointsForCharacterAtIndex: (NSUInteger) charIndex alternatePositions: (BOOL) alternate
                                                  inDisplayOrder: (BOOL) displayOrder positions: (CGFloat *) positions
                                                characterIndexes: (NSUInteger *) characterIndexes;
- (void) enumerateEnclosingRectsForGlyphRange: (NSRange) glyphRange withinSelectedGlyphRange: (NSRange) selectedRange
                              inTextContainer: (NSTextContainer *) container
                                   usingBlock: (void (^)(NSRect rect, BOOL *stop)) block;
@end

/* Implemented with the layout manager itself: PowerPC has it too. */
@interface NSLayoutManager (UIFoundationShowingGlyphs)
- (void) showCGGlyphs: (const CGGlyph *) glyphs positions: (const CGPoint *) positions count: (NSInteger) count
                 font: (NSFont *) font textMatrix: (CGAffineTransform) textMatrix
           attributes: (NSDictionary *) attributes inContext: (CGContextRef) context;
@end

/* The older names of NSControlCharacterAction. */
#define NSControlCharacterZeroAdvancementAction NSControlCharacterActionZeroAdvancement
#define NSControlCharacterWhitespaceAction NSControlCharacterActionWhitespace
#define NSControlCharacterHorizontalTabAction NSControlCharacterActionHorizontalTab
#define NSControlCharacterLineBreakAction NSControlCharacterActionLineBreak
#define NSControlCharacterParagraphBreakAction NSControlCharacterActionParagraphBreak
#define NSControlCharacterContainerBreakAction NSControlCharacterActionContainerBreak

@interface NSLayoutManager (UIFoundationDeclarations)
- (instancetype) initWithCoder: (NSCoder *) coder;
@property(assign, nullable) id<NSLayoutManagerDelegate> delegate;
@end

@interface NSTextStorage (UIFoundationDeclarations)
@property(assign, nullable) id<NSTextStorageDelegate> delegate;
@end

@protocol NSTextStorageObserving <NSObject>
@property(retain) NSTextStorage *textStorage;
- (void) processEditingForTextStorage: (NSTextStorage *) textStorage edited: (NSTextStorageEditActions) editMask
                                range: (NSRange) newCharRange changeInLength: (NSInteger) delta
                     invalidatedRange: (NSRange) invalidatedCharRange;
- (void) performEditingTransactionForTextStorage: (NSTextStorage *) textStorage usingBlock: (void (^)(void)) transaction;
@end

@interface NSTextStorage (UIFoundationAdditions)
@property(readonly) BOOL fixesAttributesLazily;
@property(weak) id<NSTextStorageObserving> textStorageObserver;
- (void) ensureAttributesAreFixedInRange: (NSRange) range;
@end

@protocol NSTextAttachmentContainer <NSObject>
- (id) imageForBounds: (CGRect) imageBounds textContainer: (NSTextContainer *) textContainer
    characterIndex: (NSUInteger) charIndex;
- (CGRect) attachmentBoundsForTextContainer: (NSTextContainer *) textContainer proposedLineFragment: (CGRect) lineFrag
                              glyphPosition: (CGPoint) position characterIndex: (NSUInteger) charIndex;
@end
