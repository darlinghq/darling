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

#import "PDFTextEncoding.h"
#import <Onyx2D/O2Font.h>

// StandardEncoding (ISO 32000-1 annex D) where it is not ASCII.
static const struct { uint8_t code; unichar character; } standardEncoding[] = {
    {0x27, 0x2019}, {0x60, 0x2018}, {0xA1, 0x00A1}, {0xA2, 0x00A2}, {0xA3, 0x00A3}, {0xA4, 0x2044},
    {0xA5, 0x00A5}, {0xA6, 0x0192}, {0xA7, 0x00A7}, {0xA8, 0x00A4}, {0xA9, 0x0027}, {0xAA, 0x201C},
    {0xAB, 0x00AB}, {0xAC, 0x2039}, {0xAD, 0x203A}, {0xAE, 0xFB01}, {0xAF, 0xFB02}, {0xB1, 0x2013},
    {0xB2, 0x2020}, {0xB3, 0x2021}, {0xB4, 0x00B7}, {0xB6, 0x00B6}, {0xB7, 0x2022}, {0xB8, 0x201A},
    {0xB9, 0x201E}, {0xBA, 0x201D}, {0xBB, 0x00BB}, {0xBC, 0x2026}, {0xBD, 0x2030}, {0xBF, 0x00BF},
    {0xC1, 0x0060}, {0xC2, 0x00B4}, {0xC3, 0x02C6}, {0xC4, 0x02DC}, {0xC5, 0x00AF}, {0xC6, 0x02D8},
    {0xC7, 0x02D9}, {0xC8, 0x00A8}, {0xCA, 0x02DA}, {0xCB, 0x00B8}, {0xCD, 0x02DD}, {0xCE, 0x02DB},
    {0xCF, 0x02C7}, {0xD0, 0x2014}, {0xE1, 0x00C6}, {0xE3, 0x00AA}, {0xE8, 0x0141}, {0xE9, 0x00D8},
    {0xEA, 0x0152}, {0xEB, 0x00BA}, {0xF1, 0x00E6}, {0xF5, 0x0131}, {0xF8, 0x0142}, {0xF9, 0x00F8},
    {0xFA, 0x0153}, {0xFB, 0x00DF},
};

static BOOL hexValue(NSString *digits, uint32_t *value)
{
    *value = 0;
    for (NSUInteger i = 0; i < [digits length]; i++) {
        unichar c = [digits characterAtIndex:i];
        if (c >= '0' && c <= '9')
            *value = *value * 16 + c - '0';
        else if (c >= 'A' && c <= 'F')
            *value = *value * 16 + c - 'A' + 10;
        else
            return NO;
    }
    return YES;
}

// The text of a glyph name, with the uniXXXX, uXXXXXX, suffix and ligature forms of the Adobe
// Glyph List specification; nil for an unknown name.
static NSString *stringOfGlyphName(const char *bytes)
{
    // Each part of an unknown name searches the whole table, and logs.
    if (strlen(bytes) > 127)
        return nil;
    NSString *name = [NSString stringWithUTF8String:bytes];
    NSRange dot = [name rangeOfString:@"."];
    if (dot.location != NSNotFound)
        name = [name substringToIndex:dot.location];
    if ([name length] == 0)
        return nil;
    NSMutableString *result = [NSMutableString string];
    for (NSString *part in [name componentsSeparatedByString:@"_"]) {
        NSUInteger length = [part length];
        uint32_t value = 0;
        if (length >= 7 && (length - 3) % 4 == 0 && [part hasPrefix:@"uni"] &&
                hexValue([part substringFromIndex:3], &value)) {
            for (NSUInteger i = 3; i < length; i += 4) {
                hexValue([part substringWithRange:NSMakeRange(i, 4)], &value);
                unichar unit = value;
                [result appendString:[NSString stringWithCharacters:&unit length:1]];
            }
        } else if (length >= 5 && length <= 7 && [part hasPrefix:@"u"] &&
                hexValue([part substringFromIndex:1], &value) && value <= 0x10FFFF) {
            unichar units[2] = { value, 0 };
            if (value > 0xFFFF) {
                units[0] = 0xD800 + ((value - 0x10000) >> 10);
                units[1] = 0xDC00 + ((value - 0x10000) & 0x3FF);
            }
            [result appendString:[NSString stringWithCharacters:units length:value > 0xFFFF ? 2 : 1]];
        } else {
            unichar unit = O2FontUnicodeForGlyphName((CFStringRef)part);
            if (unit == 0)
                return nil;
            [result appendString:[NSString stringWithCharacters:&unit length:1]];
        }
    }
    return result;
}

