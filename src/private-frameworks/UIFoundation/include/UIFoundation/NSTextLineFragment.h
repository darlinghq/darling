/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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
#include <CoreGraphics/CoreGraphics.h>

// One line of text from TextKit 2. Public API (NSTextLineFragment, macOS 12). Coordinates are those of the line
// fragment: the origin is the top left corner of its typographic bounds, y grows downwards, and character indexes are
// indexes into attributedString (characterRange is the part of it that this line shows).
@interface NSTextLineFragment : NSObject {
    NSAttributedString *_attributedString;
    NSRange _characterRange;
    void *_line;
    CGFloat _ascent;
    CGFloat _descent;
    CGFloat _leading;
    CGFloat _width;
    CGPoint _origin;
    NSDictionary *_attachmentBounds;
    NSArray *_segments;
}

- (instancetype) initWithAttributedString: (NSAttributedString *) attributedString range: (NSRange) range;
- (instancetype) initWithString: (NSString *) string attributes: (NSDictionary *) attributes range: (NSRange) range;

@property(readonly) NSAttributedString *attributedString;
@property(readonly) NSRange characterRange;
@property(readonly) CGRect typographicBounds;
@property(readonly) CGPoint glyphOrigin;

- (CGPoint) locationForCharacterAtIndex: (NSInteger) index;
- (NSInteger) characterIndexForPoint: (CGPoint) point;
- (CGFloat) fractionOfDistanceThroughGlyphForPoint: (CGPoint) point;
// The point is the top left corner of the line; the line hangs below it, whichever way the context's y axis points.
- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context;

// Where a layout fragment placed the line: typographicBounds then starts at this point of the layout fragment (zero for a
// line made on its own).
- (void) _setTypographicOrigin: (CGPoint) origin;
// Attachment-aware initializer: attachmentBounds maps NSNumber(character index in attributedString) to NSValue(NSRect).
- (instancetype) _initWithAttributedString: (NSAttributedString *) attributedString
                                     range: (NSRange) range
                          attachmentBounds: (NSDictionary *) attachmentBounds;
- (NSDictionary *) _attachmentBounds;

@end
