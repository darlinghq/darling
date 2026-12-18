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
#import <ModelIO/MDLMeshBufferData.h>
#import <ModelIO/MDLMeshBufferDataAllocator.h>
#import "MDLInternal.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef __LP64__
@implementation MDLMesh {
    NSArray<id<MDLMeshBuffer>> *_vertexBuffers;
    NSUInteger _vertexCount;
    MDLVertexDescriptor *_vertexDescriptor;
    NSMutableArray<MDLSubmesh *> *_submeshes;
    id<MDLMeshBufferAllocator> _allocator;
}

- (instancetype)init
{
    return [self initWithBufferAllocator:nil];
}

- (instancetype)initWithBufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator
{
    if ((self = [super init]))
    {
        _allocator = bufferAllocator != nil ? [bufferAllocator retain] : [[MDLMeshBufferDataAllocator alloc] init];
        _vertexBuffers = [[NSArray alloc] init];
        _vertexDescriptor = [[MDLVertexDescriptor alloc] init];
        _submeshes = [[NSMutableArray alloc] init];
    }
    return self;
}

- (instancetype)initWithVertexBuffer:(id<MDLMeshBuffer>)vertexBuffer
                         vertexCount:(NSUInteger)vertexCount
                          descriptor:(MDLVertexDescriptor *)descriptor
                           submeshes:(NSArray<MDLSubmesh *> *)submeshes
{
    return [self initWithVertexBuffers:vertexBuffer != nil ? @[vertexBuffer] : @[]
                           vertexCount:vertexCount
                            descriptor:descriptor
                             submeshes:submeshes];
}

- (instancetype)initWithVertexBuffers:(NSArray<id<MDLMeshBuffer>> *)vertexBuffers
                          vertexCount:(NSUInteger)vertexCount
                           descriptor:(MDLVertexDescriptor *)descriptor
                            submeshes:(NSArray<MDLSubmesh *> *)submeshes
{
    id<MDLMeshBufferAllocator> allocator = vertexBuffers.count > 0 ? vertexBuffers[0].allocator : nil;
    if ((self = [self initWithBufferAllocator:allocator]))
    {
        [_vertexBuffers release];
        _vertexBuffers = [vertexBuffers copy];
        _vertexCount = vertexCount;
        [_vertexDescriptor release];
        _vertexDescriptor = [descriptor copy];
        [_submeshes addObjectsFromArray:submeshes];
    }
    return self;
}

- (void)dealloc
{
    [_vertexBuffers release];
    [_vertexDescriptor release];
    [_submeshes release];
    [_allocator release];
    [super dealloc];
}

- (NSUInteger)vertexCount
{
    return _vertexCount;
}

- (NSArray<id<MDLMeshBuffer>> *)vertexBuffers
{
    return _vertexBuffers;
}

- (void)setVertexBuffers:(NSArray<id<MDLMeshBuffer>> *)vertexBuffers
{
    if (_vertexBuffers != vertexBuffers)
    {
        [_vertexBuffers release];
        _vertexBuffers = [vertexBuffers retain];
    }
}

- (NSMutableArray<MDLSubmesh *> *)submeshes
{
    return _submeshes;
}

- (void)setSubmeshes:(NSMutableArray<MDLSubmesh *> *)submeshes
{
    if (_submeshes != submeshes)
    {
        [_submeshes release];
        _submeshes = [submeshes retain];
    }
}

- (MDLVertexDescriptor *)vertexDescriptor
{
    return _vertexDescriptor;
}

#pragma mark - Bounds

