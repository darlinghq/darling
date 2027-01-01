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

// NSLayoutManager, NSTextStorage and NSTextAttachment members, written from the public documentation. The layout
// manager here has one glyph per character, so glyph and character indexes are the same.

#import <AppKit/NSFont.h>
#import <AppKit/NSTextView.h>
#import <CoreFoundation/CoreFoundation.h>
#import <UIFoundation/NSLayoutManagerAdditions.h>
#import "NSGlyphSequence.h"
#import "NSLayoutManager-Private.h"
#import <objc/runtime.h>

static const char limitsSuspiciousKey;

@implementation NSLayoutManager (UIFoundationAdditions)

- (BOOL) hasNonContiguousLayout {
    return NO;
}

- (BOOL) limitsLayoutForSuspiciousContents {
    return [objc_getAssociatedObject(self, &limitsSuspiciousKey) boolValue];
}

// Stored only.
- (void) setLimitsLayoutForSuspiciousContents: (BOOL) flag {
    objc_setAssociatedObject(self, &limitsSuspiciousKey, [NSNumber numberWithBool: flag], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (void) processEditingForTextStorage: (NSTextStorage *) textStorage edited: (NSTextStorageEditActions) editMask
                                range: (NSRange) newCharRange changeInLength: (NSInteger) delta
                     invalidatedRange: (NSRange) invalidatedCharRange
{
    [self textStorage: textStorage edited: editMask range: newCharRange changeInLength: delta
      invalidatedRange: invalidatedCharRange];
}

// Glyphs are made as part of layout.
- (void) ensureGlyphsForCharacterRange: (NSRange) charRange {
    [self ensureLayoutForCharacterRange: charRange];
}

- (void) ensureGlyphsForGlyphRange: (NSRange) glyphRange {
    [self ensureLayoutForGlyphRange: glyphRange];
}

- (void) ensureLayoutForBoundingRect: (NSRect) bounds inTextContainer: (NSTextContainer *) container {
    [self ensureLayoutForTextContainer: container];
}

// Accepted and dropped, as by -insertGlyph:atGlyphIndex:characterIndex:: there is no glyph cache.
- (void) setGlyphs: (const CGGlyph *) glyphs properties: (const NSGlyphProperty *) properties
    characterIndexes: (const NSUInteger *) characterIndexes font: (NSFont *) font forGlyphRange: (NSRange) glyphRange
{
}

- (BOOL) isValidGlyphIndex: (NSUInteger) glyphIndex {
    return glyphIndex < [self numberOfGlyphs];
}

- (CGGlyph) CGGlyphAtIndex: (NSUInteger) glyphIndex isValidIndex: (BOOL *) isValidIndex {
    BOOL valid = [self isValidGlyphIndex: glyphIndex];
    if (isValidIndex != NULL)
        *isValidIndex = valid;
    if (!valid)
        return 0;
    NSGlyph glyph = 0;
    [self getGlyphs: &glyph range: NSMakeRange(glyphIndex, 1)];
    return (CGGlyph) glyph;
}

- (CGGlyph) CGGlyphAtIndex: (NSUInteger) glyphIndex {
    BOOL valid;
    CGGlyph glyph = [self CGGlyphAtIndex: glyphIndex isValidIndex: &valid];
    if (!valid)
        [NSException raise: NSRangeException
                    format: @"-[NSLayoutManager CGGlyphAtIndex:]: index %lu out of range", (unsigned long) glyphIndex];
    return glyph;
}

- (CGGlyph) glyphAtIndex: (NSUInteger) glyphIndex isValidIndex: (BOOL *) isValidIndex {
    return [self CGGlyphAtIndex: glyphIndex isValidIndex: isValidIndex];
}

- (CGGlyph) glyphAtIndex: (NSUInteger) glyphIndex {
    return [self CGGlyphAtIndex: glyphIndex];
}

- (NSGlyphProperty) propertyForGlyphAtIndex: (NSUInteger) glyphIndex {
    if (![self isValidGlyphIndex: glyphIndex])
        return (NSGlyphProperty) 0;
    unichar character = [[[self textStorage] string] characterAtIndex: glyphIndex];
    _UIFGlyphSequence *sequence = [self _glyphSequenceAtCharacterIndex: glyphIndex];
    if ((sequence != nil && glyphIndex > sequence->_range.location) || CFStringIsSurrogateLowCharacter(character))
        return NSGlyphPropertyNull;
    if ([[NSCharacterSet controlCharacterSet] characterIsMember: character] ||
        [[NSCharacterSet newlineCharacterSet] characterIsMember: character])
        return NSGlyphPropertyControlCharacter;
    if ([[NSCharacterSet whitespaceCharacterSet] characterIsMember: character])
        return NSGlyphPropertyElastic;
    if ([[NSCharacterSet nonBaseCharacterSet] characterIsMember: character])
        return NSGlyphPropertyNonBaseCharacter;
    return (NSGlyphProperty) 0;
}

- (NSUInteger) getGlyphsInRange: (NSRange) glyphRange glyphs: (CGGlyph *) glyphs properties: (NSGlyphProperty *) properties
               characterIndexes: (NSUInteger *) characterIndexes bidiLevels: (unsigned char *) bidiLevels
{
    NSUInteger total = [self numberOfGlyphs];
    if (glyphRange.location >= total)
        return 0;
    NSUInteger count = MIN(glyphRange.length, total - glyphRange.location);
    for (NSUInteger index = 0; index < count; index++) {
        NSUInteger glyph = glyphRange.location + index;
        if (glyphs != NULL)
            glyphs[index] = [self CGGlyphAtIndex: glyph];
        if (properties != NULL)
            properties[index] = [self propertyForGlyphAtIndex: glyph];
        if (characterIndexes != NULL)
            characterIndexes[index] = glyph;
        if (bidiLevels != NULL)
            bidiLevels[index] = 0;
    }
    return count;
}

- (NSTextContainer *) textContainerForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                           withoutAdditionalLayout: (BOOL) flag
{
    return [self textContainerForGlyphAtIndex: glyphIndex effectiveRange: range];
}

- (NSRect) lineFragmentRectForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                   withoutAdditionalLayout: (BOOL) flag
{
    return [self lineFragmentRectForGlyphAtIndex: glyphIndex effectiveRange: range];
}

- (NSRect) lineFragmentUsedRectForGlyphAtIndex: (NSUInteger) glyphIndex effectiveRange: (NSRangePointer) range
                       withoutAdditionalLayout: (BOOL) flag
{
    return [self lineFragmentUsedRectForGlyphAtIndex: glyphIndex effectiveRange: range];
}

// -setNotShownAttribute:forGlyphAtIndex: and -setDrawsOutsideLineFragment:forGlyphAtIndex: store nothing.
- (BOOL) notShownAttributeForGlyphAtIndex: (NSUInteger) glyphIndex {
    return NO;
}

- (BOOL) drawsOutsideLineFragmentForGlyphAtIndex: (NSUInteger) glyphIndex {
    return NO;
}

- (NSRange) truncatedGlyphRangeInLineFragmentForGlyphAtIndex: (NSUInteger) glyphIndex {
    return [self _truncatedRangeAtGlyphIndex: glyphIndex];
}

// The insertion points of the line that holds the character. The ellipsis has one point for the range it replaces.
- (NSUInteger) getLineFragmentInsertionPointsForCharacterAtIndex: (NSUInteger) charIndex alternatePositions: (BOOL) alternate
                                                  inDisplayOrder: (BOOL) displayOrder positions: (CGFloat *) positions
                                                characterIndexes: (NSUInteger *) characterIndexes
{
    if (charIndex >= [self numberOfGlyphs])
        return 0;
    NSRange line = NSMakeRange(0, 0);
    NSRect rect = [self lineFragmentUsedRectForGlyphAtIndex: charIndex effectiveRange: &line];
    if (NSHeight(rect) == 0)
        return 0;
    NSRange hidden = [self _hiddenRangeAtGlyphIndex: charIndex];
    NSUInteger count = 0;
    for (NSUInteger index = line.location; index < NSMaxRange(line); count++) {
        if (positions != NULL)
            positions[count] = [self lineFragmentRectForGlyphAtIndex: index effectiveRange: NULL].origin.x +
                               [self locationForGlyphAtIndex: index].x;
        if (characterIndexes != NULL)
            characterIndexes[count] = index;
        index = hidden.length != 0 && index == hidden.location ? NSMaxRange(hidden) : index + 1;
    }
    if (positions != NULL)
        positions[count] = NSMaxX(rect) -
                [[self textContainerForGlyphAtIndex: charIndex effectiveRange: NULL] lineFragmentPadding];
    if (characterIndexes != NULL)
        characterIndexes[count] = NSMaxRange(line);
    return count + 1;
}

- (void) enumerateEnclosingRectsForGlyphRange: (NSRange) glyphRange withinSelectedGlyphRange: (NSRange) selectedRange
                              inTextContainer: (NSTextContainer *) container
                                   usingBlock: (void (^)(NSRect rect, BOOL *stop)) block
{
    NSUInteger count = 0;
    NSRect *rects = [self rectArrayForGlyphRange: glyphRange withinSelectedGlyphRange: selectedRange
                                 inTextContainer: container rectCount: &count];
    // The array is the layout manager's, which the block may call into.
    NSData *copy = [NSData dataWithBytes: rects length: count * sizeof(NSRect)];
    BOOL stop = NO;
    for (NSUInteger index = 0; index < count && !stop; index++)
        block(((const NSRect *) [copy bytes])[index], &stop);
}

- (void) showCGGlyphs: (const CGGlyph *) glyphs positions: (const CGPoint *) positions count: (NSInteger) count
                 font: (NSFont *) font textMatrix: (CGAffineTransform) textMatrix
           attributes: (NSDictionary *) attributes inContext: (CGContextRef) context
{
    if (glyphs == NULL || positions == NULL || count <= 0 || font == nil || context == NULL)
        return;
    CGContextSaveGState(context);
    CGContextSetTextMatrix(context, textMatrix);
    CTFontDrawGlyphs((CTFontRef) font, glyphs, positions, count, context);
    CGContextRestoreGState(context);
}

@end

static const char observerKey;

// Holds a text storage's weak reference to its observer; the reference is
// unregistered when the text storage releases the box.
@interface _NSTextStorageObserverBox : NSObject {
@public
    id observer;
}
@end

@implementation _NSTextStorageObserverBox
- (void) dealloc {
    objc_storeWeak(&observer, nil);
    [super dealloc];
}
@end

@implementation NSTextStorage (UIFoundationAdditions)

// Attributes are fixed as the text is edited.
- (BOOL) fixesAttributesLazily {
    return NO;
}

- (void) ensureAttributesAreFixedInRange: (NSRange) range {
}

- (id<NSTextStorageObserving>) textStorageObserver {
    _NSTextStorageObserverBox *box = objc_getAssociatedObject(self, &observerKey);
    return box != nil ? objc_loadWeak(&box->observer) : nil;
}

- (void) setTextStorageObserver: (id<NSTextStorageObserving>) observer {
    _NSTextStorageObserverBox *box = objc_getAssociatedObject(self, &observerKey);
    if (box == nil) {
        box = [[_NSTextStorageObserverBox alloc] init];
        objc_setAssociatedObject(self, &observerKey, box, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [box release];
    }
    objc_storeWeak(&box->observer, observer);
}

@end

@interface NSTextAttachment (UIFoundationAttachmentContainer) <NSTextAttachmentContainer>
@end

@implementation NSTextAttachment (UIFoundationAttachmentContainer)

- (id) imageForBounds: (CGRect) imageBounds textContainer: (NSTextContainer *) textContainer
    characterIndex: (NSUInteger) charIndex
{
    return [self image];
}

- (CGRect) attachmentBoundsForTextContainer: (NSTextContainer *) textContainer proposedLineFragment: (CGRect) lineFrag
                              glyphPosition: (CGPoint) position characterIndex: (NSUInteger) charIndex
{
    if (!CGRectEqualToRect([self bounds], CGRectZero))
        return [self bounds];
    NSSize size = [(id) [self image] size];
    return CGRectMake(0, 0, size.width, size.height);
}

@end

