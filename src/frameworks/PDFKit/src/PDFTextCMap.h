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

// The big-endian value of a character code of up to 4 bytes.
static inline uint32_t PDFTextCodeOfBytes(const uint8_t *bytes, size_t length)
{
    uint32_t code = 0;
    for (size_t i = 0; i < length && i < 4; i++)
        code = code << 8 | bytes[i];
    return code;
}

// A ToUnicode CMap of a font (ISO 32000-1 9.10.3). A broken one holds what was read before the error.
@interface PDFTextCMap : NSObject
{
@private
    NSMutableDictionary *_characters;
    NSMutableData *_ranges;
    NSMutableArray *_rangeTargets;
    NSMutableData *_codeSpaces;
}

- (instancetype)initWithStream:(CGPDFStreamRef)stream;
// nil for a code the CMap does not map.
- (NSString *)stringForCode:(uint32_t)code;
// The length of the code at the start of bytes by the codespace ranges, or 0 if none matches.
- (size_t)codeLengthForBytes:(const uint8_t *)bytes length:(size_t)length;

@end
