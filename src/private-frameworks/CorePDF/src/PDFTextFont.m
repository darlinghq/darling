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

#import "PDFTextFont.h"
#import "PDFTextCMap.h"
#import "PDFTextEncoding.h"
#import <Onyx2D/O2Font.h>
#import <Onyx2D/O2PDFArray.h>
#import <Onyx2D/O2PDFCharWidths.h>
#include <math.h>

// A limit against hostile files, tested in tests/src/pdfkit_text.m: the widths that the /W
// arrays of one page may set, shared lists and ranges counted each time.
static const size_t PDFTextMaxWidthWork = 1 << 20;

// What CGFontGetGlyphsForUnichars calls. A CGFont is an O2Font, and not every CoreGraphics in use
// exports the function.
@interface O2Font (PDFTextGlyphs)
- (void)getGlyphs:(O2Glyph *)glyphs forCodePoints:(uint16_t *)codes length:(NSInteger)length;
@end

// What O2PDFCharWidths will do with /W: a list sets each of its numbers, a range each CID in it.
// Stops above limit.
static size_t widthWork(CGPDFArrayRef widths, size_t limit)
{
    size_t work = 0;
    for (size_t i = 0; i < CGPDFArrayGetCount(widths) && work <= limit; ) {
        CGPDFInteger first, last;
        CGPDFArrayRef list;
        CGPDFReal width;
        if (!CGPDFArrayGetInteger(widths, i, &first))
            break;
        if (CGPDFArrayGetArray(widths, i + 1, &list)) {
            work += MAX(CGPDFArrayGetCount(list), 1);
            i += 2;
        } else if (CGPDFArrayGetInteger(widths, i + 1, &last) && CGPDFArrayGetNumber(widths, i + 2, &width)) {
            CGPDFInteger low = MAX(first, 0), high = MIN(last, 0xFFFF);
            work += high > low ? high - low + 1 : 1;
            i += 3;
        } else {
            break;
        }
    }
    return work;
}

static BOOL hasLoneSurrogate(NSString *text)
{
    for (NSUInteger i = 0; i < [text length]; i++) {
        unichar c = [text characterAtIndex:i];
        if (c < 0xD800 || c > 0xDFFF)
            continue;
        unichar next = i + 1 < [text length] ? [text characterAtIndex:i + 1] : 0;
        if (c > 0xDBFF || next < 0xDC00 || next > 0xDFFF)
            return YES;
        i++;
    }
    return NO;
}

@implementation PDFTextFont

- (void)_setSimpleWidths:(CGPDFDictionaryRef)dictionary
              descriptor:(CGPDFDictionaryRef)descriptor
                baseFont:(const char *)baseFont
                   scale:(CGFloat)scale
{
    CGPDFReal missing = 0;
    BOOL hasMissing = descriptor != NULL && CGPDFDictionaryGetNumber(descriptor, "MissingWidth", &missing);
    CGPDFArrayRef widths = NULL;
    CGPDFInteger first = 0;
    if (CGPDFDictionaryGetArray(dictionary, "Widths", &widths)) {
        CGPDFDictionaryGetInteger(dictionary, "FirstChar", &first);
        for (int code = 0; code < 256; code++) {
            CGPDFReal width;
            if (first < 0 || first > code || !CGPDFArrayGetNumber(widths, code - first, &width))
                width = missing;
            _widths[code] = width * scale;
        }
        return;
    }

    // Without /Widths (the 14 standard fonts) the advances are those of the system font.
    NSString *name = [NSString stringWithUTF8String:baseFont];
    CGFontRef font = name != nil ? CGFontCreateWithFontName((CFStringRef)name) : NULL;
    UniChar characters[256];
    CGGlyph glyphs[256] = { 0 };
    for (int code = 0; code < 256; code++) {
        NSString *text = [self stringForCode:code];
        characters[code] = [text length] == 1 && [text characterAtIndex:0] != 0xFFFD ? [text characterAtIndex:0] : 0;
    }
    [(O2Font *)font getGlyphs:glyphs forCodePoints:characters length:256];
    int unitsPerEm = font != NULL ? CGFontGetUnitsPerEm(font) : 0;
    for (int code = 0; code < 256; code++) {
        int advance = 0;
        if (glyphs[code] != 0 && unitsPerEm > 0 && CGFontGetGlyphAdvances(font, &glyphs[code], 1, &advance))
            _widths[code] = (CGFloat)advance / unitsPerEm;
        else
            _widths[code] = (hasMissing ? missing : 500) / 1000;
    }
    CGFontRelease(font);
}

- (void)_setMetrics:(CGPDFDictionaryRef)descriptor
{
    CGPDFReal ascent = 0, descent = 0;
    if (descriptor != NULL) {
        CGPDFDictionaryGetNumber(descriptor, "Ascent", &ascent);
        CGPDFDictionaryGetNumber(descriptor, "Descent", &descent);
    }
    if (!isfinite(ascent) || !isfinite(descent) || (ascent == 0 && descent == 0))
        return;
    _ascent = ascent / 1000;
    // Some files write the descent as a positive number.
    _descent = -fabs(descent) / 1000;
}

