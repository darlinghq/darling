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
#import <objc/runtime.h>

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
    // The runtime must forget the weak slot before its memory is freed
    objc_storeWeak((id *)&_parent, nil);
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

// The container the caller gives is the one addChild: adds to, and nil leaves the object without one.
// Children keep the parent they were last given; they are not removed from another parent's container.
- (void)setChildren:(id<MDLObjectContainerComponent>)children
{
    if (_children == children)
        return;
    for (MDLObject *old in _children)
    {
        if (old->_parent == self)
            objc_storeWeak((id *)&old->_parent, nil);
    }
    [children retain];
    [_children release];
    _children = children;
    for (MDLObject *child in _children)
        objc_storeWeak((id *)&child->_parent, self);
}

- (MDLObject *)parent
{
    return objc_loadWeak((id *)&_parent);
}

- (void)setParent:(MDLObject *)parent
{
    objc_storeWeak((id *)&_parent, parent);
}

- (void)addChild:(MDLObject *)child
{
    if (child == nil)
        return;
    [_children addObject:child];
    objc_storeWeak((id *)&child->_parent, self);
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLObject

MDL_STUB_FORWARDING

@end

#endif
