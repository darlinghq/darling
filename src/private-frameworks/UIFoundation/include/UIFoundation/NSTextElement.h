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

#include <Foundation/Foundation.h>
#import <AppKit/NSTextContentManager.h>
#import <AppKit/NSTextRange.h>

// TextKit 2 text elements (public API, macOS 12), written from the public documentation. A text content storage divides its
// text into one NSTextParagraph per paragraph; a paragraph keeps its separator.

@interface NSTextElement : NSObject {
    NSTextContentManager *_textContentManager;
    NSTextRange *_elementRange;
}

- (instancetype) initWithTextContentManager: (NSTextContentManager *) textContentManager;

@property(assign) NSTextContentManager *textContentManager;
@property(retain) NSTextRange *elementRange;
@property(readonly) BOOL isRepresentedElement;

@end

@interface NSTextParagraph : NSTextElement {
    NSAttributedString *_attributedString;
}

- (instancetype) initWithAttributedString: (NSAttributedString *) attributedString;

// The paragraph with its separator, as in the content manager's text.
@property(readonly, copy) NSAttributedString *attributedString;
// The elementRange without the separator.
@property(readonly) NSTextRange *paragraphContentRange;
// The line or paragraph separator that ends the paragraph; nil for a last paragraph that has none.
@property(readonly) NSTextRange *paragraphSeparatorRange;

@end

typedef NS_OPTIONS(NSUInteger, NSTextContentManagerEnumerationOptions) {
    NSTextContentManagerEnumerationOptionsNone = 0,
    NSTextContentManagerEnumerationOptionsReverse = (1 << 0),
};

@interface NSTextContentManager (UIFoundationTextElements)

// Calls the block for the element that contains the location, then for the elements after it (before it with Reverse),
// until the block returns NO or the text ends. A nil location starts at the beginning (at the end with Reverse). Returns the
// location where the enumeration stopped: the end of the last element visited (its start with Reverse), or the starting
// location when there was none. The base class has no elements.
- (id<NSTextLocation>) enumerateTextElementsFromLocation: (id<NSTextLocation>) location
                                                 options: (NSTextContentManagerEnumerationOptions) options
                                              usingBlock: (BOOL (^)(NSTextElement *element)) block;
// The elements that intersect the range, in order.
- (NSArray *) textElementsForRange: (NSTextRange *) range;

@end
