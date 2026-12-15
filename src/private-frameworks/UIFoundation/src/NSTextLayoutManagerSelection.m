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


// NSTextLayoutManager as the data source of text selection navigation, written from the public TextKit 2 documentation:
// locations and offsets come from the content manager, lines and caret offsets from the layout fragments' line fragments.

#import <AppKit/NSAttributedString.h>
#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSTextStorage.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import <UIFoundation/NSTextLineFragment.h>
#import "NSTextKit2-Private.h"

// The layout fragment and line fragment that hold the offset (the last line for the end of the text).
static BOOL lineAtOffset(NSTextLayoutManager *manager, NSUInteger offset, NSTextLayoutFragment **fragmentOut,
                         NSTextLineFragment **lineOut)
{
    NSTextLayoutFragment *fragment = [manager textLayoutFragmentForLocation: [_NSTextRangeForCharacterRange(NSMakeRange(offset, 0)) location]];
    NSArray *lines = [fragment textLineFragments];
    if (fragment == nil || [lines count] == 0)
        return NO;
    NSUInteger elementStart = _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
    NSTextLineFragment *found = [lines lastObject];
    for (NSTextLineFragment *line in lines) {
        if (offset < elementStart + NSMaxRange([line characterRange])) {
            found = line;
            break;
        }
    }
    *fragmentOut = fragment;
    *lineOut = found;
    return YES;
}

static NSRange documentRangeOfLine(NSTextLayoutFragment *fragment, NSTextLineFragment *line) {
    NSRange range = [line characterRange];
    range.location += _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
    return range;
}

@implementation NSTextLayoutManager (UIFoundationSelectionDataSource)

// A layout manager without a content manager has no text: no location, and NSNotFound for an offset, as the base content
// manager answers (Darling's choice).
- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location withOffset: (NSInteger) offset {
    return [[self textContentManager] locationFromLocation: location withOffset: offset];
}

- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from toLocation: (id<NSTextLocation>) to {
    NSTextContentManager *manager = [self textContentManager];
    return manager ? [manager offsetFromLocation: from toLocation: to] : NSNotFound;
}

- (void) enumerateSubstringsFromLocation: (id<NSTextLocation>) location
                                 options: (NSStringEnumerationOptions) options
                              usingBlock: (void (^)(NSString *substring, NSTextRange *substringRange,
                                                    NSTextRange *enclosingRange, BOOL *stop)) block
{
    NSString *string = [[[self _contentStorage] textStorage] string];
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    if (string == nil || offset == NSNotFound || offset > [string length])
        return;
    NSRange range = (options & NSStringEnumerationReverse) ? NSMakeRange(0, offset) : NSMakeRange(offset, [string length] - offset);
    [string enumerateSubstringsInRange: range
                               options: options
                            usingBlock: ^(NSString *substring, NSRange substringRange, NSRange enclosingRange, BOOL *stop) {
        block(substring, _NSTextRangeForCharacterRange(substringRange), _NSTextRangeForCharacterRange(enclosingRange), stop);
    }];
}

// The unit around the location; at the end of the text, the last one. A word is the word the location is in, and a character
// where it is between words.
- (NSTextRange *) textRangeForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                 enclosingLocation: (id<NSTextLocation>) location
{
    NSString *string = [[[self _contentStorage] textStorage] string];
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    if (string == nil || offset == NSNotFound || offset > [string length])
        return nil;
    if ([string length] == 0)
        return _NSTextRangeForCharacterRange(NSMakeRange(0, 0));
    NSUInteger index = MIN(offset, [string length] - 1);
    __block NSRange range = [string rangeOfComposedCharacterSequenceAtIndex: index];
    NSRange paragraph = [string paragraphRangeForRange: NSMakeRange(index, 0)];
    NSTextLayoutFragment *fragment;
    NSTextLineFragment *line;
    switch (granularity) {
    case NSTextSelectionGranularityParagraph:
        range = paragraph;
        break;
    case NSTextSelectionGranularityLine:
        range = lineAtOffset(self, index, &fragment, &line) ? documentRangeOfLine(fragment, line) : paragraph;
        break;
    case NSTextSelectionGranularityWord:
    case NSTextSelectionGranularitySentence: {
        BOOL words = granularity == NSTextSelectionGranularityWord;
        [string enumerateSubstringsInRange: paragraph
                                   options: words ? NSStringEnumerationByWords : NSStringEnumerationBySentences
                                usingBlock: ^(NSString *substring, NSRange substringRange, NSRange enclosingRange, BOOL *stop) {
            NSRange unit = words ? substringRange : enclosingRange;
            if (NSLocationInRange(index, unit)) {
                range = unit;
                *stop = YES;
            }
        }];
        break;
    }
    default:
        break;
    }
    return _NSTextRangeForCharacterRange(range);
}

