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

#import <CoreSpotlight/CSPerson.h>
#import "CSSearchQueryInternal.h"

@implementation CSPerson

@synthesize displayName = _displayName;
@synthesize handles = _handles;
@synthesize handleIdentifier = _handleIdentifier;
@synthesize contactIdentifier = _contactIdentifier;

+ (BOOL)supportsSecureCoding { return YES; }

// GUESS: -init is not documented; it gives an empty person.
- (instancetype)init
{
    return [self initWithDisplayName:nil handles:@[] handleIdentifier:@""];
}

- (instancetype)initWithDisplayName:(NSString *)displayName
                            handles:(NSArray<NSString *> *)handles
                   handleIdentifier:(NSString *)handleIdentifier
{
    if ((self = [super init])) {
        _displayName = [displayName copy];
        // GUESS: nil for a nonnull argument becomes an empty value.
        _handles = handles != nil ? [[NSArray alloc] initWithArray:handles copyItems:YES] : [[NSArray alloc] init];
        _handleIdentifier = handleIdentifier != nil ? [handleIdentifier copy] : @"";
    }
    return self;
}

- (void)dealloc
{
    [_displayName release];
    [_handles release];
    [_handleIdentifier release];
    [_contactIdentifier release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    CSPerson *copy = [[[self class] allocWithZone:zone] initWithDisplayName:_displayName
                                                                    handles:_handles
                                                           handleIdentifier:_handleIdentifier];
    [copy setContactIdentifier:[self contactIdentifier]];
    return copy;
}

// GUESS: the archive keys are not documented.
- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [coder encodeObject:_displayName forKey:@"displayName"];
    [coder encodeObject:_handles forKey:@"handles"];
    [coder encodeObject:_handleIdentifier forKey:@"handleIdentifier"];
    [coder encodeObject:[self contactIdentifier] forKey:@"contactIdentifier"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSSet *stringArray = [NSSet setWithObjects:[NSArray class], [NSString class], nil];
    NSString *name = [coder decodeObjectOfClass:[NSString class] forKey:@"displayName"];
    NSArray *handles = [coder decodeObjectOfClasses:stringArray forKey:@"handles"];
    NSString *handleIdentifier = [coder decodeObjectOfClass:[NSString class] forKey:@"handleIdentifier"];
    NSString *contact = [coder decodeObjectOfClass:[NSString class] forKey:@"contactIdentifier"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) ||
        !CSIsStringArray(handles) || ![handleIdentifier isKindOfClass:[NSString class]] ||
        (name != nil && ![name isKindOfClass:[NSString class]]) ||
        (contact != nil && ![contact isKindOfClass:[NSString class]])) {
        [self release];
        return nil;
    }
    if ((self = [self initWithDisplayName:name handles:handles handleIdentifier:handleIdentifier])) {
        [self setContactIdentifier:contact];
    }
    return self;
}

@end