- (MDLAxisAlignedBoundingBox)boundingBox
{
    MDLAxisAlignedBoundingBox box = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}, {FLT_MAX, FLT_MAX, FLT_MAX}};
    MDLVertexAttributeData *positions = [self vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    NSUInteger size = positions != nil ? MDLVertexFormatByteSize(positions.format) : 0;
    if (size == 0)
        return box;

    for (NSUInteger i = 0; i < _vertexCount; i++)
    {
        // Vertices the buffer is too short for are not counted
        if (i * positions.stride + size > positions.bufferSize)
            break;
        float values[4];
        if (!MDLVertexFormatReadFloats(positions.format, (const char *) positions.dataStart + i * positions.stride, values))
            break;
        vector_float3 point = {values[0], values[1], values[2]};
        box.minBounds = simd_min(box.minBounds, point);
        box.maxBounds = simd_max(box.maxBounds, point);
    }
    return box;
}

#pragma mark - Vertex data access

- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name
{
    MDLVertexAttribute *attribute = [_vertexDescriptor attributeNamed:name];
    if (attribute == nil || attribute.format == MDLVertexFormatInvalid)
        return nil;
    if (attribute.bufferIndex >= _vertexBuffers.count || attribute.bufferIndex >= _vertexDescriptor.layouts.count)
        return nil;

    id<MDLMeshBuffer> buffer = _vertexBuffers[attribute.bufferIndex];
    MDLMeshBufferMap *map = [buffer map];
    if (map == nil || map.bytes == NULL || attribute.offset > buffer.length)
        return nil;

    MDLVertexAttributeData *data = [[[MDLVertexAttributeData alloc] init] autorelease];
    data.map = map;
    data.dataStart = (char *) map.bytes + attribute.offset;
    data.stride = _vertexDescriptor.layouts[attribute.bufferIndex].stride;
    data.format = attribute.format;
    data.bufferSize = buffer.length - attribute.offset;
    return data;
}

- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name asFormat:(MDLVertexFormat)format
{
    MDLVertexAttributeData *source = [self vertexAttributeDataForAttributeNamed:name];
    if (source == nil)
        return nil;
    if (source.format == format)
        return source;

    // A converted copy, packed, which the returned map owns
    NSUInteger size = MDLVertexFormatByteSize(format);
    if (size == 0)
        return nil;
    char *converted = calloc(MAX(_vertexCount, 1), size);
    if (converted == NULL)
        return nil;
    for (NSUInteger i = 0; i < _vertexCount; i++)
    {
        float values[4];
        if (!MDLVertexFormatReadFloats(source.format, (char *) source.dataStart + i * source.stride, values) ||
            !MDLVertexFormatWriteFloats(format, converted + i * size, values))
        {
            free(converted);
            return nil;
        }
    }

    MDLVertexAttributeData *data = [[[MDLVertexAttributeData alloc] init] autorelease];
    data.map = [[[MDLMeshBufferMap alloc] initWithBytes:converted deallocator:^{ free(converted); }] autorelease];
    data.dataStart = converted;
    data.stride = size;
    data.format = format;
    data.bufferSize = _vertexCount * size;
    return data;
}

// Appends a buffer holding only the new attribute, zero filled.
- (void)addAttributeWithName:(NSString *)name format:(MDLVertexFormat)format
{
    NSUInteger size = MDLVertexFormatByteSize(format);
    if (size == 0)
        return;

    NSUInteger bufferIndex = _vertexBuffers.count;
    id<MDLMeshBuffer> buffer = [_allocator newBuffer:size * _vertexCount type:MDLMeshBufferTypeVertex];
    // The allocator returns an owned buffer, so zero the contents for allocators that do not
    MDLMeshBufferMap *map = [buffer map];
    if (map.bytes != NULL)
        memset(map.bytes, 0, buffer.length);

    NSMutableArray *buffers = [NSMutableArray arrayWithArray:_vertexBuffers];
    [buffers addObject:buffer];
    [buffer release];
    [self setVertexBuffers:buffers];

    MDLVertexAttribute *attribute = [[MDLVertexAttribute alloc] initWithName:name format:format offset:0 bufferIndex:bufferIndex];
    [_vertexDescriptor addOrReplaceAttribute:attribute];
    [attribute release];
    while (_vertexDescriptor.layouts.count <= bufferIndex)
    {
        MDLVertexBufferLayout *layout = [[MDLVertexBufferLayout alloc] init];
        [_vertexDescriptor.layouts addObject:layout];
        [layout release];
    }
    _vertexDescriptor.layouts[bufferIndex].stride = size;
}

