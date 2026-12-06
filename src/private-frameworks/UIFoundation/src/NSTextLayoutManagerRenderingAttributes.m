/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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



#import <AppKit/NSAttributedString.h>
#import <AppKit/NSTextStorage.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import <UIFoundation/NSTextLayoutManagerRenderingAttributes.h>
#import "NSTextKit2-Private.h"

// Rendering attributes are kept in an attributed string with one placeholder character per document character: the
// string's own attribute runs are the runs, and edits of the document replace the same characters here.

static NSAttributedString *placeholder(NSUInteger length) {
    return [[[NSAttributedString alloc] initWithString: [@"" stringByPaddingToLength: length withString: @" " startingAtIndex: 0]]
            autorelease];
}

@implementation NSTextLayoutManager (UIFoundationRenderingAttributes)

- (void (^)(NSTextLayoutManager *, NSTextLayoutFragment *)) renderingAttributesValidator {
    return TLM_LAYOUT(self)->_renderingAttributesValidator;
}

- (void) setRenderingAttributesValidator: (void (^)(NSTextLayoutManager *, NSTextLayoutFragment *)) validator {
    id copy = [validator copy];
    [TLM_LAYOUT(self)->_renderingAttributesValidator release];
    TLM_LAYOUT(self)->_renderingAttributesValidator = copy;
}

- (NSMutableAttributedString *) _renderingStore {
    NSUInteger length = [self _textLength];
    if (TLM_LAYOUT(self)->_renderingAttributes != nil && [TLM_LAYOUT(self)->_renderingAttributes length] != length) {
        // A text storage delegate or an earlier observer runs before our notification: if the store is exactly one edit
        // behind, the edit being processed is applied now and the notification skips it. Anything else cannot be followed
        // and starts over.
        NSInteger change = [TLM_LAYOUT(self)->_observedStorage changeInLength];
        if (!TLM_LAYOUT(self)->_renderingAdjustedForEdit && (NSInteger) [TLM_LAYOUT(self)->_renderingAttributes length] == (NSInteger) length - change) {
            [self _adjustRenderingAttributesForEditedRange: [TLM_LAYOUT(self)->_observedStorage editedRange] changeInLength: change];
            TLM_LAYOUT(self)->_renderingAdjustedForEdit = YES;
        }
        if ([TLM_LAYOUT(self)->_renderingAttributes length] != length) {
            [TLM_LAYOUT(self)->_renderingAttributes release];
            TLM_LAYOUT(self)->_renderingAttributes = nil;
        }
    }
    if (TLM_LAYOUT(self)->_renderingAttributes == nil) {
        TLM_LAYOUT(self)->_renderingAttributes = [[NSMutableAttributedString alloc] initWithAttributedString: placeholder(length)];
    }
    return TLM_LAYOUT(self)->_renderingAttributes;
}

// The range clipped to the document, or a length-0 range when it is not one of ours.
- (NSRange) _clippedRange: (NSTextRange *) textRange {
    NSUInteger from = _NSTextOffsetOfLocation([textRange location]);
    NSUInteger to = _NSTextOffsetOfLocation([textRange endLocation]);
    NSUInteger length = [self _textLength];
    if (from == NSNotFound || to == NSNotFound || from > length)
        return NSMakeRange(0, 0);
    return NSMakeRange(from, MIN(to, length) - from);
}

- (void) setRenderingAttributes: (NSDictionary *) renderingAttributes forTextRange: (NSTextRange *) textRange {
    NSRange range = [self _clippedRange: textRange];
    if (range.length > 0)
        [[self _renderingStore] setAttributes: renderingAttributes range: range];
}

- (void) addRenderingAttribute: (NSString *) renderingAttribute value: (id) value forTextRange: (NSTextRange *) textRange {
    NSRange range = [self _clippedRange: textRange];
    if (range.length == 0)
        return;
    if (value == nil)
        [[self _renderingStore] removeAttribute: renderingAttribute range: range];
    else
        [[self _renderingStore] addAttribute: renderingAttribute value: value range: range];
}

