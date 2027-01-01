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

@class O2PDFCharWidths, PDFTextCMap;

// What the fonts of one page share.
typedef struct {
    NSMutableDictionary *cMaps; // the PDFTextCMap of each ToUnicode stream
    size_t widthWork;           // the widths set by /W arrays so far
} PDFTextShared;

// How the strings of one PDF font are read (ISO 32000-1 9.6, 9.7 and 9.10): the length of a
// character code, its text and its advance.
@interface PDFTextFont : NSObject
{
@private
    BOOL _composite;
    BOOL _identity;
    NSString *_encoding[256];
    CGFloat _widths[256];
    O2PDFCharWidths *_cidWidths;
    CGFloat _defaultWidth;
    CGFloat _ascent;
    CGFloat _descent;
    PDFTextCMap *_toUnicode;
}

// A NULL or broken dictionary gives a font that reads every byte as U+FFFD.
- (instancetype)initWithDictionary:(CGPDFDictionaryRef)dictionary shared:(PDFTextShared *)shared;

// Reads the code at the start of bytes (length > 0) and returns the number of bytes it takes.
- (size_t)readCode:(uint32_t *)code bytes:(const uint8_t *)bytes length:(size_t)length;
- (NSString *)stringForCode:(uint32_t)code;
// The advance, ascent and descent are in text space units for a font size of 1.
- (CGFloat)widthForCode:(uint32_t)code;
- (CGFloat)ascent;
- (CGFloat)descent;

@end
