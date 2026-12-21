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

#import <ModelIO/MDLMeshBufferDataAllocator.h>
#import <ModelIO/MDLMeshBufferData.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLMeshBufferDataAllocator

- (id<MDLMeshBufferZone>)newZone:(NSUInteger)capacity
{
    return [[MDLMeshBufferZoneDefault alloc] initWithCapacity:capacity allocator:self];
}

- (id<MDLMeshBufferZone>)newZoneForBuffersWithSize:(NSArray<NSNumber *> *)sizes andType:(NSArray<NSNumber *> *)types
{
    // The header returns a zone for any sizes. One too big to count has the largest capacity there is rather than a
    // wrapped-around small one.
    NSUInteger total = 0;
    for (NSNumber *size in sizes)
    {
        if (__builtin_add_overflow(total, size.unsignedIntegerValue, &total))
        {
            total = NSUIntegerMax;
            break;
        }
    }
    return [[MDLMeshBufferZoneDefault alloc] initWithCapacity:total allocator:self];
}

- (id<MDLMeshBuffer>)newBuffer:(NSUInteger)length type:(MDLMeshBufferType)type
{
    return [self newBufferFromZone:nil data:[NSMutableData dataWithLength:length] type:type];
}

- (id<MDLMeshBuffer>)newBufferWithData:(NSData *)data type:(MDLMeshBufferType)type
{
    return [self newBufferFromZone:nil data:data type:type];
}

- (id<MDLMeshBuffer>)newBufferFromZone:(id<MDLMeshBufferZone>)zone length:(NSUInteger)length type:(MDLMeshBufferType)type
{
    return [self newBufferFromZone:zone data:[NSMutableData dataWithLength:length] type:type];
}

// The buffers live in ordinary memory, so the zone only records how much was planned. A zone of another
// allocator is refused.
- (id<MDLMeshBuffer>)newBufferFromZone:(id<MDLMeshBufferZone>)zone data:(NSData *)data type:(MDLMeshBufferType)type
{
    if (zone != nil && zone.allocator != self)
        return nil;
    return [[MDLMeshBufferData alloc] initWithType:type data:data allocator:self zone:zone];
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLMeshBufferDataAllocator

MDL_STUB_FORWARDING

@end

#endif
