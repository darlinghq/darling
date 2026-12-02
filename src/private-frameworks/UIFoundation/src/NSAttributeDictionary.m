/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/NSAttributeDictionary.h>
#import <darling-stub-forwarding.h>

@implementation NSAttributeDictionary

+ (id)emptyAttributeDictionary
{
    static NSAttributeDictionary *empty;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ empty = [self newWithDictionary:nil]; });
    return empty;
}

+ (id)newWithDictionary:(NSDictionary *)dictionary
{
    return [[self alloc] initWithDictionary:dictionary ?: @{}];
}

// The NSDictionary primitive that -initWithDictionary:, +dictionaryWithObject:forKey: and keyed decoding all funnel into.
- (id)initWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)count
{
    _attributes = [[NSDictionary alloc] initWithObjects:objects forKeys:keys count:count];
    return self;
}

- (NSUInteger)count { return [_attributes count]; }
- (id)objectForKey:(id)key { return [_attributes objectForKey:key]; }
- (NSEnumerator *)keyEnumerator { return [_attributes keyEnumerator]; }
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }

- (void)dealloc
{
    [_attributes release];
    [super dealloc];
}

// Selectors this class does not implement keep going through the stub forwarding, as before.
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