// Left to right unless the paragraph style at the location says right to left (natural is left to right: Darling's choice).
- (NSTextSelectionNavigationWritingDirection) baseWritingDirectionAtLocation: (id<NSTextLocation>) location {
    NSTextStorage *storage = [[self _contentStorage] textStorage];
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    if (offset == NSNotFound || [storage length] == 0)
        return NSTextSelectionNavigationWritingDirectionLeftToRight;
    NSParagraphStyle *style = [storage attribute: NSParagraphStyleAttributeName atIndex: MIN(offset, [storage length] - 1) effectiveRange: NULL];
    return [style baseWritingDirection] == NSWritingDirectionRightToLeft ? NSTextSelectionNavigationWritingDirectionRightToLeft
                                                                         : NSTextSelectionNavigationWritingDirectionLeftToRight;
}

- (NSTextSelectionNavigationLayoutOrientation) textLayoutOrientationAtLocation: (id<NSTextLocation>) location {
    return NSTextSelectionNavigationLayoutOrientationHorizontal;
}

// The caret offsets of the line that holds the location, one per character position of the line, then the end of the line
// as the trailing edge of its last character. Offsets are x in the layout fragment's coordinates, as the text segments are.
- (void) enumerateCaretOffsetsInLineFragmentAtLocation: (id<NSTextLocation>) location
                                            usingBlock: (void (^)(CGFloat caretOffset, id<NSTextLocation> caretLocation,
                                                                  BOOL leadingEdge, BOOL *stop)) block
{
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    NSTextLayoutFragment *fragment;
    NSTextLineFragment *line;
    if (offset == NSNotFound || !lineAtOffset(self, offset, &fragment, &line))
        return;
    NSUInteger elementStart = _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
    NSRange characters = [line characterRange];
    CGFloat left = [line typographicBounds].origin.x;
    BOOL stop = NO;
    for (NSUInteger index = characters.location; index <= NSMaxRange(characters) && !stop; index++) {
        BOOL end = index == NSMaxRange(characters);
        block(left + [line locationForCharacterAtIndex: (NSInteger) index].x,
              [_NSTextRangeForCharacterRange(NSMakeRange(elementStart + index, 0)) location], !end, &stop);
    }
}

// The line at the point, in text container coordinates: the first line whose bottom is below it, or the last line.
- (NSTextRange *) lineFragmentRangeForPoint: (CGPoint) point inContainerAtLocation: (id<NSTextLocation>) location {
    NSTextLayoutFragment *fragment = [self textLayoutFragmentForPosition: point];
    NSArray *lines = [fragment textLineFragments];
    if ([lines count] == 0)
        return nil;
    CGFloat y = point.y - CGRectGetMinY([fragment layoutFragmentFrame]);
    NSTextLineFragment *found = [lines lastObject];
    for (NSTextLineFragment *line in lines) {
        if (y < CGRectGetMaxY([line typographicBounds])) {
            found = line;
            break;
        }
    }
    return _NSTextRangeForCharacterRange(documentRangeOfLine(fragment, found));
}

// There is one text container, which holds the whole text: its boundaries are the start and the end of the document. The
// boundary is not reported for the location itself (Darling's choice, not probed).
- (void) enumerateContainerBoundariesFromLocation: (id<NSTextLocation>) location
                                          reverse: (BOOL) reverse
                                       usingBlock: (void (^)(id<NSTextLocation> boundaryLocation, BOOL *stop)) block
{
    NSTextRange *document = [self documentRange];
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    if ([self textContainer] == nil || document == nil || offset == NSNotFound)
        return;
    BOOL stop = NO;
    if (reverse) {
        if (offset > _NSTextOffsetOfLocation([document location]))
            block([document location], &stop);
    } else if (offset < _NSTextOffsetOfLocation([document endLocation])) {
        block([document endLocation], &stop);
    }
}

@end
