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
        if (attr.format != MDLVertexFormatInvalid && [attr.name isEqualToString:name]) {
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
    if (attribute.name.length > 0) {
        for (NSUInteger i = 0; i < _attributes.count; i++) {
            MDLVertexAttribute *existing = _attributes[i];
            if ([existing.name isEqualToString:attribute.name] && existing.time == attribute.time) {
                [_attributes replaceObjectAtIndex:i withObject:attribute];
                return;
            }
        }
    }
    NSInteger fallbackInvalid = -1;
    for (NSUInteger i = 0; i < _attributes.count; i++) {
        MDLVertexAttribute *existing = _attributes[i];
        if (existing.format == MDLVertexFormatInvalid) {
            if (existing.name.length == 0) {
                [_attributes replaceObjectAtIndex:i withObject:attribute];
                return;
            }
            if (fallbackInvalid < 0) {
                fallbackInvalid = (NSInteger)i;
            }
        }
    }
    if (fallbackInvalid >= 0) {
        [_attributes replaceObjectAtIndex:(NSUInteger)fallbackInvalid withObject:attribute];
        return;
    }
    [_attributes addObject:attribute];
}

- (void)removeAttributeNamed:(NSString *)name
{
    if (name == nil || name.length == 0) {
        return;
    }
    for (NSUInteger i = _attributes.count; i > 0; i--) {
        NSUInteger idx = i - 1;
        MDLVertexAttribute *attr = _attributes[idx];
        if ([attr.name isEqualToString:name]) {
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

- (void)setPackedOffsets
{
    NSUInteger fastOffsets[MDL_VERTEX_DESCRIPTOR_MAX_SLOTS] = {0};
    NSMutableDictionary<NSNumber *, NSNumber *> *extraOffsets = nil;

    for (MDLVertexAttribute *attr in _attributes) {
        if (attr.format == MDLVertexFormatInvalid) {
            continue;
        }
        NSUInteger size = _MDLVertexFormatByteSize(attr.format);
        NSUInteger bufIdx = attr.bufferIndex;
        if (bufIdx < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS) {
            attr.offset = fastOffsets[bufIdx];
            fastOffsets[bufIdx] += size;
        } else {
            if (extraOffsets == nil) {
                extraOffsets = [NSMutableDictionary dictionary];
            }
            NSNumber *key = @(bufIdx);
            NSUInteger cur = [extraOffsets[key] unsignedIntegerValue];
            attr.offset = cur;
            extraOffsets[key] = @(cur + size);
        }
    }
}

- (void)setPackedStrides
{
    NSUInteger fastMax[MDL_VERTEX_DESCRIPTOR_MAX_SLOTS] = {0};
    NSMutableDictionary<NSNumber *, NSNumber *> *extraMax = nil;
    NSUInteger maxBufferIndexSeen = 0;

    for (MDLVertexAttribute *attr in _attributes) {
        if (attr.format == MDLVertexFormatInvalid) {
            continue;
        }
        NSUInteger end = attr.offset + _MDLVertexFormatByteSize(attr.format);
        NSUInteger bufIdx = attr.bufferIndex;
        if (bufIdx > maxBufferIndexSeen) {
            maxBufferIndexSeen = bufIdx;
        }
        if (bufIdx < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS) {
            if (end > fastMax[bufIdx]) {
                fastMax[bufIdx] = end;
            }
        } else {
            if (extraMax == nil) {
                extraMax = [NSMutableDictionary dictionary];
            }
            NSNumber *key = @(bufIdx);
            NSUInteger prev = [extraMax[key] unsignedIntegerValue];
            if (end > prev) {
                extraMax[key] = @(end);
            }
        }
    }

    while (_layouts.count <= maxBufferIndexSeen && maxBufferIndexSeen < 1024) {
        MDLVertexBufferLayout *layout = [[MDLVertexBufferLayout alloc] init];
        [_layouts addObject:layout];
        [layout release];
    }

    for (NSUInteger i = 0; i < _layouts.count; i++) {
        NSUInteger stride = 0;
        if (i < MDL_VERTEX_DESCRIPTOR_MAX_SLOTS) {
            stride = fastMax[i];
        } else if (extraMax != nil) {
            stride = [extraMax[@(i)] unsignedIntegerValue];
        }
        _layouts[i].stride = stride;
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
