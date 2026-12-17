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
#import "_MDLInternal.h"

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

#define MDL_VERTEX_DESCRIPTOR_MAX_SLOTS 31

static void populateDefaultSlots(NSMutableArray<MDLVertexAttribute *> *attributes,
                                 NSMutableArray<MDLVertexBufferLayout *> *layouts)
{
    [attributes removeAllObjects];
    [layouts removeAllObjects];
    for (NSUInteger i = 0; i < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS; i++) {
        MDLVertexAttribute *attr = [[MDLVertexAttribute alloc] init];
        [attributes addObject:attr];
        [attr release];

        MDLVertexBufferLayout *layout = [[MDLVertexBufferLayout alloc] init];
        [layouts addObject:layout];
        [layout release];
    }
}

// An unset slot (invalid format) is never found by name, for lookup and removal alike.
static BOOL attributeIsNamed(MDLVertexAttribute *attr, NSString *name)
{
    return attr.format != MDLVertexFormatInvalid && [attr.name isEqualToString:name];
}

static BOOL bufferIndexHasLayout(NSUInteger bufferIndex, NSArray<MDLVertexBufferLayout *> *layouts)
{
    return bufferIndex < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS && bufferIndex < layouts.count;
}

// Replaces the live attribute with the same name and time, else fills the
// first blank slot, else the first unset named slot, else appends.
// Unset (invalid format) entries are never matched for replacement.
static void storeAttribute(NSMutableArray<MDLVertexAttribute *> *attributes, MDLVertexAttribute *attribute)
{
    if (attribute.name.length > 0) {
        for (NSUInteger i = 0; i < attributes.count; i++) {
            MDLVertexAttribute *existing = attributes[i];
            if (attributeIsNamed(existing, attribute.name) && existing.time == attribute.time) {
                [attributes replaceObjectAtIndex:i withObject:attribute];
                return;
            }
        }
    }
    NSInteger fallbackInvalid = -1;
    for (NSUInteger i = 0; i < attributes.count; i++) {
        MDLVertexAttribute *existing = attributes[i];
        if (existing.format == MDLVertexFormatInvalid) {
            if (existing.name.length == 0) {
                [attributes replaceObjectAtIndex:i withObject:attribute];
                return;
            }
            if (fallbackInvalid < 0) {
                fallbackInvalid = (NSInteger)i;
            }
        }
    }
    if (fallbackInvalid >= 0) {
        [attributes replaceObjectAtIndex:(NSUInteger)fallbackInvalid withObject:attribute];
        return;
    }
    [attributes addObject:attribute];
}

@implementation MDLVertexDescriptor

@synthesize attributes = _attributes;
@synthesize layouts = _layouts;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _attributes = [[NSMutableArray alloc] initWithCapacity:MDL_VERTEX_DESCRIPTOR_MAX_SLOTS];
        _layouts = [[NSMutableArray alloc] initWithCapacity:MDL_VERTEX_DESCRIPTOR_MAX_SLOTS];
        populateDefaultSlots(_attributes, _layouts);
    }
    return self;
}

- (instancetype)initWithVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
{
    if (vertexDescriptor == nil) {
        return [self init];
    }
    self = [super init];
    if (self != nil) {
        NSArray<MDLVertexAttribute *> *srcAttrs = vertexDescriptor.attributes;
        NSArray<MDLVertexBufferLayout *> *srcLayouts = vertexDescriptor.layouts;
        _attributes = [[NSMutableArray alloc] initWithCapacity:srcAttrs.count];
        _layouts = [[NSMutableArray alloc] initWithCapacity:srcLayouts.count];
        for (MDLVertexAttribute *attr in srcAttrs) {
            MDLVertexAttribute *copied = [attr copy];
            [_attributes addObject:copied];
            [copied release];
        }
        for (MDLVertexBufferLayout *layout in srcLayouts) {
            MDLVertexBufferLayout *copied = [layout copy];
            [_layouts addObject:copied];
            [copied release];
        }
    }
    return self;
}

- (void)dealloc
{
    [_attributes release];
    [_layouts release];
    [super dealloc];
}

- (MDLVertexAttribute *)attributeNamed:(NSString *)name
{
    if (name == nil || name.length == 0) {
        return nil;
    }
    for (MDLVertexAttribute *attr in _attributes) {
        if (attributeIsNamed(attr, name)) {
            return attr;
        }
    }
    return nil;
}

- (void)addOrReplaceAttribute:(MDLVertexAttribute *)attribute
{
    if (attribute == nil) {
        return;
    }
    MDLVertexAttribute *stored = [attribute copy];
    storeAttribute(_attributes, stored);
    [stored release];
}

- (void)removeAttributeNamed:(NSString *)name
{
    if (name == nil || name.length == 0) {
        return;
    }
    for (NSUInteger i = _attributes.count; i > 0; i--) {
        NSUInteger idx = i - 1;
        if (attributeIsNamed(_attributes[idx], name)) {
            if (idx < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS) {
                MDLVertexAttribute *blank = [[MDLVertexAttribute alloc] init];
                [_attributes replaceObjectAtIndex:idx withObject:blank];
                [blank release];
            } else {
                [_attributes removeObjectAtIndex:idx];
            }
        }
    }
}

- (void)reset
{
    populateDefaultSlots(_attributes, _layouts);
}

// Attributes whose bufferIndex has no layout (index >= layouts.count, or
// beyond the 31 standard slots) are ignored by both packing methods.
- (void)setPackedOffsets
{
    NSUInteger offsets[MDL_VERTEX_DESCRIPTOR_MAX_SLOTS] = {0};
    for (MDLVertexAttribute *attr in _attributes) {
        NSUInteger bufIdx = attr.bufferIndex;
        if (attr.format == MDLVertexFormatInvalid || !bufferIndexHasLayout(bufIdx, _layouts)) {
            continue;
        }
        attr.offset = offsets[bufIdx];
        offsets[bufIdx] += _MDLVertexFormatByteSize(attr.format);
    }
}

- (void)setPackedStrides
{
    NSUInteger strides[MDL_VERTEX_DESCRIPTOR_MAX_SLOTS] = {0};
    for (MDLVertexAttribute *attr in _attributes) {
        NSUInteger bufIdx = attr.bufferIndex;
        if (attr.format == MDLVertexFormatInvalid || !bufferIndexHasLayout(bufIdx, _layouts)) {
            continue;
        }
        NSUInteger end = attr.offset + _MDLVertexFormatByteSize(attr.format);
        if (end > strides[bufIdx]) {
            strides[bufIdx] = end;
        }
    }
    for (NSUInteger i = 0; i < _layouts.count && i < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS; i++) {
        _layouts[i].stride = strides[i];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithVertexDescriptor:self];
}

- (BOOL)isEqual:(id)object
{
    if (object == self) {
        return YES;
    }
    if (![object isKindOfClass:[MDLVertexDescriptor class]]) {
        return NO;
    }
    MDLVertexDescriptor *other = (MDLVertexDescriptor *)object;
    return (_attributes == other->_attributes || [_attributes isEqualToArray:other->_attributes]) &&
           (_layouts == other->_layouts || [_layouts isEqualToArray:other->_layouts]);
}

- (NSUInteger)hash
{
    return [_attributes hash] ^ ([_layouts hash] << 1);
}

@end
