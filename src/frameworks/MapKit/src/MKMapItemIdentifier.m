/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <MapKit/MKMapItemIdentifier.h>
#import <darling-stub-forwarding.h>

// Observed on macOS 26.7.3. Test: tests/src/mapkit_map_items.m
@implementation MKMapItemIdentifier
// "I" and hexadecimal digits.
- (instancetype)initWithIdentifierString:(NSString *)string
{
    unsigned long long value = 0;
    NSScanner *scanner = [string hasPrefix:@"I"] ? [NSScanner scannerWithString:[string substringFromIndex:1]] : nil;
    [scanner setCharactersToBeSkipped:nil];
    if (![scanner scanHexLongLong:&value] || ![scanner isAtEnd])
    {
        [self release];
        return nil;
    }
    if ((self = [super init]))
        _value = value;
    return self;
}

- (NSString *)identifierString
{
    return [NSString stringWithFormat:@"I%llX", _value];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (BOOL)isEqual:(id)object
{
    return [object isKindOfClass:[MKMapItemIdentifier class]] && ((MKMapItemIdentifier *)object)->_value == _value;
}

- (NSUInteger)hash
{
    return (NSUInteger)_value;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:self.identifierString forKey:@"identifier"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self initWithIdentifierString:[coder decodeObjectOfClass:[NSString class] forKey:@"identifier"]];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
