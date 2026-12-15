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

// TextKit 2 text elements, written from the public documentation. NSTextContentStorage divides its text into paragraph
// elements; element ranges are character offset ranges of the content storage.

#import <AppKit/NSTextStorage.h>
#import "NSTextKit2-Private.h"

@implementation NSTextElement

- (instancetype) initWithTextContentManager: (NSTextContentManager *) textContentManager {
    self = [super init];
    if (self != nil)
        _textContentManager = textContentManager;
    return self;
}

- (void) dealloc {
    [_elementRange release];
    [super dealloc];
}

- (NSTextContentManager *) textContentManager {
    return _textContentManager;
}

- (void) setTextContentManager: (NSTextContentManager *) textContentManager {
    _textContentManager = textContentManager;
}

- (NSTextRange *) elementRange {
    return _elementRange;
}

- (void) setElementRange: (NSTextRange *) elementRange {
    [elementRange retain];
    [_elementRange release];
    _elementRange = elementRange;
}

- (BOOL) isRepresentedElement {
    return NO;
}

@end

@implementation NSTextParagraph

- (instancetype) initWithAttributedString: (NSAttributedString *) attributedString {
    self = [super initWithTextContentManager: nil];
    if (self != nil)
        _attributedString = [(attributedString ?: [[[NSAttributedString alloc] initWithString: @""] autorelease]) copy];
    return self;
}

- (void) dealloc {
    [_attributedString release];
    [super dealloc];
}

- (NSAttributedString *) attributedString {
    return _attributedString;
}

// The length of the separator the paragraph text ends with.
- (NSUInteger) separatorLength {
    NSString *string = [_attributedString string];
    NSUInteger start, end, contentsEnd;
    [string getParagraphStart: &start end: &end contentsEnd: &contentsEnd forRange: NSMakeRange(0, [string length])];
    // The separator of the last paragraph of the text.
    return [string length] - contentsEnd;
}

- (NSTextRange *) paragraphContentRange {
    NSTextRange *range = [self elementRange];
    if (range == nil)
        return nil;
    NSUInteger start = _NSTextOffsetOfLocation([range location]);
    if (start == NSNotFound)
        return nil;
    return _NSTextRangeForCharacterRange(NSMakeRange(start, [_attributedString length] - [self separatorLength]));
}

- (NSTextRange *) paragraphSeparatorRange {
    NSTextRange *range = [self elementRange];
    NSUInteger separator = [self separatorLength];
    if (range == nil || separator == 0)
        return nil;
    NSUInteger start = _NSTextOffsetOfLocation([range location]);
    if (start == NSNotFound)
        return nil;
    return _NSTextRangeForCharacterRange(NSMakeRange(start + [_attributedString length] - separator, separator));
}

@end

@implementation NSTextContentManager (UIFoundationTextElements)

- (id<NSTextLocation>) enumerateTextElementsFromLocation: (id<NSTextLocation>) location
                                                 options: (NSTextContentManagerEnumerationOptions) options
                                              usingBlock: (BOOL (^)(NSTextElement *element)) block
{
    return location;
}

- (NSArray *) textElementsForRange: (NSTextRange *) range {
    NSMutableArray *elements = [NSMutableArray array];
    if (range == nil)
        return elements;
    [self enumerateTextElementsFromLocation: [range location]
                                    options: NSTextContentManagerEnumerationOptionsNone
                                 usingBlock: ^BOOL (NSTextElement *element) {
        if (![[element elementRange] intersectsWithTextRange: range] &&
            !([[element elementRange] isEmpty] && [range containsLocation: [[element elementRange] location]]))
            return NO;
        [elements addObject: element];
        return YES;
    }];
    return elements;
}

@end

@implementation NSTextContentStorage (UIFoundationTextElements)

- (NSTextParagraph *) _paragraphElementAtOffset: (NSUInteger) offset {
    NSString *string = [[self textStorage] string];
    NSUInteger length = [string length];
    if (offset >= length)
        return nil;
    NSUInteger start, end;
    [string getParagraphStart: &start end: &end contentsEnd: NULL forRange: NSMakeRange(offset, 0)];
    NSTextParagraph *paragraph = nil;
    id<NSTextContentStorageDelegate> delegate = [self delegate];
    if ([delegate respondsToSelector: @selector(textContentStorage:textParagraphWithRange:)])
        paragraph = [delegate textContentStorage: self textParagraphWithRange: NSMakeRange(start, end - start)];
    // A nil answer gets the default paragraph. One whose text is not the characters of the range would break the offsets
    // of every element after it, so it is an error (Darling's choice).
    if (paragraph != nil && [[paragraph attributedString] length] != end - start)
        [NSException raise: NSInternalInconsistencyException
                    format: @"-[%@ textContentStorage:textParagraphWithRange:] of %@ returned %@ whose text is not the %lu characters at %lu",
                            [delegate class], delegate, paragraph, (unsigned long) (end - start), (unsigned long) start];
    if (paragraph == nil)
        paragraph = [[[NSTextParagraph alloc]
                initWithAttributedString: [[self textStorage] attributedSubstringFromRange: NSMakeRange(start, end - start)]]
                autorelease];
    [paragraph setTextContentManager: self];
    [paragraph setElementRange: _NSTextRangeForCharacterRange(NSMakeRange(start, end - start))];
    return paragraph;
}

- (id<NSTextLocation>) enumerateTextElementsFromLocation: (id<NSTextLocation>) location
                                                 options: (NSTextContentManagerEnumerationOptions) options
                                              usingBlock: (BOOL (^)(NSTextElement *element)) block
{
    NSUInteger length = [[[self textStorage] string] length];
    BOOL reverse = (options & NSTextContentManagerEnumerationOptionsReverse) != 0;
    NSUInteger offset = location == nil ? (reverse ? length : 0) : _NSTextOffsetOfLocation(location);
    if (offset == NSNotFound || offset > length)
        return location;

    id<NSTextLocation> stopped = location;
    // Reverse enumeration starts with the paragraph holding the character before the location.
    if (reverse) {
        if (offset == 0)
            return location;
        offset--;
    }
    while (offset < length) {
        NSTextParagraph *paragraph = [self _paragraphElementAtOffset: offset];
        if (paragraph == nil)
            break;
        NSTextRange *range = [paragraph elementRange];
        stopped = reverse ? [range location] : [range endLocation];
        // An element the delegate rejects is skipped; the enumeration goes on past it.
        id<NSTextContentManagerDelegate> delegate = [self delegate];
        BOOL wanted = ![delegate respondsToSelector: @selector(textContentManager:shouldEnumerateTextElement:options:)] ||
                      [delegate textContentManager: self shouldEnumerateTextElement: paragraph options: options];
        if (wanted && !block(paragraph))
            break;
        NSUInteger start = _NSTextOffsetOfLocation([range location]);
        if (reverse) {
            if (start == 0)
                break;
            offset = start - 1;
        } else {
            offset = _NSTextOffsetOfLocation([range endLocation]);
        }
    }
    return stopped;
}

@end
