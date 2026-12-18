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
#import <ModelIO/MDLObjectContainer.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLObject {
    NSString *_name;
    id<MDLObjectContainerComponent> _children;
    MDLObject *_parent;
}

- (instancetype)init
{
    if ((self = [super init]))
    {
        _name = [@"" copy];
        _children = [[MDLObjectContainer alloc] init];
    }
    return self;
}

- (void)dealloc
{
    // The children do not keep their parent alive, so they must forget it
    for (MDLObject *child in _children)
    {
        if (child->_parent == self)
            child->_parent = nil;
    }
    [_name release];
    [_children release];
    [super dealloc];
}

- (NSString *)name
{
    return _name;
}

- (void)setName:(NSString *)name
{
    if (_name != name)
    {
        [_name release];
        _name = [name copy];
    }
}

- (id<MDLObjectContainerComponent>)children
{
    return _children;
}

// Self or an ancestor as a child would make the parent chain loop, and the container would retain its owner.
- (BOOL)isSelfOrDescendantOf:(MDLObject *)object
{
    for (MDLObject *node = self; node != nil; node = node->_parent)
    {
        if (node == object)
            return YES;
    }
    return NO;
}

// The container is kept as it is, so that a container the caller installed is the one addChild: adds to. Self and
// ancestors would loop the parent chain and make the container retain its owner, so they are removed from the
// container. The accepted children leave their previous parents, except where that parent shares this container.
- (void)setChildren:(id<MDLObjectContainerComponent>)children
{
    if (children == _children)
        return;
    NSMutableArray<MDLObject *> *accepted = [NSMutableArray array];
    NSMutableArray<MDLObject *> *refused = [NSMutableArray array];
    for (MDLObject *child in children)
        [([self isSelfOrDescendantOf:child] ? refused : accepted) addObject:child];
    for (MDLObject *old in _children)
    {
        if (old->_parent == self)
            old->_parent = nil;
    }
    for (MDLObject *child in refused)
    {
        [children removeObject:child];
        if (child->_parent != nil && child->_parent->_children == children)
            child->_parent = nil;
    }
    for (MDLObject *child in accepted)
    {
        MDLObject *oldParent = child->_parent;
        if (oldParent != nil && oldParent != self && oldParent->_children != children)
            [oldParent->_children removeObject:child];
        child->_parent = self;
    }
    id<MDLObjectContainerComponent> newChildren = children != nil ? [children retain] : [[MDLObjectContainer alloc] init];
    [_children release];
    _children = newChildren;
}

- (MDLObject *)parent
{
    return _parent;
}

- (void)setParent:(MDLObject *)parent
{
    _parent = parent;
}

// The child moves here from its previous parent.
- (void)addChild:(MDLObject *)child
{
    if (child == nil || [self isSelfOrDescendantOf:child] || [[_children objects] containsObject:child])
        return;
    // Leaving the old container may drop the only retain of the child
    [[child retain] autorelease];
    MDLObject *oldParent = child->_parent;
    if (oldParent != nil)
        [oldParent->_children removeObject:child];
    [_children addObject:child];
    child->_parent = self;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLObject

MDL_STUB_FORWARDING

@end

#endif
