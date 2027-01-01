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
NSString * const MDLVertexAttributeAOCoord = @"aoCoord";
NSString * const MDLVertexAttributeJointIndices = @"jointIndices";
NSString * const MDLVertexAttributeJointWeights = @"jointWeights";
NSString * const MDLVertexAttributeLightmapCoord = @"lightmapCoord";
NSString * const MDLVertexAttributeNormal = @"normal";
NSString * const MDLVertexAttributeOcclusionValue = @"occlusionValue";
NSString * const MDLVertexAttributePosition = @"position";
NSString * const MDLVertexAttributeShadingBasisU = @"shadingBasisU";
NSString * const MDLVertexAttributeShadingBasisV = @"shadingBasisV";
NSString * const MDLVertexAttributeSubdivisionStencil = @"subdivisionStencil";
NSString * const MDLVertexAttributeTangent = @"tangent";
NSString * const MDLVertexAttributeTextureCoordinate = @"textureCoordinate";

#ifdef __LP64__
// A new descriptor has this many attribute and layout slots, as the Metal limit on vertex buffers; a slot is unused
// while its attribute has the invalid format.
#define MDL_VERTEX_DESCRIPTOR_SLOTS 31

@implementation MDLVertexDescriptor {
    NSMutableArray<MDLVertexAttribute *> *_attributes;
    NSMutableArray<MDLVertexBufferLayout *> *_layouts;
}

static void FillSlots(NSMutableArray *attributes, NSMutableArray *layouts)
{
    [attributes removeAllObjects];
    [layouts removeAllObjects];
    for (NSUInteger i = 0; i < MDL_VERTEX_DESCRIPTOR_SLOTS; i++)
    {
        MDLVertexAttribute *attribute = [[MDLVertexAttribute alloc] init];
        MDLVertexBufferLayout *layout = [[MDLVertexBufferLayout alloc] init];
        [attributes addObject:attribute];
        [layouts addObject:layout];
        [attribute release];
        [layout release];
    }
}

- (instancetype)init
{
    if ((self = [super init]))
    {
        _attributes = [[NSMutableArray alloc] init];
        _layouts = [[NSMutableArray alloc] init];
        FillSlots(_attributes, _layouts);
    }
    return self;
}

- (instancetype)initWithVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
{
    if (vertexDescriptor == nil)
        return [self init];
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

// An unused slot has no name that can be looked up. A NULL time matches whatever the time of the attribute is.
- (NSUInteger)indexOfAttributeNamed:(NSString *)name time:(const NSTimeInterval *)time
{
    NSUInteger count = _attributes.count;
    for (NSUInteger i = 0; i < count; i++)
    {
        MDLVertexAttribute *attribute = _attributes[i];
        if (attribute.format != MDLVertexFormatInvalid && [attribute.name isEqualToString:name] &&
            (time == NULL || attribute.time == *time))
            return i;
    }
    return NSNotFound;
}

- (NSUInteger)indexOfAttributeNamed:(NSString *)name
{
    return [self indexOfAttributeNamed:name time:NULL];
}

- (MDLVertexAttribute *)attributeNamed:(NSString *)name
{
    NSUInteger index = [self indexOfAttributeNamed:name];
    return index == NSNotFound ? nil : _attributes[index];
}

// The descriptor keeps a copy, so later changes to the passed attribute do not reach it. An attribute of the same name
// and time is replaced; otherwise the new one takes the first unused slot.
- (void)addOrReplaceAttribute:(MDLVertexAttribute *)attribute
{
    if (attribute == nil)
        return;
    MDLVertexAttribute *stored = [attribute copy];
    NSTimeInterval time = attribute.time;
    NSUInteger index = [self indexOfAttributeNamed:attribute.name time:&time];
    if (index == NSNotFound)
    {
        NSUInteger count = _attributes.count;
        for (index = 0; index < count && _attributes[index].format != MDLVertexFormatInvalid; index++)
            ;
    }
    if (index < _attributes.count)
        [_attributes replaceObjectAtIndex:index withObject:stored];
    else
        [_attributes addObject:stored];
    [stored release];
}

// The slot stays in the array, so the other attributes keep their positions.
- (void)removeAttributeNamed:(NSString *)name
{
    NSUInteger index = [self indexOfAttributeNamed:name];
    if (index == NSNotFound)
        return;
    MDLVertexAttribute *unused = [[MDLVertexAttribute alloc] init];
    [_attributes replaceObjectAtIndex:index withObject:unused];
    [unused release];
}

- (void)reset
{
    FillSlots(_attributes, _layouts);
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

- (BOOL)isEqual:(id)object
{
    if (object == self)
        return YES;
    if (![object isKindOfClass:[MDLVertexDescriptor class]])
        return NO;
    MDLVertexDescriptor *other = object;
    return [_attributes isEqualToArray:other->_attributes] && [_layouts isEqualToArray:other->_layouts];
}

- (NSUInteger)hash
{
    return [_attributes hash] ^ ([_layouts hash] << 1);
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLVertexDescriptor

MDL_STUB_FORWARDING

@end

#endif
