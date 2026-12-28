/* Copyright (c) 2007 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */
#include <pthread.h>
#import <Foundation/NSRaise.h>
#import <AppKit/NSTextList.h>
#import "UIFoundation-ExtraIvars.h"
#import <Foundation/NSDictionary.h>
#import <Foundation/NSString.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSCoder.h>
#import <dispatch/dispatch.h>
#include "darling-ustring.h"

NSString *const NSTextListMarkerDecimal = @"{decimal}";
NSString *const NSTextListMarkerDisc = @"{disc}";
NSString *const NSTextListMarkerHyphen = @"{hyphen}";
// The strings below follow the "{keyword}" form of the three above (which
// were printed on macOS), with the keywords the marker format documentation
// names; they are inferred, not printed on macOS.
NSString *const NSTextListMarkerBox = @"{box}";
NSString *const NSTextListMarkerCheck = @"{check}";
NSString *const NSTextListMarkerCircle = @"{circle}";
NSString *const NSTextListMarkerDiamond = @"{diamond}";
NSString *const NSTextListMarkerSquare = @"{square}";
NSString *const NSTextListMarkerLowercaseHexadecimal = @"{lower-hexadecimal}";
NSString *const NSTextListMarkerUppercaseHexadecimal = @"{upper-hexadecimal}";
NSString *const NSTextListMarkerOctal = @"{octal}";
NSString *const NSTextListMarkerLowercaseAlpha = @"{lower-alpha}";
NSString *const NSTextListMarkerUppercaseAlpha = @"{upper-alpha}";
NSString *const NSTextListMarkerLowercaseLatin = @"{lower-latin}";
NSString *const NSTextListMarkerUppercaseLatin = @"{upper-latin}";
NSString *const NSTextListMarkerLowercaseRoman = @"{lower-roman}";
NSString *const NSTextListMarkerUppercaseRoman = @"{upper-roman}";

// Item numbers in letters, as in CSS's lower-alpha counter style: a ... z,
// aa ... az, ba ...
static NSString *alphabeticMarker(NSInteger number, unichar first) {
    unichar letters[16];
    int count = 0;
    while (number > 0 && count < 16) {
        number--;
        letters[15 - count++] = first + number % 26;
        number /= 26;
    }
    return [NSString stringWithCharacters:letters + 16 - count length:count];
}

// Item numbers in roman numerals, as in CSS's lower-roman counter style.
static NSString *romanMarker(int number, BOOL uppercase) {
    static const int values[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    static const char *const lower[] = {"m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i"};
    static const char *const upper[] = {"M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"};
    NSMutableString *result = [NSMutableString string];
    for (int i = 0; i < 13; i++) {
        while (number >= values[i]) {
            [result appendFormat:@"%s", uppercase ? upper[i] : lower[i]];
            number -= values[i];
        }
    }
    return result;
}

// The marker the keyword of a marker format gives for an item number, or nil
// for a keyword that is not one of the documented ones. Letters and roman
// numerals cover the numbers they can write (from 1, and up to 3999 for
// roman numerals); other numbers are written in decimal, as CSS falls back.
// The bullet characters are not documented and are inferred: the usual
// Unicode characters for each shape.
static NSDictionary *bullets;

static void makeBullets(void) {
    bullets = [[NSDictionary alloc] initWithObjectsAndKeys:
            DARLING_USTR("\u25AB"), @"box",
            DARLING_USTR("\u2713"), @"check",
            DARLING_USTR("\u25E6"), @"circle",
            DARLING_USTR("\u25C6"), @"diamond",
            DARLING_USTR("\u2022"), @"disc",
            DARLING_USTR("\u2043"), @"hyphen",
            DARLING_USTR("\u25AA"), @"square",
            nil];
}

static NSString *markerForKeyword(NSString *keyword, NSInteger number) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, makeBullets);
    NSString *bullet = [bullets objectForKey: keyword];
    if (bullet)
        return bullet;
    if ([keyword isEqualToString:@"decimal"])
        return [NSString stringWithFormat:@"%ld", (long) number];
    if ([keyword isEqualToString:@"octal"])
        return number >= 0 ? [NSString stringWithFormat:@"%lo", (unsigned long) number] : [NSString stringWithFormat:@"%ld", (long) number];
    if ([keyword isEqualToString:@"lower-hexadecimal"])
        return number >= 0 ? [NSString stringWithFormat:@"%lx", (unsigned long) number] : [NSString stringWithFormat:@"%ld", (long) number];
    if ([keyword isEqualToString:@"upper-hexadecimal"])
        return number >= 0 ? [NSString stringWithFormat:@"%lX", (unsigned long) number] : [NSString stringWithFormat:@"%ld", (long) number];

    BOOL lowerLetters = [keyword isEqualToString:@"lower-alpha"] || [keyword isEqualToString:@"lower-latin"];
    BOOL upperLetters = [keyword isEqualToString:@"upper-alpha"] || [keyword isEqualToString:@"upper-latin"];
    if (lowerLetters || upperLetters)
        return number >= 1 ? alphabeticMarker(number, lowerLetters ? 'a' : 'A') : [NSString stringWithFormat:@"%ld", (long) number];

    BOOL lowerRoman = [keyword isEqualToString:@"lower-roman"];
    if (lowerRoman || [keyword isEqualToString:@"upper-roman"])
        return number >= 1 && number <= 3999 ? romanMarker((int) number, !lowerRoman) : [NSString stringWithFormat:@"%ld", (long) number];
    return nil;
}

