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

#import <ModelIO/MDLObject.h>

// Default ordered child container, created lazily by -addChild:.
@interface _MDLObjectChildList : NSObject <MDLObjectContainerComponent> {
@private
    NSMutableArray *_items;
}
@end

@implementation _MDLObjectChildList

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _items = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_items release];
    [super dealloc];
}

- (void)addObject:(MDLObject *)object
{
    [_items addObject:object];
}

- (void)removeObject:(MDLObject *)object
{
    [_items removeObjectIdenticalTo:object];
}

- (NSArray<MDLObject *> *)objects
{
    return [NSArray arrayWithArray:_items];
}

- (NSUInteger)count
{
    return [_items count];
}

- (MDLObject *)objectAtIndexedSubscript:(NSUInteger)index
{
    return [_items objectAtIndex:index];
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state
                                  objects:(id *)buffer
                                    count:(NSUInteger)len
{
    return [_items countByEnumeratingWithState:state objects:buffer count:len];
}

@end

@implementation MDLObject

@synthesize name = _name;
@synthesize children = _children;
@synthesize parent = _parent;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _name = [@"" copy];
        _children = nil;
        _parent = nil;
    }
    return self;
}

- (void)dealloc
{
    // Children may outlive this object; do not leave them with a dangling parent.
    for (MDLObject *child in [_children objects]) {
        if (child.parent == self) {
            child.parent = nil;
        }
    }
    [_name release];
    [_children release];
    [super dealloc];
}

- (void)setName:(NSString *)name
{
    NSString *copied = name ? [name copy] : [@"" copy];
    [_name release];
    _name = copied;
}

- (void)setChildren:(id<MDLObjectContainerComponent>)children
{
    if (children == _children) {
        return;
    }
    for (MDLObject *old in [_children objects]) {
        if (old.parent == self) {
            old.parent = nil;
        }
    }
    // Self or an ancestor as a child would make the parent chain loop, and the container would
    // retain it, as -addChild: refuses. The caller's container may be shared, so when any child
    // is refused keep a private container of the others instead of editing theirs.
    NSMutableArray<MDLObject *> *accepted = [NSMutableArray array];
    BOOL refused = NO;
    for (MDLObject *child in [children objects]) {
        BOOL cycle = NO;
        for (MDLObject *ancestor = self; ancestor != nil; ancestor = ancestor.parent) {
            if (ancestor == child) {
                cycle = YES;
                break;
            }
        }
        if (cycle) {
            refused = YES;
        } else {
            [accepted addObject:child];
        }
    }
    id<MDLObjectContainerComponent> newChildren;
    if (refused) {
        _MDLObjectChildList *list = [[_MDLObjectChildList alloc] init];
        for (MDLObject *child in accepted) {
            [list addObject:child];
        }
        newChildren = list;
    } else {
        newChildren = [children retain];
    }
    [_children release];
    _children = newChildren;
    for (MDLObject *child in accepted) {
        child.parent = self;
    }
}

- (void)addChild:(MDLObject *)child
{
    if (child == nil) {
        return;
    }
    // Reject self and any ancestor: adding one would create a cycle.
    for (MDLObject *ancestor = self; ancestor != nil; ancestor = ancestor.parent) {
        if (ancestor == child) {
            return;
        }
    }
    // Removing the child from a container may drop its only retain. Retain only after the
    // cycle check: a rejected child (self or an ancestor) must not get a pending autorelease,
    // which would keep it alive past its owner's release.
    [[child retain] autorelease];
    if (_children == nil) {
        _children = [[_MDLObjectChildList alloc] init];
    }
    MDLObject *oldParent = child.parent;
    if (oldParent != nil && oldParent != self) {
        [oldParent.children removeObject:child];
    }
    [_children removeObject:child];
    [_children addObject:child];
    child.parent = self;
}

@end