void PDFTextCopyEncoding(CGPDFDictionaryRef dictionary, const char *baseFont, NSString **encoding)
{
    const char *base = NULL;
    CGPDFDictionaryRef entries = NULL;
    CGPDFArrayRef differences = NULL;
    if (!CGPDFDictionaryGetName(dictionary, "Encoding", &base) &&
            CGPDFDictionaryGetDictionary(dictionary, "Encoding", &entries)) {
        CGPDFDictionaryGetName(entries, "BaseEncoding", &base);
        CGPDFDictionaryGetArray(entries, "Differences", &differences);
    }
    // These two have their own built-in encodings, which are not Latin text.
    BOOL symbols = base == NULL && (strcmp(baseFont, "Symbol") == 0 || strcmp(baseFont, "ZapfDingbats") == 0);
    BOOL winAnsi = base != NULL && strcmp(base, "WinAnsiEncoding") == 0;
    BOOL macRoman = base != NULL && strcmp(base, "MacRomanEncoding") == 0;
    BOOL macExpert = base != NULL && strcmp(base, "MacExpertEncoding") == 0;

    for (unsigned code = 32; code < 256 && !symbols && !macExpert; code++) {
        if (winAnsi || macRoman) {
            uint8_t byte = code;
            NSString *text = (NSString *)CFStringCreateWithBytes(NULL, &byte, 1,
                winAnsi ? kCFStringEncodingWindowsLatin1 : kCFStringEncodingMacRoman, false);
            encoding[code] = text;
        } else if (code < 127) {
            unichar unit = code;
            encoding[code] = [[NSString alloc] initWithCharacters:&unit length:1];
        }
    }
    if (winAnsi) {
        // Annex D: every unused code of WinAnsiEncoding above 040 is a bullet.
        static const uint8_t unused[] = { 0x7F, 0x81, 0x8D, 0x8F, 0x90, 0x9D };
        for (size_t i = 0; i < sizeof(unused); i++) {
            [encoding[unused[i]] release];
            encoding[unused[i]] = @"\u2022";
        }
    } else if (macRoman) {
        // MacRomanEncoding keeps the currency sign where Mac OS Roman has the euro.
        [encoding[0xDB] release];
        encoding[0xDB] = @"\u00A4";
    } else if (!symbols && !macExpert) {
        for (size_t i = 0; i < sizeof(standardEncoding) / sizeof(standardEncoding[0]); i++) {
            unsigned code = standardEncoding[i].code;
            [encoding[code] release];
            encoding[code] = [[NSString alloc] initWithCharacters:&standardEncoding[i].character length:1];
        }
    }

    const char *names[256] = { NULL };
    CGPDFInteger code = 0;
    for (size_t i = 0; differences != NULL && i < CGPDFArrayGetCount(differences); i++) {
        const char *name;
        if (CGPDFArrayGetInteger(differences, i, &code))
            continue;
        if (CGPDFArrayGetName(differences, i, &name) && code >= 0 && code < 256)
            names[code++] = name;
    }
    for (unsigned i = 0; i < 256; i++) {
        if (names[i] != NULL) {
            [encoding[i] release];
            encoding[i] = [stringOfGlyphName(names[i]) copy];
        }
    }
}
