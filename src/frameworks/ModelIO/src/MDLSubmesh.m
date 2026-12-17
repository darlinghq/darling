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
#import "MDLInternal.h"

#ifdef __LP64__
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