- (void) removeRenderingAttribute: (NSString *) renderingAttribute forTextRange: (NSTextRange *) textRange {
    [self addRenderingAttribute: renderingAttribute value: nil forTextRange: textRange];
}

- (void) enumerateRenderingAttributesFromLocation: (id<NSTextLocation>) location
                                          reverse: (BOOL) reverse
                                       usingBlock: (BOOL (^)(NSTextLayoutManager *textLayoutManager, NSDictionary *attributes,
                                                             NSTextRange *textRange)) block
{
    NSMutableAttributedString *store = [self _renderingStore];
    NSUInteger length = [store length];
    NSUInteger offset = location == nil ? (reverse ? length : 0) : _NSTextOffsetOfLocation(location);
    if (offset == NSNotFound || offset > length)
        return;
    // Reverse starts with the run that holds the character before the location.
    if (reverse && offset == 0)
        return;
    NSUInteger index = reverse ? offset - 1 : offset;
    while (index < length) {
        NSRange run;
        NSDictionary *attributes = [store attributesAtIndex: index longestEffectiveRange: &run inRange: NSMakeRange(0, length)];
        if ([attributes count] > 0 && !block(self, attributes, _NSTextRangeForCharacterRange(run)))
            return;
        if (reverse) {
            if (run.location == 0)
                return;
            index = run.location - 1;
        } else {
            index = NSMaxRange(run);
        }
    }
}

- (void) invalidateRenderingAttributesForTextRange: (NSTextRange *) textRange {
    for (NSTextLayoutFragment *fragment in [[TLM_LAYOUT(self)->_laidOutFragments copy] autorelease]) {
        if ([[fragment rangeInElement] intersectsWithTextRange: textRange])
            [self _validateRenderingAttributesForFragment: fragment];
    }
}

- (void) _validateRenderingAttributesForFragment: (NSTextLayoutFragment *) fragment {
    void (^validator)(NSTextLayoutManager *, NSTextLayoutFragment *) = TLM_LAYOUT(self)->_renderingAttributesValidator;
    if (validator != nil)
        validator(self, fragment);
}

- (void) _enumerateRenderingRunsInRange: (NSRange) range usingBlock: (void (^)(NSRange runRange, NSDictionary *attributes)) block {
    if (TLM_LAYOUT(self)->_renderingAttributes == nil || NSMaxRange(range) > [TLM_LAYOUT(self)->_renderingAttributes length])
        return;
    NSUInteger index = range.location;
    while (index < NSMaxRange(range)) {
        NSRange run;
        NSDictionary *attributes = [TLM_LAYOUT(self)->_renderingAttributes attributesAtIndex: index longestEffectiveRange: &run inRange: range];
        if ([attributes count] > 0)
            block(run, attributes);
        index = NSMaxRange(run);
    }
}

// A replacement of characters replaces the same characters here, without attributes; an edit of attributes only changes
// nothing.
- (void) _adjustRenderingAttributesForEditedRange: (NSRange) editedRange changeInLength: (NSInteger) delta {
    if (TLM_LAYOUT(self)->_renderingAttributes == nil)
        return;
    NSInteger oldLength = (NSInteger) editedRange.length - delta;
    if (oldLength < 0 || NSMaxRange(NSMakeRange(editedRange.location, (NSUInteger) oldLength)) > [TLM_LAYOUT(self)->_renderingAttributes length]) {
        [TLM_LAYOUT(self)->_renderingAttributes release];
        TLM_LAYOUT(self)->_renderingAttributes = nil;
        return;
    }
    [TLM_LAYOUT(self)->_renderingAttributes replaceCharactersInRange: NSMakeRange(editedRange.location, (NSUInteger) oldLength)
                              withAttributedString: placeholder(editedRange.length)];
}

@end