@implementation NSTextList

+ (BOOL) supportsSecureCoding {
    return YES;
}

- initWithMarkerFormat: (NSString *) format options: (NSUInteger) options {
    _markerFormat = [format copy];
    _options = (unsigned) options;
    UIF_EXTRA_NSTextList(self)->_startingItemNumber = 1;
    return self;
}

- (void) dealloc {
    [_markerFormat release];
    [super dealloc];
}

- (NSString *) markerFormat {
    return _markerFormat;
}

- (NSUInteger) listOptions {
    return _options;
}

- (NSInteger) startingItemNumber {
    return UIF_EXTRA_NSTextList(self)->_startingItemNumber;
}

- (void) setStartingItemNumber: (NSInteger) number {
    UIF_EXTRA_NSTextList(self)->_startingItemNumber = number;
}

// The marker format with each "{keyword}" in it replaced by the item's
// marker; the rest of the format is kept as it is, as is a keyword that is
// not a marker one.
- (NSString *) markerForItemNumber: (NSInteger) index {
    NSString *format = _markerFormat ?: @"";
    NSMutableString *result = [NSMutableString string];
    NSUInteger position = 0, length = [format length];
    while (position < length) {
        NSRange open = [format rangeOfString:@"{" options:0 range:NSMakeRange(position, length - position)];
        if (open.location == NSNotFound)
            break;
        NSRange close = [format rangeOfString:@"}" options:0 range:NSMakeRange(open.location, length - open.location)];
        if (close.location == NSNotFound)
            break;
        NSString *keyword = [format substringWithRange:NSMakeRange(open.location + 1, close.location - open.location - 1)];
        NSString *marker = markerForKeyword(keyword, index);
        [result appendString:[format substringWithRange:NSMakeRange(position, open.location - position)]];
        [result appendString:marker ?: [format substringWithRange:NSMakeRange(open.location, close.location + 1 - open.location)]];
        position = close.location + 1;
    }
    [result appendString:[format substringFromIndex:position]];
    return result;
}

+ (BOOL) includesTextListMarkers {
    return NO;
}

- initWithMarkerFormat: (NSString *) format options: (NSUInteger) options startingItemNumber: (NSInteger) number {
    self = [self initWithMarkerFormat: format options: options];
    if (self != nil)
        [self setStartingItemNumber: number];
    return self;
}

// A list is ordered when its marker format numbers the items.
- (BOOL) isOrdered {
    for (NSString *keyword in [NSArray arrayWithObjects: @"{decimal}", @"{octal}", @"-hexadecimal}", @"-alpha}",
                                       @"-latin}", @"-roman}", nil]) {
        if ([_markerFormat rangeOfString: keyword].location != NSNotFound)
            return YES;
    }
    return NO;
}

- initWithCoder: (NSCoder *) coder {
    NSSet *classes = [NSSet setWithObjects: [NSString class], [NSMutableString class], nil];
    return [self initWithMarkerFormat: [coder decodeObjectOfClasses: classes forKey: @"NSMarkerFormat"]
                              options: (NSUInteger) [coder decodeIntegerForKey: @"NSOptions"]
                   startingItemNumber: [coder containsValueForKey: @"NSStart"]
                                               ? [coder decodeIntegerForKey: @"NSStart"]
                                               : ([coder containsValueForKey: @"NSStartingItemNumber"]
                                                          ? [coder decodeIntegerForKey: @"NSStartingItemNumber"] : 1)];
}

- (void) encodeWithCoder: (NSCoder *) coder {
    // QUIRK: keyed lists include a nil marker attachment, omit zero options, and store a nondefault starting number
    // as NSStart. Evidence: public-API archives from macOS 26.7.3 (tier 2).
    // Test: uifoundation_paragraph_style_coding.
    [coder encodeObject: _markerFormat forKey: @"NSMarkerFormat"];
    [coder encodeObject: nil forKey: @"NSMarkerTextAttachment"];
    if (_options != 0)
        [coder encodeInteger: _options forKey: @"NSOptions"];
    if ([self startingItemNumber] != 1)
        [coder encodeInteger: [self startingItemNumber] forKey: @"NSStart"];
}

- (id) copyWithZone: (NSZone *) zone {
    return [[[self class] allocWithZone: zone] initWithMarkerFormat: _markerFormat options: _options
                                                 startingItemNumber: [self startingItemNumber]];
}

@end
