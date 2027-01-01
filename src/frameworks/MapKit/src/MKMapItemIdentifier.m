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

@synthesize identifierString = _identifierString;
// "I" and hexadecimal digits with capital letters.
- (instancetype)initWithIdentifierString:(NSString *)string
{
    NSCharacterSet *others = [[NSCharacterSet characterSetWithCharactersInString:@"0123456789ABCDEF"] invertedSet];
    if ([string length] < 2 || ![string hasPrefix:@"I"] || [string rangeOfCharacterFromSet:others options:0 range:NSMakeRange(1, [string length] - 1)].location != NSNotFound)
    {
        [self release];
        return nil;
    }
    if ((self = [super init]))
        _identifierString = [string copy];
    return self;
}

- (void)dealloc
{
    [_identifierString release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (BOOL)isEqual:(id)object
{
    return [object isKindOfClass:[MKMapItemIdentifier class]] && [((MKMapItemIdentifier *)object)->_identifierString isEqual:_identifierString];
}

- (NSUInteger)hash
{
    return [_identifierString hash];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_identifierString forKey:@"identifier"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    // Property-list values are not checked against the class given.
    id string = [coder decodeObjectOfClass:[NSString class] forKey:@"identifier"];
    return [self initWithIdentifierString:[string isKindOfClass:[NSString class]] ? string : nil];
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
