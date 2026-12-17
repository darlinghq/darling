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

#import "GKInternal.h"

static NSString *const kGKEntityComponentsKey = @"_components";

@implementation GKEntity

+ (instancetype)entity
{
    return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _componentsByClass = [[NSMutableDictionary alloc] init];
    }
    return self;
}

- (void)dealloc
{
    NSArray *components = [_componentsByClass allValues];
    for (GKComponent *component in components) {
        [component _gkSetEntity:nil];
    }
    [_componentsByClass release];
    _componentsByClass = nil;
    [super dealloc];
}

- (void)updateWithDeltaTime:(NSTimeInterval)seconds
{
    NSArray *components = [self components];
    for (GKComponent *component in components) {
        [component updateWithDeltaTime:seconds];
    }
}

- (NSArray<GKComponent *> *)components
{
    return [_componentsByClass allValues];
}

- (void)addComponent:(GKComponent *)component
{
    if (component == nil) {
        return;
    }

    NSValue *key = [NSValue valueWithPointer:(const void *)[component class]];
    GKComponent *existing = [_componentsByClass objectForKey:key];
    if (existing == component) {
        return;
    }

    GKEntity *previousEntity = [component entity];
    if (previousEntity != nil && previousEntity != self) {
        [previousEntity removeComponentForClass:[component class]];
    }

    if (existing != nil) {
        [[existing retain] autorelease];
        [existing willRemoveFromEntity];
        [existing _gkSetEntity:nil];
        [_componentsByClass removeObjectForKey:key];
    }

    [_componentsByClass setObject:component forKey:key];
    [component _gkSetEntity:self];
    [component didAddToEntity];
}

- (void)removeComponentForClass:(Class)componentClass
{
    if (componentClass == Nil) {
        return;
    }

    // Remove by exact class so removing a base class does not drop unrelated subclasses.
    NSValue *key = [NSValue valueWithPointer:(const void *)componentClass];
    GKComponent *existing = [_componentsByClass objectForKey:key];
    if (existing == nil) {
        return;
    }

    [[existing retain] autorelease];
    [existing willRemoveFromEntity];
    [existing _gkSetEntity:nil];
    [_componentsByClass removeObjectForKey:key];
}

- (GKComponent *)componentForClass:(Class)componentClass
{
    if (componentClass == Nil) {
        return nil;
    }

    NSValue *key = [NSValue valueWithPointer:(const void *)componentClass];
    GKComponent *component = [_componentsByClass objectForKey:key];
    if (component == nil) {
        for (GKComponent *candidate in [_componentsByClass allValues]) {
            if ([candidate isKindOfClass:componentClass]) {
                component = candidate;
                break;
            }
        }
    }
    return [[component retain] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    GKEntity *copy = [[[self class] allocWithZone:zone] init];
    if (copy == nil) {
        return nil;
    }

    NSArray *components = [_componentsByClass allValues];
    for (GKComponent *component in components) {
        GKComponent *componentCopy = [component copyWithZone:zone];
        if (componentCopy != nil) {
            [copy addComponent:componentCopy];
            [componentCopy release];
        }
    }
    return copy;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    NSArray *components = [self components];
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:components forKey:kGKEntityComponentsKey];
    } else {
        [coder encodeObject:components];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [self init];
    if (self == nil) {
        return nil;
    }

    id decoded = nil;
    if ([coder allowsKeyedCoding]) {
        NSSet *allowed = [NSSet setWithObjects:[NSArray class], [GKComponent class], nil];
        decoded = [coder decodeObjectOfClasses:allowed forKey:kGKEntityComponentsKey];
    } else {
        decoded = [coder decodeObject];
    }

    if ([coder error] != nil || (decoded != nil && ![decoded isKindOfClass:[NSArray class]])) {
        [self release];
        return nil;
    }

    for (id item in (NSArray *)decoded) {
        if (![item isKindOfClass:[GKComponent class]]) {
            [self release];
            return nil;
        }
        GKComponent *component = (GKComponent *)item;
        NSValue *key = [NSValue valueWithPointer:(const void *)[component class]];
        [_componentsByClass setObject:component forKey:key];
        [component _gkSetEntity:self];
    }

    return self;
}

@end
