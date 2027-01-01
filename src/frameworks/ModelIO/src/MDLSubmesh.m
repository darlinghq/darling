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
#import <ModelIO/MDLMaterial.h>
#import <ModelIO/MDLMeshBufferAllocator.h>
#import <ModelIO/MDLMeshBufferMap.h>
#import "MDLInternal.h"

#include <string.h>

#ifdef __LP64__
static NSUInteger IndexSize(MDLIndexBitDepth type)
{
    switch (type)
    {
        case MDLIndexBitDepthUInt8: return 1;
        case MDLIndexBitDepthUInt16: return 2;
        case MDLIndexBitDepthUInt32: return 4;
        default: return 0;
    }
}

@implementation MDLSubmesh {
    id<MDLMeshBuffer> _indexBuffer;
    NSUInteger _indexCount;
    MDLIndexBitDepth _indexType;
    MDLGeometryType _geometryType;
    MDLMaterial *_material;
    NSString *_name;
}

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(MDLMaterial *)material
{
    if ((self = [super init]))
    {
        _name = [name copy];
        _indexBuffer = [indexBuffer retain];
        _indexCount = indexCount;
        _indexType = indexType;
        _geometryType = geometryType;
        _material = [material retain];
    }
    return self;
}

- (instancetype)initWithIndexBuffer:(id<MDLMeshBuffer>)indexBuffer
                         indexCount:(NSUInteger)indexCount
                          indexType:(MDLIndexBitDepth)indexType
                       geometryType:(MDLGeometryType)geometryType
                           material:(MDLMaterial *)material
{
    return [self initWithName:@"submesh" indexBuffer:indexBuffer indexCount:indexCount indexType:indexType
                 geometryType:geometryType material:material];
}

- (instancetype)initWithMDLSubmesh:(MDLSubmesh *)submesh
                         indexType:(MDLIndexBitDepth)indexType
                      geometryType:(MDLGeometryType)geometryType
{
    // Only the index type can change; another topology would need the indices rebuilt
    id<MDLMeshBuffer> converted = submesh.geometryType == geometryType ? [submesh indexBufferAsIndexType:indexType] : nil;
    if (submesh == nil || submesh.geometryType != geometryType || (converted == nil && submesh.indexCount > 0))
    {
        [self release];
        return nil;
    }
    // The count is that of the indices the converted buffer really holds
    NSUInteger size = IndexSize(indexType);
    NSUInteger count = converted != nil && size != 0 ? MIN(submesh.indexCount, converted.length / size) : submesh.indexCount;
    return [self initWithName:submesh.name
                  indexBuffer:converted
                   indexCount:count
                    indexType:indexType
                 geometryType:geometryType
                     material:submesh.material];
}

- (void)dealloc
{
    [_indexBuffer release];
    [_material release];
    [_name release];
    [super dealloc];
}

- (id<MDLMeshBuffer>)indexBuffer
{
    return _indexBuffer;
}

- (id<MDLMeshBuffer>)indexBufferAsIndexType:(MDLIndexBitDepth)indexType
{
    if (indexType == _indexType)
        return _indexBuffer;
    NSUInteger from = IndexSize(_indexType);
    NSUInteger to = IndexSize(indexType);
    const char *source = (const char *) [_indexBuffer map].bytes;
    if (from == 0 || to == 0 || source == NULL)
        return nil;

    // The indices the buffer really holds
    NSUInteger count = MIN(_indexCount, _indexBuffer.length / from);
    NSMutableData *converted = [NSMutableData dataWithLength:count * to];
    char *destination = converted.mutableBytes;
    uint64_t largest = to == 4 ? UINT32_MAX : (1ull << (8 * to)) - 1;
    for (NSUInteger i = 0; i < count; i++)
    {
        uint32_t index = 0;
        if (from == 1)
            index = (uint8_t) source[i];
        else
            memcpy(&index, source + i * from, from);
        // An index that does not fit is refused, not truncated
        if (index > largest)
            return nil;
        memcpy(destination + i * to, &index, to);
    }
    return [[_indexBuffer.allocator newBufferWithData:converted type:MDLMeshBufferTypeIndex] autorelease];
}

- (NSUInteger)indexCount
{
    return _indexCount;
}

- (MDLIndexBitDepth)indexType
{
    return _indexType;
}

- (MDLGeometryType)geometryType
{
    return _geometryType;
}

- (MDLMaterial *)material
{
    return _material;
}

- (void)setMaterial:(MDLMaterial *)material
{
    if (_material != material)
    {
        [_material release];
        _material = [material retain];
    }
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

MDL_STUB_FORWARDING

@end

#else

@implementation MDLSubmesh

MDL_STUB_FORWARDING

@end

#endif
