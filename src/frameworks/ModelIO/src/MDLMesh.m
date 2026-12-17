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

#import <ModelIO/MDLMesh.h>
#import "_MDLInternal.h"
#include <stdint.h>
#include <string.h>

static float halfToFloat(uint16_t h)
{
    uint32_t sign = (uint32_t)(h & 0x8000u) << 16;
    uint32_t exp = (h >> 10) & 0x1Fu;
    uint32_t mant = h & 0x3FFu;
    uint32_t bits;
    if (exp == 0) {
        if (mant == 0) {
            bits = sign;
        } else {
            // Subnormal half: renormalise into a normal float.
            exp = 127 - 15 + 1;
            while ((mant & 0x400u) == 0) {
                mant <<= 1;
                exp--;
            }
            mant &= 0x3FFu;
            bits = sign | (exp << 23) | (mant << 13);
        }
    } else if (exp == 0x1F) {
        bits = sign | 0x7F800000u | (mant << 13);
    } else {
        bits = sign | ((exp + 127 - 15) << 23) | (mant << 13);
    }
    float f;
    memcpy(&f, &bits, sizeof(f));
    return f;
}

// Only Float2/3/4 and Half2/3/4 positions are understood; any other position
// format yields the zero box, as does a missing or empty position attribute.
static MDLAxisAlignedBoundingBox computeBoundingBox(MDLMesh *mesh)
{
    MDLAxisAlignedBoundingBox box = {
        .maxBounds = (vector_float3){0.0f, 0.0f, 0.0f},
        .minBounds = (vector_float3){0.0f, 0.0f, 0.0f},
    };
    if (mesh.vertexCount == 0) {
        return box;
    }
    MDLVertexAttributeData *posData = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    if (posData == nil || posData.dataStart == NULL || posData.stride == 0) {
        return box;
    }
    NSUInteger comps = 0;
    BOOL half = NO;
    switch (posData.format) {
        case MDLVertexFormatFloat3:
        case MDLVertexFormatFloat4:
            comps = 3;
            break;
        case MDLVertexFormatFloat2:
            comps = 2;
            break;
        case MDLVertexFormatHalf3:
        case MDLVertexFormatHalf4:
            comps = 3;
            half = YES;
            break;
        case MDLVertexFormatHalf2:
            comps = 2;
            half = YES;
            break;
        default:
            return box;
    }
    NSUInteger elemBytes = comps * (half ? sizeof(uint16_t) : sizeof(float));
    if (posData.bufferSize < elemBytes) {
        return box;
    }
    const uint8_t *base = (const uint8_t *)posData.dataStart;
    BOOL initialized = NO;
    for (NSUInteger i = 0; i < mesh.vertexCount; i++) {
        if (i > (posData.bufferSize - elemBytes) / posData.stride) {
            break;
        }
        NSUInteger offset = i * posData.stride;
        float v[3] = {0.0f, 0.0f, 0.0f};
        if (half) {
            for (NSUInteger c = 0; c < comps; c++) {
                uint16_t h;
                memcpy(&h, base + offset + c * sizeof(h), sizeof(h));
                v[c] = halfToFloat(h);
            }
        } else {
            memcpy(v, base + offset, elemBytes);
        }
        vector_float3 pt = (vector_float3){v[0], v[1], v[2]};
        if (!initialized) {
            box.minBounds = pt;
            box.maxBounds = pt;
            initialized = YES;
        } else {
            if (pt.x < box.minBounds.x) box.minBounds.x = pt.x;
            if (pt.y < box.minBounds.y) box.minBounds.y = pt.y;
            if (pt.z < box.minBounds.z) box.minBounds.z = pt.z;
            if (pt.x > box.maxBounds.x) box.maxBounds.x = pt.x;
            if (pt.y > box.maxBounds.y) box.maxBounds.y = pt.y;
            if (pt.z > box.maxBounds.z) box.maxBounds.z = pt.z;
        }
    }
    return box;
}

@implementation MDLMesh

@synthesize vertexCount = _vertexCount;
@synthesize vertexDescriptor = _vertexDescriptor;
@synthesize vertexBuffers = _vertexBuffers;
@synthesize submeshes = _submeshes;

- (instancetype)init
{
    return [self initWithBufferAllocator:nil];
}

- (instancetype)initWithBufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator
{
    self = [super init];
    if (self != nil) {
        _allocator = [bufferAllocator retain];
        _vertexDescriptor = [[MDLVertexDescriptor alloc] init];
        _vertexBuffers = [[NSArray alloc] init];
        _submeshes = [[NSMutableArray alloc] init];
        _vertexCount = 0;
    }
    return self;
}

