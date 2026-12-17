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
#import <ModelIO/MDLMeshBufferZoneDefault.h>
#import "_MDLInternal.h"

@implementation MDLMeshBufferDataAllocator

- (id<MDLMeshBufferZone>)newZone:(NSUInteger)capacity
{
    return [[MDLMeshBufferZoneDefault alloc] initWithCapacity:capacity allocator:self];
}

- (id<MDLMeshBufferZone>)newZoneForBuffersWithSize:(NSArray<NSNumber *> *)sizes
                                              andType:(NSArray<NSNumber *> *)types
{
    if (types != nil && sizes.count != types.count) {
        return nil;
    }
    NSUInteger totalSize = 0;
    for (NSNumber *sizeNum in sizes) {
        if (__builtin_add_overflow(totalSize, [sizeNum unsignedIntegerValue], &totalSize)) {
            return nil;
        }
    }
    return [self newZone:totalSize];
}

- (id<MDLMeshBuffer>)newBuffer:(NSUInteger)length type:(MDLMeshBufferType)type
{
    return [[MDLMeshBufferData alloc] initWithType:type length:length allocator:self zone:nil];
}

- (id<MDLMeshBuffer>)newBufferWithData:(NSData *)data type:(MDLMeshBufferType)type
{
    return [[MDLMeshBufferData alloc] initWithType:type data:data allocator:self zone:nil];
}

- (id<MDLMeshBuffer>)newBufferFromZone:(id<MDLMeshBufferZone>)zone
                                length:(NSUInteger)length
                                  type:(MDLMeshBufferType)type
{
    if (zone != nil && zone.allocator != self) {
        return nil;
    }
    return [[MDLMeshBufferData alloc] initWithType:type length:length allocator:self zone:zone];
}

- (id<MDLMeshBuffer>)newBufferFromZone:(id<MDLMeshBufferZone>)zone
                                  data:(NSData *)data
                                  type:(MDLMeshBufferType)type
{
    if (zone != nil && zone.allocator != self) {
        return nil;
    }
    return [[MDLMeshBufferData alloc] initWithType:type data:data allocator:self zone:zone];
}

@end
