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

static NSString *const kGKSKNodeKey = @"_node";

@implementation GKSKNodeComponent

+ (instancetype)componentWithNode:(SKNode *)node
{
    return [[[self alloc] initWithNode:node] autorelease];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _node = nil;
    }
    return self;
}

- (instancetype)initWithNode:(SKNode *)node
{
    self = [super init];
    if (self != nil) {
        _node = [node retain];
    }
    return self;
}

- (void)_gkSetEntity:(GKEntity *)entity
{
    GKEntity *oldEntity = [self entity];
    if (entity == nil && oldEntity != nil && _node != nil &&
        [_node respondsToSelector:@selector(setEntity:)] &&
        (![_node respondsToSelector:@selector(entity)] || [(id<GKNodeEntityBridge>)_node entity] == oldEntity)) {
        [(id<GKNodeEntityBridge>)_node setEntity:nil];
    }
    [super _gkSetEntity:entity];
    if (entity != nil && _node != nil && [_node respondsToSelector:@selector(setEntity:)]) {
        [(id<GKNodeEntityBridge>)_node setEntity:entity];
    }
}

- (void)dealloc
{
    GKEntity *currentEntity = [self entity];
    if (currentEntity != nil && _node != nil && [_node respondsToSelector:@selector(setEntity:)] &&
        (![_node respondsToSelector:@selector(entity)] || [(id<GKNodeEntityBridge>)_node entity] == currentEntity)) {
        [(id<GKNodeEntityBridge>)_node setEntity:nil];
    }
    [_node release];
    _node = nil;
    [super dealloc];
}

- (SKNode *)node
{
    return [[_node retain] autorelease];
}

- (void)setNode:(SKNode *)node
{
    if (_node != node) {
        GKEntity *currentEntity = [self entity];
        if (currentEntity != nil && _node != nil && [_node respondsToSelector:@selector(setEntity:)] &&
            (![_node respondsToSelector:@selector(entity)] || [(id<GKNodeEntityBridge>)_node entity] == currentEntity)) {
            [(id<GKNodeEntityBridge>)_node setEntity:nil];
        }
        [_node release];
        _node = [node retain];
        if (_node != nil && currentEntity != nil && [_node respondsToSelector:@selector(setEntity:)]) {
            [(id<GKNodeEntityBridge>)_node setEntity:currentEntity];
        }
    }
}

- (void)didAddToEntity
{
    [super didAddToEntity];
    if (_node != nil && [_node respondsToSelector:@selector(setEntity:)]) {
        [(id<GKNodeEntityBridge>)_node setEntity:self.entity];
    }
}

- (void)willRemoveFromEntity
{
    GKEntity *currentEntity = [self entity];
    if (currentEntity != nil && _node != nil && [_node respondsToSelector:@selector(setEntity:)] &&
        (![_node respondsToSelector:@selector(entity)] || [(id<GKNodeEntityBridge>)_node entity] == currentEntity)) {
        [(id<GKNodeEntityBridge>)_node setEntity:nil];
    }
    [super willRemoveFromEntity];
}

- (void)agentWillUpdate:(GKAgent *)agent
{
    (void)agent;
}

- (void)agentDidUpdate:(GKAgent *)agent
{
    (void)agent;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithNode:_node];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        if (_node != nil) {
            [coder encodeObject:_node forKey:kGKSKNodeKey];
        }
    } else {
        [coder encodeObject:_node];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self == nil) {
        return nil;
    }

    if ([coder allowsKeyedCoding]) {
        id decoded = nil;
        if ([coder requiresSecureCoding]) {
            Class skNodeClass = NSClassFromString(@"SKNode");
            NSSet *allowed = [NSSet setWithObject:(skNodeClass != Nil ? skNodeClass : [NSObject class])];
            decoded = [coder decodeObjectOfClasses:allowed forKey:kGKSKNodeKey];
        } else {
            decoded = [coder decodeObjectForKey:kGKSKNodeKey];
        }
        if ([coder error] != nil) {
            [self release];
            return nil;
        }
        _node = [decoded retain];
    } else {
        _node = [[coder decodeObject] retain];
    }
    return self;
}

@end