#pragma mark - Re-layout

- (void)setVertexDescriptor:(MDLVertexDescriptor *)newDescriptor
{
    MDLVertexDescriptor *descriptor = [newDescriptor copy];

    // How many bytes a vertex takes in each buffer of the new layout
    NSUInteger bufferCount = 0;
    for (MDLVertexAttribute *attribute in descriptor.attributes)
    {
        if (attribute.format != MDLVertexFormatInvalid)
            bufferCount = MAX(bufferCount, attribute.bufferIndex + 1);
    }
    NSMutableArray<NSNumber *> *strides = [NSMutableArray array];
    for (NSUInteger b = 0; b < bufferCount; b++)
    {
        NSUInteger stride = b < descriptor.layouts.count ? descriptor.layouts[b].stride : 0;
        for (MDLVertexAttribute *attribute in descriptor.attributes)
        {
            if (attribute.format != MDLVertexFormatInvalid && attribute.bufferIndex == b)
                stride = MAX(stride, attribute.offset + MDLVertexFormatByteSize(attribute.format));
        }
        [strides addObject:@(stride)];
    }

    NSMutableArray<id<MDLMeshBuffer>> *newBuffers = [NSMutableArray array];
    for (NSUInteger b = 0; b < bufferCount; b++)
    {
        NSUInteger length = strides[b].unsignedIntegerValue * _vertexCount;
        id<MDLMeshBuffer> buffer = [_allocator newBuffer:length type:MDLMeshBufferTypeVertex];
        MDLMeshBufferMap *map = [buffer map];
        if (map.bytes != NULL)
            memset(map.bytes, 0, length);
        [newBuffers addObject:buffer];
        [buffer release];
    }

    for (MDLVertexAttribute *attribute in descriptor.attributes)
    {
        if (attribute.format == MDLVertexFormatInvalid)
            continue;
        // Attributes the mesh does not have stay zero
        MDLVertexAttributeData *source = [self vertexAttributeDataForAttributeNamed:attribute.name];
        if (source == nil)
            continue;

        NSUInteger stride = strides[attribute.bufferIndex].unsignedIntegerValue;
        MDLMeshBufferMap *destinationMap = [newBuffers[attribute.bufferIndex] map];
        char *destination = (char *) destinationMap.bytes;
        if (destination == NULL)
            continue;
        NSUInteger sourceSize = MDLVertexFormatByteSize(source.format);
        NSUInteger destinationSize = MDLVertexFormatByteSize(attribute.format);

        for (NSUInteger i = 0; i < _vertexCount; i++)
        {
            const char *from = (const char *) source.dataStart + i * source.stride;
            char *to = destination + i * stride + attribute.offset;
            if (source.format == attribute.format)
            {
                memcpy(to, from, sourceSize);
                continue;
            }
            float values[4];
            if (MDLVertexFormatReadFloats(source.format, from, values))
                MDLVertexFormatWriteFloats(attribute.format, to, values);
            else
                memset(to, 0, destinationSize);
        }
    }

    [self setVertexBuffers:newBuffers];
    [_vertexDescriptor release];
    _vertexDescriptor = descriptor;
    // The re-laid-out descriptor describes the packed strides it was given
    for (NSUInteger b = 0; b < bufferCount; b++)
    {
        while (_vertexDescriptor.layouts.count <= b)
        {
            MDLVertexBufferLayout *layout = [[MDLVertexBufferLayout alloc] init];
            [_vertexDescriptor.layouts addObject:layout];
            [layout release];
        }
        _vertexDescriptor.layouts[b].stride = strides[b].unsignedIntegerValue;
    }
}

