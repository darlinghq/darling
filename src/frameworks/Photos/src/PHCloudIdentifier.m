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

#import <Photos/PHCloudIdentifier.h>
#import <darling-stub-forwarding.h>

@implementation PHCloudIdentifier

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// QUIRK: the value is "::", which -initWithStringValue: does not accept, so this object does not decode.
// Undocumented; black-box observation (tier 2), macOS 26.7.3, tests/src/photosui_project.m.
+ (PHCloudIdentifier *)notFoundIdentifier
{
    static PHCloudIdentifier *notFound;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        notFound = [[PHCloudIdentifier alloc] init];
        notFound->_stringValue = @"::";
    });
    return notFound;
}

// QUIRK: the string needs at least two parts separated by colons, the first two not empty; without them there is no
// identifier. A string of exactly two parts gets an empty third one.
// Undocumented; black-box observation (tier 2), macOS 26.7.3, tests/src/photosui_project.m.
- (instancetype)initWithStringValue:(NSString *)stringValue
{
    NSArray<NSString *> *parts = [stringValue componentsSeparatedByString: @":"];
    if ([parts count] < 2 || [[parts objectAtIndex: 0] length] == 0 || [[parts objectAtIndex: 1] length] == 0) {
        [self release];
        return nil;
    }
    if ((self = [super init]))
        _stringValue = [parts count] == 2 ? [[stringValue stringByAppendingString: @":"] retain] : [stringValue copy];
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self initWithStringValue: [coder decodeObjectOfClass: [NSString class] forKey: @"stringValue"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject: _stringValue forKey: @"stringValue"];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)dealloc
{
    [_stringValue release];
    [super dealloc];
}

- (NSString *)stringValue
{
    return _stringValue;
}

- (BOOL)isEqual:(id)object
{
    return object == self || ([object isKindOfClass: [PHCloudIdentifier class]]
        && [[object stringValue] isEqual: _stringValue]);
}

- (NSUInteger)hash
{
    return [_stringValue hash];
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
