/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <Accessibility/AXCustomContent.h>

static NSString *const kAXCustomContentAttributedLabelKey = @"attributedLabel";
static NSString *const kAXCustomContentAttributedValueKey = @"attributedValue";
static NSString *const kAXCustomContentLabelFallbackKey = @"label";
static NSString *const kAXCustomContentValueFallbackKey = @"value";
static NSString *const kAXCustomContentImportanceKey = @"importance";

static NSAttributedString *AXAttributedCopyOrEmpty(NSAttributedString *text)
{
    if (text != nil) {
        return [[NSAttributedString alloc] initWithAttributedString:text];
    }
    return [[NSAttributedString alloc] initWithString:@""];
}

static NSAttributedString *AXNormalizeDecodedAttributedText(id object)
{
    if ([object isKindOfClass:[NSAttributedString class]]) {
        return (NSAttributedString *)object;
    }
    if ([object isKindOfClass:[NSString class]]) {
        return [[[NSAttributedString alloc] initWithString:(NSString *)object] autorelease];
    }
    return nil;
}

@implementation AXCustomContent

- (instancetype)_initWithAttributedLabel:(NSAttributedString *)attributedLabel
                         attributedValue:(NSAttributedString *)attributedValue
                              importance:(AXCustomContentImportance)importance
{
    self = [super init];
    if (self != nil) {
        _attributedLabel = AXAttributedCopyOrEmpty(attributedLabel);
        NSString *rawLabel = [_attributedLabel string];
        _label = rawLabel != nil ? [rawLabel copy] : [[NSString alloc] init];

        _attributedValue = AXAttributedCopyOrEmpty(attributedValue);
        NSString *rawValue = [_attributedValue string];
        _value = rawValue != nil ? [rawValue copy] : [[NSString alloc] init];

        _importance = importance;
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithAttributedLabel:nil
                          attributedValue:nil
                               importance:AXCustomContentImportanceDefault];
}

+ (instancetype)new
{
    return [[self alloc] _initWithAttributedLabel:nil
                                  attributedValue:nil
                                       importance:AXCustomContentImportanceDefault];
}

+ (instancetype)customContentWithLabel:(NSString *)label value:(NSString *)value
{
    NSString *safeLabel = label != nil ? [label copy] : [[NSString alloc] init];
    NSString *safeValue = value != nil ? [value copy] : [[NSString alloc] init];
    NSAttributedString *attrLabel = [[NSAttributedString alloc] initWithString:safeLabel];
    NSAttributedString *attrValue = [[NSAttributedString alloc] initWithString:safeValue];
    [safeLabel release];
    [safeValue release];

    AXCustomContent *content = [[[self alloc] _initWithAttributedLabel:attrLabel
                                                         attributedValue:attrValue
                                                              importance:AXCustomContentImportanceDefault] autorelease];
    [attrLabel release];
    [attrValue release];
    return content;
}

+ (instancetype)customContentWithAttributedLabel:(NSAttributedString *)label
                                 attributedValue:(NSAttributedString *)value
{
    return [[[self alloc] _initWithAttributedLabel:label
                                     attributedValue:value
                                          importance:AXCustomContentImportanceDefault] autorelease];
}

- (void)dealloc
{
    [_label release];
    [_attributedLabel release];
    [_value release];
    [_attributedValue release];
    [super dealloc];
}

- (NSString *)label
{
    return [[_label copy] autorelease];
}

- (NSAttributedString *)attributedLabel
{
    return [[_attributedLabel retain] autorelease];
}

- (NSString *)value
{
    return [[_value copy] autorelease];
}

- (NSAttributedString *)attributedValue
{
    return [[_attributedValue retain] autorelease];
}

- (AXCustomContentImportance)importance
{
    return _importance;
}

- (void)setImportance:(AXCustomContentImportance)importance
{
    _importance = importance;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] _initWithAttributedLabel:_attributedLabel
                                                       attributedValue:_attributedValue
                                                            importance:_importance];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_attributedLabel forKey:kAXCustomContentAttributedLabelKey];
        [coder encodeObject:_attributedValue forKey:kAXCustomContentAttributedValueKey];
        [coder encodeInteger:(NSInteger)_importance forKey:kAXCustomContentImportanceKey];
    } else {
        [coder encodeObject:_attributedLabel];
        [coder encodeObject:_attributedValue];
        NSInteger importance = (NSInteger)_importance;
        [coder encodeValueOfObjCType:@encode(NSInteger) at:&importance];
    }
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    id rawLabel = nil;
    id rawValue = nil;
    NSInteger rawImportance = AXCustomContentImportanceDefault;

    if ([coder allowsKeyedCoding]) {
        NSSet *allowedClasses = [NSSet setWithObjects:[NSAttributedString class], [NSString class], nil];
        rawLabel = [coder decodeObjectOfClasses:allowedClasses forKey:kAXCustomContentAttributedLabelKey];
        if (rawLabel == nil && [coder error] == nil && ![coder containsValueForKey:kAXCustomContentAttributedLabelKey]) {
            rawLabel = [coder decodeObjectOfClasses:allowedClasses forKey:kAXCustomContentLabelFallbackKey];
        }
        if ([coder error] != nil) {
            [self release];
            return nil;
        }
        rawValue = [coder decodeObjectOfClasses:allowedClasses forKey:kAXCustomContentAttributedValueKey];
        if (rawValue == nil && [coder error] == nil && ![coder containsValueForKey:kAXCustomContentAttributedValueKey]) {
            rawValue = [coder decodeObjectOfClasses:allowedClasses forKey:kAXCustomContentValueFallbackKey];
        }
        if ([coder error] != nil) {
            [self release];
            return nil;
        }
        rawImportance = [coder decodeIntegerForKey:kAXCustomContentImportanceKey];
    } else {
        rawLabel = [coder decodeObject];
        rawValue = [coder decodeObject];
        [coder decodeValueOfObjCType:@encode(NSInteger) at:&rawImportance];
    }

    NSAttributedString *decodedLabel = AXNormalizeDecodedAttributedText(rawLabel);
    NSAttributedString *decodedValue = AXNormalizeDecodedAttributedText(rawValue);
    if (decodedLabel == nil || decodedValue == nil) {
        [self release];
        return nil;
    }

    AXCustomContentImportance importance = AXCustomContentImportanceDefault;
    if (rawImportance == (NSInteger)AXCustomContentImportanceHigh) {
        importance = AXCustomContentImportanceHigh;
    }

    return [self _initWithAttributedLabel:decodedLabel
                          attributedValue:decodedValue
                               importance:importance];
}

- (BOOL)isEqual:(id)object
{
    if (self == object) {
        return YES;
    }
    if (![object isKindOfClass:[AXCustomContent class]]) {
        return NO;
    }
    AXCustomContent *other = (AXCustomContent *)object;
    return _importance == other->_importance
        && [_attributedLabel isEqualToAttributedString:other->_attributedLabel]
        && [_attributedValue isEqualToAttributedString:other->_attributedValue];
}

- (NSUInteger)hash
{
    NSUInteger h = [_attributedLabel hash];
    h = h * 31u + [_attributedValue hash];
    h = h * 31u + (NSUInteger)_importance;
    return h;
}

- (NSString *)description
{
    return [NSString stringWithFormat:@"<%@: %p; label = \"%@\"; value = \"%@\"; importance = %lu>",
        NSStringFromClass([self class]),
        (void *)self,
        _label,
        _value,
        (unsigned long)_importance];
}

@end
