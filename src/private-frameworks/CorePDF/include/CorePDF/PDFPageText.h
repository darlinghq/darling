/*
 This file is part of Darling.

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

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

// The text of a page in content order, with one rectangle in page space for each UTF-16 unit
// (ISO 32000-1 9.3, 9.4 and 9.10). Spaces and line breaks are added from the positions.
@interface PDFPageText : NSObject
{
@private
    NSString *_string;
    NSData *_bounds;
}

- (instancetype)initWithPage:(CGPDFPageRef)page;

@property (nonatomic, readonly) NSString *string;
// CGRectZero for an index past the end.
- (CGRect)boundsAtIndex:(NSUInteger)index;
// The same rectangle in the frame of the text: page space turned back by the writing angle.
- (CGRect)textBoundsAtIndex:(NSUInteger)index;
// The writing angle in radians, counterclockwise.
- (CGFloat)angleAtIndex:(NSUInteger)index;

@end
