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

- (void)addChild:(MDLObject *)child
{
    if (child == nil) {
        return;
    }
    child.parent = self;
    if (_children != nil) {
        [_children addObject:child];
    }
}

@end
