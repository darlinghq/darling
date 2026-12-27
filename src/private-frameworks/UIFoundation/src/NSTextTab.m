/* Copyright (c) 2006-2007 Christopher J. W. Lloyd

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

// Original - Christopher Lloyd <cjwl@objc.net>
#import <Foundation/NSKeyedArchiver.h>

#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSTextTab.h>

NSTextTabOptionKey NSTabColumnTerminatorsAttributeName =
        @"NSTabColumnTerminatorsAttributeName";

@implementation NSTextTab
#if __OBJC2__
{
    _NSTEXTTAB_IVARS
}
#endif

+ (BOOL) supportsSecureCoding {
    return YES;
}

+ (NSCharacterSet *) columnTerminatorsForLocale: (NSLocale *) locale {
    if (locale == nil)
        locale = [NSLocale systemLocale];
    NSString *separator = [locale objectForKey: NSLocaleDecimalSeparator];
    // QUIRK: the single-character locale separator archives in the observed compact range form. Evidence: a
    // public-API archive from macOS 26.7.3 (tier 2). Test: uifoundation_paragraph_style_coding.
    if ([separator length] == 1)
        return [NSCharacterSet characterSetWithRange: NSMakeRange([separator characterAtIndex: 0], 1)];
    return [NSCharacterSet characterSetWithCharactersInString: separator];
}

- (instancetype) initWithTextAlignment: (NSTextAlignment) alignment
                              location: (CGFloat) location
                               options: (NSDictionary *) options
{
    if ((self = [super init])) {
        _alignment = alignment;
        _location = location;
        _options = options ? [options copy] : [[NSDictionary alloc] init];
    }
    return self;
}

// Apple documents NSDecimalTabStopType as right alignment with the current
// locale's column terminators.
- (instancetype) initWithType: (NSTextTabType) type location: (CGFloat) location {
    NSTextAlignment alignment = NSTextAlignmentLeft;
    NSDictionary *options = nil;

    switch (type) {
    case NSLeftTabStopType:
        alignment = NSTextAlignmentLeft;
        break;
    case NSRightTabStopType:
        alignment = NSTextAlignmentRight;
        break;
    case NSCenterTabStopType:
        alignment = NSTextAlignmentCenter;
        break;
    case NSDecimalTabStopType:
        alignment = NSTextAlignmentRight;
        options = [NSDictionary dictionaryWithObject: [NSTextTab columnTerminatorsForLocale: [NSLocale currentLocale]]
                                              forKey: NSTabColumnTerminatorsAttributeName];
        break;
    }
    return [self initWithTextAlignment: alignment location: location options: options];
}

- (id) initWithCoder: (NSCoder *) aDecoder {
    if ([aDecoder allowsKeyedCoding]) {
        BOOL macNames = [aDecoder containsValueForKey: @"NSLocation"] ||
                        [aDecoder containsValueForKey: @"NSType"] ||
                        [aDecoder containsValueForKey: @"NSTextAlignment"] ||
                        [aDecoder containsValueForKey: @"NSTabOptions"];
        NSTextTabType type;
        NSTextAlignment alignment;
        CGFloat location;
        NSDictionary *options;
        NSSet *classes = [NSSet setWithObjects: [NSDictionary class], [NSMutableDictionary class],
                                                [NSArray class], [NSMutableArray class], [NSSet class],
                                                [NSMutableSet class], [NSString class], [NSMutableString class],
                                                [NSCharacterSet class], [NSMutableCharacterSet class],
                                                [NSNumber class], [NSData class], nil];
        if (macNames) {
            // QUIRK: keyed tabs use these optional NS-prefixed fields; a decimal tab writes natural alignment in
            // addition to its type. Evidence: public-API archives from macOS 26.7.3 (tier 2).
            // Test: uifoundation_paragraph_style_coding.
            type = [aDecoder decodeIntForKey: @"NSType"];
            location = [aDecoder decodeDoubleForKey: @"NSLocation"];
            alignment = type == NSRightTabStopType || type == NSDecimalTabStopType ? NSTextAlignmentRight :
                        type == NSCenterTabStopType ? NSTextAlignmentCenter : NSTextAlignmentLeft;
            if ([aDecoder containsValueForKey: @"NSTextAlignment"]) {
                NSTextAlignment archived = [aDecoder decodeIntegerForKey: @"NSTextAlignment"];
                if (!(type == NSDecimalTabStopType && archived == NSTextAlignmentNatural))
                    alignment = archived;
            }
            options = [aDecoder decodeObjectOfClasses: classes forKey: @"NSTabOptions"];
            if (options == nil && [aDecoder containsValueForKey: @"Options"])
                options = [aDecoder decodeObjectOfClasses: classes forKey: @"Options"];
            if (options != nil && ![options isKindOfClass: [NSDictionary class]])
                [NSException raise: NSInvalidArgumentException format: @"invalid NSTextTab options"];
            if (options != nil)
                return [self initWithTextAlignment: alignment location: location options: options];
            return [self initWithType: type location: location];
        }

        // Earlier Darling releases wrote these names. Keep reading them so their documents remain usable.
        location = [aDecoder decodeFloatForKey: @"Location"];
        type = [aDecoder decodeIntForKey: @"Type"];
        alignment = type == NSRightTabStopType || type == NSDecimalTabStopType ? NSTextAlignmentRight :
                    type == NSCenterTabStopType ? NSTextAlignmentCenter : NSTextAlignmentLeft;
        if ([aDecoder containsValueForKey: @"Alignment"])
            alignment = [aDecoder decodeIntegerForKey: @"Alignment"];
        options = [aDecoder decodeObjectOfClasses: classes forKey: @"Options"];
        if (options != nil && ![options isKindOfClass: [NSDictionary class]])
            [NSException raise: NSInvalidArgumentException format: @"invalid NSTextTab options"];
        if (options != nil)
            return [self initWithTextAlignment: alignment location: location options: options];
        return [self initWithType: type location: location];
    }
    // QUIRK: NSArchiver (typedstream) layout of a tab stop: the tab type as a
    // char and the location as a float. Not documented.
    // Evidence: archive written by NSArchiver on macOS 27 (tier 2, MC13.7,
    // fixture texttab.typedstream).
    // Test: test_quirk_typedstream_text_tab in tests/appkit-typedstream-text.m
    unsigned char type;
    float location;
    [aDecoder decodeValuesOfObjCTypes: "Cf", &type, &location];
    return [self initWithType: type location: location];
}

- (void) encodeWithCoder: (NSCoder *) aCoder {
    if (![aCoder allowsKeyedCoding])
        [NSException raise: NSInvalidArgumentException
                    format: @"-[%@ %s]: only keyed archiving is supported", [self class], sel_getName(_cmd)];
    NSDictionary *decimalOptions = [NSDictionary
            dictionaryWithObject: [NSTextTab columnTerminatorsForLocale: [NSLocale currentLocale]]
                         forKey: NSTabColumnTerminatorsAttributeName];
    BOOL deprecatedDecimal = _alignment == NSTextAlignmentRight && [_options isEqual: decimalOptions];
    NSTextTabType type;
    if (deprecatedDecimal)
        type = NSDecimalTabStopType;
    else if (_alignment == NSTextAlignmentRight)
        type = NSRightTabStopType;
    else if (_alignment == NSTextAlignmentCenter)
        type = NSCenterTabStopType;
    else
        type = NSLeftTabStopType;
    NSTextAlignment expected = type == NSRightTabStopType || type == NSDecimalTabStopType ? NSTextAlignmentRight :
                               type == NSCenterTabStopType ? NSTextAlignmentCenter : NSTextAlignmentLeft;
    BOOL alignmentForm = [_options count] != 0 || _alignment != expected;
    [aCoder encodeDouble: _location forKey: @"NSLocation"];
    if (type != NSLeftTabStopType)
        [aCoder encodeInt: type forKey: @"NSType"];
    // QUIRK: the modern initializer always writes alignment and options, while the deprecated initializer normally
    // writes only type and location. Without extra instance state, nonempty options or an alignment not implied by
    // type select the modern form. Evidence: public-API archives from macOS 26.7.3 (tier 2).
    // Test: uifoundation_paragraph_style_coding.
    if (alignmentForm) {
        [aCoder encodeInteger: deprecatedDecimal ? NSTextAlignmentNatural : _alignment forKey: @"NSTextAlignment"];
        [aCoder encodeObject: _options forKey: @"NSTabOptions"];
    }
}

- (void) dealloc {
    [_options release];
    [super dealloc];
}

- copyWithZone: (NSZone *) zone {
    return [self retain];
}

- (NSTextAlignment) alignment {
    return _alignment;
}

- (NSDictionary *) options {
    return _options;
}

- (NSTextTabType) tabStopType {
    switch (_alignment) {
    case NSTextAlignmentRight:
        return [_options objectForKey: NSTabColumnTerminatorsAttributeName] ? NSDecimalTabStopType
                                                                            : NSRightTabStopType;
    case NSTextAlignmentCenter:
        return NSCenterTabStopType;
    case NSTextAlignmentNatural:
        return [[NSParagraphStyle defaultParagraphStyle] baseWritingDirection] ==
                               NSWritingDirectionRightToLeft
                       ? NSRightTabStopType
                       : NSLeftTabStopType;
    default:
        return NSLeftTabStopType;
    }
}

- (CGFloat) location {
    return _location;
}

- (NSUInteger) hash {
    return (NSUInteger) (NSInteger) _location ^ (NSUInteger) _alignment;
}

- (BOOL) isEqual: (id) object {
    if (self == object) {
        return YES;
    }
    if (![object isKindOfClass: [NSTextTab class]]) {
        return NO;
    }
    NSTextTab *other = (NSTextTab *) object;
    return _location == other->_location && _alignment == other->_alignment &&
           [_options isEqual: other->_options];
}

- (NSComparisonResult) compare: (NSTextTab *) other {
    if (other == self)
        return NSOrderedSame;
    if (other == nil || ![other isKindOfClass: [NSTextTab class]])
        return NSOrderedAscending;
    if (_location < other->_location)
        return NSOrderedAscending;
    else if (_location > other->_location)
        return NSOrderedDescending;
    else
        return NSOrderedSame;
}

@end