- (instancetype)initWithVertexBuffer:(id<MDLMeshBuffer>)vertexBuffer
                         vertexCount:(NSUInteger)vertexCount
                          descriptor:(MDLVertexDescriptor *)descriptor
                           submeshes:(NSArray<MDLSubmesh *> *)submeshes
{
    NSArray<id<MDLMeshBuffer>> *buffers = vertexBuffer ? @[vertexBuffer] : @[];
    return [self initWithVertexBuffers:buffers
                           vertexCount:vertexCount
                            descriptor:descriptor
                             submeshes:submeshes];
}

- (instancetype)initWithVertexBuffers:(NSArray<id<MDLMeshBuffer>> *)vertexBuffers
                          vertexCount:(NSUInteger)vertexCount
                           descriptor:(MDLVertexDescriptor *)descriptor
                            submeshes:(NSArray<MDLSubmesh *> *)submeshes
{
    self = [super init];
    if (self != nil) {
        _vertexBuffers = vertexBuffers ? [vertexBuffers copy] : [[NSArray alloc] init];
        _vertexCount = vertexCount;
        _vertexDescriptor = descriptor ? [descriptor copy] : [[MDLVertexDescriptor alloc] init];
        _submeshes = submeshes ? [submeshes mutableCopy] : [[NSMutableArray alloc] init];
        _allocator = (_vertexBuffers.count > 0) ? [[_vertexBuffers[0] allocator] retain] : nil;
    }
    return self;
}

// Computed on demand so it always reflects the current buffers and descriptor.
- (MDLAxisAlignedBoundingBox)boundingBox
{
    return computeBoundingBox(self);
}

- (void)dealloc
{
    [_vertexDescriptor release];
    [_vertexBuffers release];
    [_submeshes release];
    [_allocator release];
    [super dealloc];
}

- (void)setVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
{
    MDLVertexDescriptor *copied = vertexDescriptor ? [vertexDescriptor copy] : [[MDLVertexDescriptor alloc] init];
    [_vertexDescriptor release];
    _vertexDescriptor = copied;
}

- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name
{
    return [self vertexAttributeDataForAttributeNamed:name asFormat:MDLVertexFormatInvalid];
}

- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name
                                                        asFormat:(MDLVertexFormat)format
{
    MDLVertexAttribute *attr = [_vertexDescriptor attributeNamed:name];
    if (attr == nil || attr.format == MDLVertexFormatInvalid) {
        return nil;
    }
    if (format != MDLVertexFormatInvalid && format != attr.format) {
        return nil;
    }
    if (attr.bufferIndex >= _vertexBuffers.count) {
        return nil;
    }
    id<MDLMeshBuffer> buffer = _vertexBuffers[attr.bufferIndex];
    if (attr.offset > buffer.length) {
        return nil;
    }
    MDLMeshBufferMap *map = [buffer map];
    if (map == nil || map.bytes == NULL) {
        return nil;
    }
    NSUInteger stride = 0;
    if (attr.bufferIndex < _vertexDescriptor.layouts.count) {
        stride = _vertexDescriptor.layouts[attr.bufferIndex].stride;
    }
    if (stride == 0) {
        stride = _MDLVertexFormatByteSize(attr.format);
    }
    MDLVertexAttributeData *data = [[MDLVertexAttributeData alloc] init];
    if (data != nil) {
        data.map = map;
        data.dataStart = (uint8_t *)map.bytes + attr.offset;
        data.stride = stride;
        data.format = attr.format;
        data.bufferSize = buffer.length - attr.offset;
    }
    return [data autorelease];
}

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                     normalAttributeNamed:(NSString *)normalAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
{
    (void)textureCoordinateAttributeName;
    (void)normalAttributeName;
    (void)tangentAttributeName;
    [NSException raise:NSGenericException
                format:@"-addTangentBasisForTextureCoordinateAttributeNamed:normalAttributeNamed:tangentAttributeNamed: is not implemented in Darling"];
}

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
                                  bitangentAttributeNamed:(NSString *)bitangentAttributeName
{
    (void)textureCoordinateAttributeName;
    (void)tangentAttributeName;
    (void)bitangentAttributeName;
    [NSException raise:NSGenericException
                format:@"-addTangentBasisForTextureCoordinateAttributeNamed:tangentAttributeNamed:bitangentAttributeNamed: is not implemented in Darling"];
}

@end
