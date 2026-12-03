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

// QUIRK: +newWithDictionary: of nil or of an empty dictionary answers the shared empty instance, retained, and not a new
// object. Not documented. Evidence: black-box observation on macOS 26.7.3 and 10.14.4 (tier 2): the pointers returned by
// +emptyAttributeDictionary, +newWithDictionary:nil and +newWithDictionary:@{} (also an empty NSMutableDictionary) are
// identical. Test: tests/src/uifoundation_attribute_dictionary.m ("QUIRK" cases).
+ (id)emptyAttributeDictionary
{
    static NSAttributeDictionary *empty;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ empty = [[self alloc] initWithDictionary:@{}]; });
    return empty;
}

+ (id)newWithDictionary:(NSDictionary *)dictionary
{
    if ([dictionary count] == 0) {
        return [[self emptyAttributeDictionary] retain];
    }
    return [[self alloc] initWithDictionary:dictionary];
}

// QUIRK: +newWithKey:object: and -newWithKey:object: return a +1 retained NSAttributeDictionary with key set to object
// (or key removed when object is nil, collapsing to the shared empty instance when empty; key == nil returns the shared
// empty instance for +newWithKey:object: and retains self for -newWithKey:object:), matching +newWithDictionary:.
// Not documented. Evidence: runtime observation of stub call newWithKey:object: on NSAttributeDictionary during
// attributed-string mutation combined with sibling +newWithDictionary: ownership semantics (tier: inference; needs
// maintainer approval; runtime log did not distinguish class vs instance receiver, so both forms are provided).
// Test: tests/src/uifoundation_attribute_dictionary.m ("newWithKey:object:" cases).
+ (id)newWithKey:(id)key object:(id)object
{
    if (key == nil || object == nil) {
        return [[self emptyAttributeDictionary] retain];
    }
    return [[self alloc] initWithObjects:&object forKeys:&key count:1];
}

- (id)newWithKey:(id)key object:(id)object
{
    if (key == nil) {
        return [self retain];
    }
    if ([self count] == 0) {
        return [[self class] newWithKey:key object:object];
    }
    NSMutableDictionary *copy = _attributes ? [_attributes mutableCopy] : [self mutableCopy];
    id result = nil;
    @try {
        if (object != nil) {
            [copy setObject:object forKey:key];
        } else {
            [copy removeObjectForKey:key];
        }
        result = [[self class] newWithDictionary:copy];
    } @finally {
        [copy release];
    }
    return result;
}

// The NSDictionary primitive that -initWithDictionary:, +dictionaryWithObject:forKey: and keyed decoding all funnel into.
- (id)initWithObjects:(const id [])objects forKeys:(const id <NSCopying> [])keys count:(NSUInteger)count
{
    @try {
        _attributes = [[NSDictionary alloc] initWithObjects:objects forKeys:keys count:count];
    } @catch (id exc) {
        [self release];
        @throw;
    }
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
