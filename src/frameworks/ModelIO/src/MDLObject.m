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

- (void)setChildren:(id<MDLObjectContainerComponent>)children
{
    if (children == _children)
        return;
    for (MDLObject *old in _children)
    {
        if (old->_parent == self)
            old->_parent = nil;
    }
    // The caller's container may be shared, so when a child is refused the object keeps a private container of
    // the others instead of editing the caller's.
    NSMutableArray<MDLObject *> *accepted = [NSMutableArray array];
    BOOL refused = NO;
    for (MDLObject *child in children)
    {
        if ([self isSelfOrDescendantOf:child])
            refused = YES;
        else
            [accepted addObject:child];
    }
    id<MDLObjectContainerComponent> newChildren;
    if (children != nil && !refused)
    {
        newChildren = [children retain];
    }
    else
    {
        newChildren = [[MDLObjectContainer alloc] init];
        for (MDLObject *child in accepted)
            [newChildren addObject:child];
    }
    [_children release];
    _children = newChildren;
    for (MDLObject *child in accepted)
        child->_parent = self;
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
