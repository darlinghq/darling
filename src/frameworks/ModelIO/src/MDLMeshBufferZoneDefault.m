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

#import <ModelIO/MDLMeshBufferAllocator.h>
#import <ModelIO/MDLMeshBufferZoneDefault.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLMeshBufferZoneDefault {
    NSUInteger _capacity;
    id<MDLMeshBufferAllocator> _allocator;
}

- (instancetype)initWithCapacity:(NSUInteger)capacity allocator:(id)allocator
{
    if ((self = [super init]))
    {
        _capacity = capacity;
        _allocator = [allocator retain];
    }
    return self;
}

- (void)dealloc
{
    [_allocator release];
    [super dealloc];
}

- (NSUInteger)capacity
{
    return _capacity;
}

- (id<MDLMeshBufferAllocator>)allocator
{
    return _allocator;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLMeshBufferZoneDefault

MDL_STUB_FORWARDING

@end

#endif
