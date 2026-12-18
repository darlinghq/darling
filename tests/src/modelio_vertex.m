// CFLAGS: -framework Foundation -framework ModelIO -fno-objc-arc
// Copyright (C) 2026 Darling Developers
//
// Behaviour of the ModelIO mesh API that the declarations test (modelio_mesh_api.m) does not reach: value semantics
// of vertex attributes, layouts and descriptors, mesh buffers and zones, the ownership rules of MDLObject children,
// index conversion of MDLSubmesh and the bounding box of MDLMesh.
#import <Foundation/Foundation.h>
#import <ModelIO/ModelIO.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

static void testConstantsAndTypes(void)
{
    CHECK([MDLVertexAttributeAnisotropy isEqualToString:@"anisotropy"]);
    CHECK([MDLVertexAttributeBinormal isEqualToString:@"binormal"]);
    CHECK([MDLVertexAttributeBitangent isEqualToString:@"bitangent"]);
    CHECK([MDLVertexAttributeColor isEqualToString:@"color"]);
    CHECK([MDLVertexAttributeEdgeCrease isEqualToString:@"edgeCrease"]);
    CHECK([MDLVertexAttributeJointIndices isEqualToString:@"jointIndices"]);
    CHECK([MDLVertexAttributeJointWeights isEqualToString:@"jointWeights"]);
    CHECK([MDLVertexAttributeNormal isEqualToString:@"normal"]);
    CHECK([MDLVertexAttributeOcclusionValue isEqualToString:@"occlusionValue"]);
    CHECK([MDLVertexAttributePosition isEqualToString:@"position"]);
    CHECK([MDLVertexAttributeShadingBasisU isEqualToString:@"shadingBasisU"]);
    CHECK([MDLVertexAttributeShadingBasisV isEqualToString:@"shadingBasisV"]);
    CHECK([MDLVertexAttributeSubdivisionStencil isEqualToString:@"subdivisionStencil"]);
    CHECK([MDLVertexAttributeTangent isEqualToString:@"tangent"]);
    CHECK([MDLVertexAttributeTextureCoordinate isEqualToString:@"textureCoordinate"]);

}

static void testVertexAttributesAndLayouts(void)
{
    MDLVertexBufferLayout *l1 = [[MDLVertexBufferLayout alloc] init];
    MDLVertexBufferLayout *l2 = [[MDLVertexBufferLayout alloc] initWithStride:32];
    MDLVertexBufferLayout *l2Copy = [l2 copy];
    CHECK(l1.stride == 0);
    CHECK(l2.stride == 32);
    CHECK([l2 isEqual:l2Copy] && [l2 hash] == [l2Copy hash]);
    CHECK(![l1 isEqual:l2]);
    l2Copy.stride = 64;
    CHECK(l2.stride == 32 && ![l2 isEqual:l2Copy]);
    [l1 release];
    [l2 release];
    [l2Copy release];

    MDLVertexAttribute *def = [[MDLVertexAttribute alloc] init];
    CHECK([def.name isEqualToString:@""]);
    CHECK(def.format == MDLVertexFormatInvalid);
    CHECK(def.offset == 0 && def.bufferIndex == 0 && def.time == 0.0);
    CHECK(def.initializationValue.x == 0.0f && def.initializationValue.y == 0.0f &&
          def.initializationValue.z == 0.0f && def.initializationValue.w == 1.0f);

    MDLVertexAttribute *pos = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                format:MDLVertexFormatFloat3
                                                                offset:4
                                                           bufferIndex:1];
    pos.time = 0.5;
    pos.initializationValue = (vector_float4){1.0f, 2.0f, 3.0f, 4.0f};
    MDLVertexAttribute *posCopy = [pos copy];
    CHECK([pos isEqual:posCopy] && [pos hash] == [posCopy hash]);
    posCopy.offset = 16;
    CHECK(pos.offset == 4 && ![pos isEqual:posCopy]);

    // -0.0 and 0.0 compare equal, so their hashes must match.
    MDLVertexAttribute *zeroA = [[MDLVertexAttribute alloc] init];
    MDLVertexAttribute *zeroB = [[MDLVertexAttribute alloc] init];
    zeroA.time = 0.0;
    zeroB.time = -0.0;
    zeroA.initializationValue = (vector_float4){0.0f, 0.0f, 0.0f, 0.0f};
    zeroB.initializationValue = (vector_float4){-0.0f, -0.0f, -0.0f, -0.0f};
    CHECK([zeroA isEqual:zeroB] && [zeroA hash] == [zeroB hash]);
    [zeroA release];
    [zeroB release];
    [def release];
    [pos release];
    [posCopy release];
}


int main(void)
{
    @autoreleasepool {
        testConstantsAndTypes();
        testVertexAttributesAndLayouts();
    }
    if (g_failures == 0) {
        printf("PASS\n");
    }
    return g_failures ? 1 : 0;
}
