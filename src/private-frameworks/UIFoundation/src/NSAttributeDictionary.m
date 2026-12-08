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

#include <pthread.h>
#import <UIFoundation/NSAttributeDictionary.h>
#import <darling-stub-forwarding.h>

@implementation NSAttributeDictionary

// QUIRK: +newWithDictionary: of nil or of an empty dictionary answers the shared empty instance, retained, and not a new
// object. Not documented. Evidence: black-box observation on macOS 26.7.3 and 10.14.4 (tier 2): the pointers returned by
// +emptyAttributeDictionary, +newWithDictionary:nil and +newWithDictionary:@{} (also an empty NSMutableDictionary) are
// identical. Test: tests/src/uifoundation_attribute_dictionary.m ("QUIRK" cases).
static NSAttributeDictionary *emptyDictionary;

static void makeEmptyDictionary(void)
{
    emptyDictionary = [[NSAttributeDictionary alloc] initWithDictionary:[NSDictionary dictionary]];
}

+ (id)emptyAttributeDictionary
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, makeEmptyDictionary);
    return emptyDictionary;
}

+ (id)newWithDictionary:(NSDictionary *)dictionary
{
    if ([dictionary count] == 0) {
        return [[self emptyAttributeDictionary] retain];
    }
    return [[self alloc] initWithDictionary:dictionary];
}

// QUIRK: -newWithKey:object: answers a +1 retained NSAttributeDictionary holding the receiver's entries with key set to
// object, without changing the receiver. There is no class method of this name. Not documented. Evidence: black-box
// observation on macOS 26.7.3 and 10.14.4 (tier 2): the class has the instance method and no +newWithKey:object:; calling
// it on the shared empty instance gives a one-entry dictionary, on a populated one adds or replaces the key, and a
// non-NSCopying key raises NSInvalidArgumentException. The system class leaves a nil key and a nil object undefined (they
// are stored as garbage and as an empty value); here a nil key answers the receiver retained, and a nil object removes the
// key (an empty result is the shared empty instance, as for +newWithDictionary:), the conservative reading.
// Test: tests/src/uifoundation_attribute_dictionary.m ("newWithKey:object:" cases).
- (id)newWithKey:(id)key object:(id)object
{
    if (key == nil) {
        return [self retain];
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