- (instancetype)initWithDictionary:(CGPDFDictionaryRef)dictionary shared:(PDFTextShared *)shared
{
    if (!(self = [super init]))
        return nil;
    _ascent = 0.75;
    _descent = -0.25;
    _defaultWidth = 0.5;
    for (int code = 0; code < 256; code++)
        _widths[code] = _defaultWidth;

    const char *subtype = NULL;
    if (dictionary == NULL || !CGPDFDictionaryGetName(dictionary, "Subtype", &subtype))
        return self;
    CGPDFStreamRef toUnicode = NULL;
    if (CGPDFDictionaryGetStream(dictionary, "ToUnicode", &toUnicode)) {
        NSValue *key = [NSValue valueWithPointer:CGPDFStreamGetDictionary(toUnicode)];
        _toUnicode = [[shared->cMaps objectForKey:key] retain];
        if (_toUnicode == nil) {
            _toUnicode = [[PDFTextCMap alloc] initWithStream:toUnicode];
            [shared->cMaps setObject:_toUnicode forKey:key];
        }
    }

    CGPDFDictionaryRef descriptor = NULL;
    if (strcmp(subtype, "Type0") == 0) {
        _composite = YES;
        const char *encoding = NULL;
        _identity = CGPDFDictionaryGetName(dictionary, "Encoding", &encoding) &&
            (strcmp(encoding, "Identity-H") == 0 || strcmp(encoding, "Identity-V") == 0);
        CGPDFArrayRef descendants = NULL, widths = NULL;
        CGPDFDictionaryRef cidFont = NULL;
        CGPDFReal width = 1000;
        if (CGPDFDictionaryGetArray(dictionary, "DescendantFonts", &descendants) &&
                CGPDFArrayGetDictionary(descendants, 0, &cidFont)) {
            CGPDFDictionaryGetNumber(cidFont, "DW", &width);
            CGPDFDictionaryGetArray(cidFont, "W", &widths);
            CGPDFDictionaryGetDictionary(cidFont, "FontDescriptor", &descriptor);
        }
        if (widths != NULL) {
            shared->widthWork += widthWork(widths, PDFTextMaxWidthWork - MIN(shared->widthWork, PDFTextMaxWidthWork));
            if (shared->widthWork > PDFTextMaxWidthWork)
                widths = NULL;
        }
        _defaultWidth = width / 1000;
        _cidWidths = [[O2PDFCharWidths alloc] initWithCIDWidths:(O2PDFArray *)widths defaultWidth:width];
    } else {
        const char *baseFont = "";
        CGPDFDictionaryGetName(dictionary, "BaseFont", &baseFont);
        // A subset has a tag of six capitals before its name (9.6.4).
        if (strspn(baseFont, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") == 6 && baseFont[6] == '+')
            baseFont += 7;
        CGPDFDictionaryGetDictionary(dictionary, "FontDescriptor", &descriptor);
        // The glyph space of a Type3 font is its own (9.6.5).
        CGPDFReal scale = 0.001;
        CGPDFArrayRef matrix = NULL;
        if (strcmp(subtype, "Type3") == 0 && CGPDFDictionaryGetArray(dictionary, "FontMatrix", &matrix))
            CGPDFArrayGetNumber(matrix, 0, &scale);
        PDFTextCopyEncoding(dictionary, baseFont, _encoding);
        [self _setSimpleWidths:dictionary descriptor:descriptor baseFont:baseFont scale:scale];
    }
    [self _setMetrics:descriptor];
    return self;
}

- (void)dealloc
{
    for (int code = 0; code < 256; code++)
        [_encoding[code] release];
    [_cidWidths release];
    [_toUnicode release];
    [super dealloc];
}

- (size_t)readCode:(uint32_t *)code bytes:(const uint8_t *)bytes length:(size_t)length
{
    size_t taken = 1;
    if (_composite) {
        taken = _identity ? 0 : [_toUnicode codeLengthForBytes:bytes length:length];
        if (taken == 0)
            taken = 2;
    }
    taken = MIN(taken, length);
    *code = PDFTextCodeOfBytes(bytes, taken);
    return taken;
}

- (NSString *)stringForCode:(uint32_t)code
{
    NSString *text = [_toUnicode stringForCode:code];
    if (text == nil && !_composite && code < 256)
        text = _encoding[code];
    return text == nil || hasLoneSurrogate(text) ? @"\uFFFD" : text;
}

- (CGFloat)widthForCode:(uint32_t)code
{
    if (!_composite)
        return code < 256 ? _widths[code] : _defaultWidth;
    // With another CMap than Identity the CID is not known: the code stands for it.
    if (_cidWidths == nil || code > 0xFFFF)
        return _defaultWidth;
    uint8_t bytes[2] = { code >> 8, code & 0xFF };
    O2Size advance = { 0, 0 };
    O2PDFCharWidthsGetAdvances(_cidWidths, &advance, bytes, 2);
    return advance.width;
}

- (CGFloat)ascent
{
    return _ascent;
}

- (CGFloat)descent
{
    return _descent;
}

@end
