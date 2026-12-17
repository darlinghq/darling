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

#import <ModelIO/MDLObjectContainer.h>
#import <ModelIO/MDLObject.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLObjectContainer {
    NSMutableArray<MDLObject *> *_objects;
}

- (instancetype)init
{
    if ((self = [super init]))
        _objects = [[NSMutableArray alloc] init];
    return self;
}

- (void)dealloc
{
    [_objects release];
    [super dealloc];
}

- (void)addObject:(MDLObject *)object
{
    [_objects addObject:object];
}

- (void)removeObject:(MDLObject *)object
{
    [_objects removeObject:object];
}

- (NSArray<MDLObject *> *)objects
{
    return _objects;
}

- (NSUInteger)count
{
    return _objects.count;
}

- (MDLObject *)objectAtIndexedSubscript:(NSUInteger)index
{
    return _objects[index];
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
    return [_objects countByEnumeratingWithState:state objects:buffer count:len];
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLObjectContainer

MDL_STUB_FORWARDING

@end

#endif
