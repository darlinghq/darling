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

#import <CloudKit/CKContainerID.h>
#import "CKInternal.h"
#import <darling-stub-forwarding.h>

@implementation CKContainerID

@synthesize containerIdentifier = _containerIdentifier;
@synthesize environment = _environment;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithContainerIdentifier:(NSString *)containerIdentifier environment:(NSInteger)environment
{
    // GUESS: the exception; the initialiser has no public documentation.
    if (containerIdentifier == nil || containerIdentifier.length == 0)
        CKRaiseInvalid(@"CKException", @"containerIdentifier can not be nil or empty");
    if ((self = [super init])) {
        _containerIdentifier = [containerIdentifier copy];
        _environment = environment;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    return self;
}

- (BOOL)isEqual:(id)object
{
    if (self == object)
        return YES;
    if (![object isKindOfClass:[CKContainerID class]])
        return NO;
    CKContainerID *other = object;
    return [_containerIdentifier isEqualToString:other->_containerIdentifier]
        && _environment == other->_environment;
}

- (NSUInteger)hash
{
    return [_containerIdentifier hash] ^ (NSUInteger)_environment;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_containerIdentifier forKey:@"containerIdentifier"];
    [coder encodeInteger:_environment forKey:@"environment"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:@"containerIdentifier"];
    if (identifier == nil || identifier.length == 0)
        return nil;
    NSInteger environment = [coder decodeIntegerForKey:@"environment"];
    return [self initWithContainerIdentifier:identifier environment:environment];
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