#pragma mark - Tangent basis

static uint32_t IndexAt(const void *bytes, MDLIndexBitDepth type, NSUInteger i)
{
    switch (type)
    {
        case MDLIndexBitDepthUInt8: return ((const uint8_t *) bytes)[i];
        case MDLIndexBitDepthUInt16: return ((const uint16_t *) bytes)[i];
        default: return ((const uint32_t *) bytes)[i];
    }
}

typedef struct { float x, y, z; } Vec3;

static Vec3 Sub(Vec3 a, Vec3 b) { return (Vec3) { a.x - b.x, a.y - b.y, a.z - b.z }; }
static Vec3 Add(Vec3 a, Vec3 b) { return (Vec3) { a.x + b.x, a.y + b.y, a.z + b.z }; }
static Vec3 Scale(Vec3 a, float s) { return (Vec3) { a.x * s, a.y * s, a.z * s }; }
static float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec3 Cross(Vec3 a, Vec3 b)
{
    return (Vec3) { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
static Vec3 Normalized(Vec3 a, Vec3 fallback)
{
    float length = sqrtf(Dot(a, a));
    return length > 1e-12f ? Scale(a, 1.0f / length) : fallback;
}

// Any unit vector perpendicular to n
static Vec3 Perpendicular(Vec3 n)
{
    Vec3 axis = fabsf(n.x) < 0.9f ? (Vec3) { 1, 0, 0 } : (Vec3) { 0, 1, 0 };
    return Normalized(Cross(n, axis), (Vec3) { 1, 0, 0 });
}

static Vec3 ReadVec3(MDLVertexAttributeData *data, NSUInteger i)
{
    float v[4];
    MDLVertexFormatReadFloats(data.format, (const char *) data.dataStart + i * data.stride, v);
    return (Vec3) { v[0], v[1], v[2] };
}

static void WriteVec3(MDLVertexAttributeData *data, NSUInteger i, Vec3 v)
{
    float values[4] = { v.x, v.y, v.z, 1 };
    MDLVertexFormatWriteFloats(data.format, (char *) data.dataStart + i * data.stride, values);
}

// Per vertex sums of the tangent and bitangent directions of the triangles around it, in the direction of increasing
// texture coordinates. Returns NO when the mesh lacks positions or texture coordinates.
- (BOOL)getTangents:(Vec3 **)tangentsOut bitangents:(Vec3 **)bitangentsOut textureCoordinates:(NSString *)uvName
{
    MDLVertexAttributeData *positions = [self vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    MDLVertexAttributeData *uvs = [self vertexAttributeDataForAttributeNamed:uvName];
    if (positions == nil || uvs == nil || _vertexCount == 0)
        return NO;

    Vec3 *tangents = calloc(_vertexCount, sizeof(Vec3));
    Vec3 *bitangents = calloc(_vertexCount, sizeof(Vec3));
    for (MDLSubmesh *submesh in _submeshes)
    {
        if (submesh.geometryType != MDLGeometryTypeTriangles)
            continue;
        MDLMeshBufferMap *indexMap = [submesh.indexBuffer map];
        if (indexMap.bytes == NULL)
            continue;
        for (NSUInteger t = 0; t + 2 < submesh.indexCount; t += 3)
        {
            uint32_t ia = IndexAt(indexMap.bytes, submesh.indexType, t);
            uint32_t ib = IndexAt(indexMap.bytes, submesh.indexType, t + 1);
            uint32_t ic = IndexAt(indexMap.bytes, submesh.indexType, t + 2);
            if (ia >= _vertexCount || ib >= _vertexCount || ic >= _vertexCount)
                continue;

            Vec3 e1 = Sub(ReadVec3(positions, ib), ReadVec3(positions, ia));
            Vec3 e2 = Sub(ReadVec3(positions, ic), ReadVec3(positions, ia));
            Vec3 uv0 = ReadVec3(uvs, ia), uv1 = ReadVec3(uvs, ib), uv2 = ReadVec3(uvs, ic);
            float du1 = uv1.x - uv0.x, dv1 = uv1.y - uv0.y;
            float du2 = uv2.x - uv0.x, dv2 = uv2.y - uv0.y;
            float determinant = du1 * dv2 - du2 * dv1;
            if (fabsf(determinant) < 1e-20f)
                continue;
            float r = 1.0f / determinant;
            Vec3 tangent = Scale(Sub(Scale(e1, dv2), Scale(e2, dv1)), r);
            Vec3 bitangent = Scale(Sub(Scale(e2, du1), Scale(e1, du2)), r);
            uint32_t corners[3] = { ia, ib, ic };
            for (int c = 0; c < 3; c++)
            {
                tangents[corners[c]] = Add(tangents[corners[c]], tangent);
                bitangents[corners[c]] = Add(bitangents[corners[c]], bitangent);
            }
        }
    }
    *tangentsOut = tangents;
    *bitangentsOut = bitangents;
    return YES;
}

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                     normalAttributeNamed:(NSString *)normalAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
{
    if ([_vertexDescriptor attributeNamed:normalAttributeName] == nil)
        return;
    Vec3 *tangents = NULL, *bitangents = NULL;
    if (![self getTangents:&tangents bitangents:&bitangents textureCoordinates:textureCoordinateAttributeName])
        return;

    if ([self vertexAttributeDataForAttributeNamed:tangentAttributeName] == nil)
        [self addAttributeWithName:tangentAttributeName format:MDLVertexFormatFloat3];
    MDLVertexAttributeData *normals = [self vertexAttributeDataForAttributeNamed:normalAttributeName];
    MDLVertexAttributeData *output = [self vertexAttributeDataForAttributeNamed:tangentAttributeName];
    if (normals != nil && output != nil)
    {
        for (NSUInteger i = 0; i < _vertexCount; i++)
        {
            // The tangent is the texture-space direction made perpendicular to the normal
            Vec3 n = Normalized(ReadVec3(normals, i), (Vec3) { 0, 0, 1 });
            Vec3 t = Sub(tangents[i], Scale(n, Dot(n, tangents[i])));
            WriteVec3(output, i, Normalized(t, Perpendicular(n)));
        }
    }
    free(tangents);
    free(bitangents);
}

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
                                  bitangentAttributeNamed:(NSString *)bitangentAttributeName
{
    if ([_vertexDescriptor attributeNamed:tangentAttributeName] == nil)
        return;
    Vec3 *tangents = NULL, *bitangents = NULL;
    if (![self getTangents:&tangents bitangents:&bitangents textureCoordinates:textureCoordinateAttributeName])
        return;

    if ([self vertexAttributeDataForAttributeNamed:bitangentAttributeName] == nil)
        [self addAttributeWithName:bitangentAttributeName format:MDLVertexFormatFloat3];
    MDLVertexAttributeData *given = [self vertexAttributeDataForAttributeNamed:tangentAttributeName];
    MDLVertexAttributeData *output = [self vertexAttributeDataForAttributeNamed:bitangentAttributeName];
    if (given != nil && output != nil)
    {
        for (NSUInteger i = 0; i < _vertexCount; i++)
        {
            // The bitangent is the direction of increasing second texture coordinate, made perpendicular to the tangent
            Vec3 t = Normalized(ReadVec3(given, i), (Vec3) { 1, 0, 0 });
            Vec3 b = Sub(bitangents[i], Scale(t, Dot(t, bitangents[i])));
            WriteVec3(output, i, Normalized(b, Perpendicular(t)));
        }
    }
    free(tangents);
    free(bitangents);
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLMesh

MDL_STUB_FORWARDING

@end

#endif
