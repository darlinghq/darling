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

#import <ModelIO/MDLVertexDescriptor.h>
#import "MDLInternal.h"

NSString * const MDLVertexAttributeAnisotropy = @"anisotropy";
NSString * const MDLVertexAttributeBinormal = @"binormal";
NSString * const MDLVertexAttributeBitangent = @"bitangent";
NSString * const MDLVertexAttributeColor = @"color";
NSString * const MDLVertexAttributeEdgeCrease = @"edgeCrease";
NSString * const MDLVertexAttributeJointIndices = @"jointIndices";
NSString * const MDLVertexAttributeJointWeights = @"jointWeights";
NSString * const MDLVertexAttributeNormal = @"normal";
NSString * const MDLVertexAttributeOcclusionValue = @"occlusionValue";
NSString * const MDLVertexAttributePosition = @"position";
NSString * const MDLVertexAttributeShadingBasisU = @"shadingBasisU";
NSString * const MDLVertexAttributeShadingBasisV = @"shadingBasisV";
NSString * const MDLVertexAttributeSubdivisionStencil = @"subdivisionStencil";
NSString * const MDLVertexAttributeTangent = @"tangent";
NSString * const MDLVertexAttributeTextureCoordinate = @"textureCoordinate";

#ifdef __LP64__
@implementation MDLVertexDescriptor {
    NSMutableArray<MDLVertexAttribute *> *_attributes;
    NSMutableArray<MDLVertexBufferLayout *> *_layouts;
}

- (instancetype)init
{
    if ((self = [super init]))
    {
        _attributes = [[NSMutableArray alloc] init];
        _layouts = [[NSMutableArray alloc] init];
    }
    return self;
}

- (instancetype)initWithVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
{
    if ((self = [super init]))
    {
        // Deep copies: changing the new descriptor leaves the original alone
        _attributes = [[NSMutableArray alloc] initWithArray:vertexDescriptor.attributes copyItems:YES];
        _layouts = [[NSMutableArray alloc] initWithArray:vertexDescriptor.layouts copyItems:YES];
    }
    return self;
}

- (void)dealloc
{
    [_attributes release];
    [_layouts release];
    [super dealloc];
}

- (NSMutableArray<MDLVertexAttribute *> *)attributes
{
    return _attributes;
}

- (void)setAttributes:(NSMutableArray<MDLVertexAttribute *> *)attributes
{
    if (_attributes != attributes)
    {
        [_attributes release];
        _attributes = [attributes retain];
    }
}

- (NSMutableArray<MDLVertexBufferLayout *> *)layouts
{
    return _layouts;
}

- (void)setLayouts:(NSMutableArray<MDLVertexBufferLayout *> *)layouts
{
    if (_layouts != layouts)
    {
        [_layouts release];
        _layouts = [layouts retain];
    }
}

- (MDLVertexAttribute *)attributeNamed:(NSString *)name
{
    for (MDLVertexAttribute *attribute in _attributes)
    {
        if ([attribute.name isEqualToString:name])
            return attribute;
    }
    return nil;
}

- (void)addOrReplaceAttribute:(MDLVertexAttribute *)attribute
{
    NSUInteger count = _attributes.count;
    for (NSUInteger i = 0; i < count; i++)
    {
        if ([_attributes[i].name isEqualToString:attribute.name])
        {
            [_attributes replaceObjectAtIndex:i withObject:attribute];
            return;
        }
    }
    [_attributes addObject:attribute];
}

- (void)removeAttributeNamed:(NSString *)name
{
    MDLVertexAttribute *attribute = [self attributeNamed:name];
    if (attribute != nil)
        [_attributes removeObject:attribute];
}

- (void)reset
{
    [_attributes removeAllObjects];
    [_layouts removeAllObjects];
}

- (void)setPackedOffsets
{
    // The attributes of each buffer follow one another in the order of the attribute array
    NSMutableDictionary<NSNumber *, NSNumber *> *next = [NSMutableDictionary dictionary];
    for (MDLVertexAttribute *attribute in _attributes)
    {
        if (attribute.format == MDLVertexFormatInvalid)
            continue;
        NSNumber *key = @(attribute.bufferIndex);
        NSUInteger offset = next[key].unsignedIntegerValue;
        attribute.offset = offset;
        next[key] = @(offset + MDLVertexFormatByteSize(attribute.format));
    }
}

- (void)setPackedStrides
{
    NSMutableDictionary<NSNumber *, NSNumber *> *strides = [NSMutableDictionary dictionary];
    for (MDLVertexAttribute *attribute in _attributes)
    {
        if (attribute.format == MDLVertexFormatInvalid)
            continue;
        NSNumber *key = @(attribute.bufferIndex);
        NSUInteger end = attribute.offset + MDLVertexFormatByteSize(attribute.format);
        if (end > strides[key].unsignedIntegerValue)
            strides[key] = @(end);
    }
    for (NSNumber *key in strides)
    {
        NSUInteger index = key.unsignedIntegerValue;
        while (_layouts.count <= index)
            [_layouts addObject:[[[MDLVertexBufferLayout alloc] init] autorelease]];
        _layouts[index].stride = strides[key].unsignedIntegerValue;
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[MDLVertexDescriptor allocWithZone:zone] initWithVertexDescriptor:self];
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLVertexDescriptor

MDL_STUB_FORWARDING

@end

#endif
