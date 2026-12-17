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

#import <ModelIO/MDLSubmesh.h>
#import <ModelIO/MDLMeshBufferDataAllocator.h>
#include <stdint.h>
#include <string.h>

static NSUInteger indexElementBytes(MDLIndexBitDepth bitDepth)
{
    switch (bitDepth) {
        case MDLIndexBitDepthUInt8:
            return 1;
        case MDLIndexBitDepthUInt16:
            return 2;
        case MDLIndexBitDepthUInt32:
            return 4;
        default:
            return 0;
    }
}

@implementation MDLSubmesh

@synthesize indexBuffer = _indexBuffer;
@synthesize indexCount = _indexCount;
@synthesize indexType = _indexType;
@synthesize geometryType = _geometryType;
@synthesize material = _material;
@synthesize topology = _topology;
@synthesize name = _name;

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(MDLMaterial *)material
{
    return [self initWithName:name
                  indexBuffer:indexBuffer
                   indexCount:indexCount
                    indexType:indexType
                 geometryType:geometryType
                     material:material
                     topology:nil];
}

- (instancetype)initWithIndexBuffer:(id<MDLMeshBuffer>)indexBuffer
                         indexCount:(NSUInteger)indexCount
                          indexType:(MDLIndexBitDepth)indexType
                       geometryType:(MDLGeometryType)geometryType
                           material:(MDLMaterial *)material
{
    return [self initWithName:@""
                  indexBuffer:indexBuffer
                   indexCount:indexCount
                    indexType:indexType
                 geometryType:geometryType
                     material:material
                     topology:nil];
}

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(MDLMaterial *)material
                    topology:(MDLSubmeshTopology *)topology
{
    self = [super init];
    if (self != nil) {
        _name = name ? [name copy] : [@"" copy];
        _indexBuffer = [indexBuffer retain];
        _indexCount = indexCount;
        _indexType = indexType;
        _geometryType = geometryType;
        _material = [material retain];
        _topology = [topology retain];
    }
    return self;
}

- (instancetype)initWithMDLSubmesh:(MDLSubmesh *)submesh
                         indexType:(MDLIndexBitDepth)indexType
                      geometryType:(MDLGeometryType)geometryType
{
    // Only the index type can change. Re-topologising (for example triangles
    // to lines or points) is not supported and returns nil.
    if (submesh == nil || submesh.geometryType != geometryType) {
        [self release];
        return nil;
    }
    id<MDLMeshBuffer> converted = [submesh indexBufferAsIndexType:indexType];
    if (converted == nil && submesh.indexCount > 0) {
        [self release];
        return nil;
    }
    return [self initWithName:submesh.name
                  indexBuffer:converted
                   indexCount:submesh.indexCount
                    indexType:indexType
                 geometryType:geometryType
                     material:submesh.material
                     topology:submesh.topology];
}

- (void)dealloc
{
    [_indexBuffer release];
    [_material release];
    [_topology release];
    [_name release];
    [super dealloc];
}

- (void)setName:(NSString *)name
{
    NSString *copied = name ? [name copy] : [@"" copy];
    [_name release];
    _name = copied;
}

- (id<MDLMeshBuffer>)indexBufferAsIndexType:(MDLIndexBitDepth)indexType
{
    if (_indexType == indexType) {
        return _indexBuffer;
    }
    NSUInteger srcElemSize = indexElementBytes(_indexType);
    NSUInteger dstElemSize = indexElementBytes(indexType);
    if (srcElemSize == 0 || dstElemSize == 0 || _indexBuffer == nil) {
        return nil;
    }
    MDLMeshBufferMap *srcMap = [_indexBuffer map];
    if (srcMap == nil || srcMap.bytes == NULL) {
        return nil;
    }
    NSUInteger availableCount = _indexBuffer.length / srcElemSize;
    NSUInteger count = _indexCount < availableCount ? _indexCount : availableCount;
    NSMutableData *dstData = [[NSMutableData alloc] initWithLength:count * dstElemSize];
    const uint8_t *srcBytes = (const uint8_t *)srcMap.bytes;
    uint8_t *dstBytes = (uint8_t *)[dstData mutableBytes];
    uint32_t dstMax = dstElemSize == 4 ? UINT32_MAX : (uint32_t)((1u << (dstElemSize * 8)) - 1u);

    for (NSUInteger i = 0; i < count; i++) {
        uint32_t value = 0;
        if (_indexType == MDLIndexBitDepthUInt8) {
            value = srcBytes[i];
        } else if (_indexType == MDLIndexBitDepthUInt16) {
            uint16_t v16 = 0;
            memcpy(&v16, srcBytes + i * 2, sizeof(v16));
            value = v16;
        } else {
            memcpy(&value, srcBytes + i * 4, sizeof(value));
        }
        if (value > dstMax) {
            // Narrowing must not silently truncate an index.
            [dstData release];
            return nil;
        }
        if (indexType == MDLIndexBitDepthUInt8) {
            dstBytes[i] = (uint8_t)value;
        } else if (indexType == MDLIndexBitDepthUInt16) {
            uint16_t v16 = (uint16_t)value;
            memcpy(dstBytes + i * 2, &v16, sizeof(v16));
        } else {
            memcpy(dstBytes + i * 4, &value, sizeof(value));
        }
    }

    id<MDLMeshBufferAllocator> allocator = _indexBuffer.allocator;
    id<MDLMeshBufferAllocator> ownedFallback = nil;
    if (allocator == nil) {
        ownedFallback = [[MDLMeshBufferDataAllocator alloc] init];
        allocator = ownedFallback;
    }
    id<MDLMeshBuffer> result = [allocator newBufferWithData:dstData type:MDLMeshBufferTypeIndex];
    [ownedFallback release];
    [dstData release];
    return [result autorelease];
}

@end
