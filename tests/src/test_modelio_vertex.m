// CFLAGS: -framework Foundation -framework ModelIO -fno-objc-arc
// Copyright (C) 2026 Darling Developers
//
// Pure-Darling MRC unit tests for ModelIO vertex descriptors, mesh buffers,
// allocators, zones, MDLSubmesh, and MDLMesh.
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

    CHECK(MDLProbePlacementUniformGrid == 0);
    CHECK(MDLProbePlacementIrradianceDistribution == 1);
    CHECK(MDLDataPrecisionUndefined == 0);
    CHECK(MDLDataPrecisionFloat == 1);
    CHECK(MDLDataPrecisionDouble == 2);
    CHECK(MDLIndexBitDepthInvalid == 0 && MDLIndexBitDepthUint8 == 8 && MDLIndexBitDepthUint16 == 16 && MDLIndexBitDepthUint32 == 32);
    CHECK(MDLGeometryTypePoints == 0 && MDLGeometryTypeVariableTopology == 5);
    CHECK(MDLMeshBufferTypeVertex == 1 && MDLMeshBufferTypeIndex == 2 && MDLMeshBufferTypeCustom == 3);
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
    [def release];
    [pos release];
    [posCopy release];
}

static void testVertexDescriptor(void)
{
    MDLVertexDescriptor *desc = [[MDLVertexDescriptor alloc] init];
    CHECK(desc.attributes.count == 31);
    CHECK(desc.layouts.count == 31);
    CHECK(desc.attributes[0].format == MDLVertexFormatInvalid);
    CHECK(desc.layouts[0].stride == 0);
    CHECK([desc attributeNamed:MDLVertexAttributePosition] == nil);

    MDLVertexAttribute *pos = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                format:MDLVertexFormatFloat3
                                                                offset:99
                                                           bufferIndex:0];
    MDLVertexAttribute *halfNorm = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeNormal
                                                                     format:MDLVertexFormatHalf2
                                                                     offset:99
                                                                bufferIndex:0];
    MDLVertexAttribute *packed = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeColor
                                                                   format:MDLVertexFormatInt1010102Normalized
                                                                   offset:99
                                                              bufferIndex:0];
    MDLVertexAttribute *upacked = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeTangent
                                                                    format:MDLVertexFormatUInt1010102Normalized
                                                                    offset:99
                                                               bufferIndex:0];
    MDLVertexAttribute *uv = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeTextureCoordinate
                                                               format:MDLVertexFormatFloat2
                                                               offset:99
                                                          bufferIndex:1];

    [desc addOrReplaceAttribute:pos];
    [desc addOrReplaceAttribute:halfNorm];
    [desc addOrReplaceAttribute:packed];
    [desc addOrReplaceAttribute:upacked];
    [desc addOrReplaceAttribute:uv];

    CHECK([desc attributeNamed:MDLVertexAttributePosition] == pos);
    CHECK([desc attributeNamed:MDLVertexAttributeTextureCoordinate] == uv);

    MDLVertexAttribute *pos2 = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                 format:MDLVertexFormatFloat4
                                                                 offset:0
                                                            bufferIndex:0];
    [desc addOrReplaceAttribute:pos2];
    CHECK([desc attributeNamed:MDLVertexAttributePosition] == pos2);
    CHECK(desc.attributes[0] == pos2);

    [desc setPackedOffsets];
    [desc setPackedStrides];
    CHECK(pos2.offset == 0);
    CHECK(halfNorm.offset == 16);
    CHECK(packed.offset == 20);
    CHECK(upacked.offset == 24);
    CHECK(uv.offset == 0);
    CHECK(desc.layouts[0].stride == 28);
    CHECK(desc.layouts[1].stride == 8);
    CHECK(desc.layouts[2].stride == 0);

    MDLVertexDescriptor *cloned = [[MDLVertexDescriptor alloc] initWithVertexDescriptor:desc];
    CHECK([cloned isEqual:desc] && [cloned hash] == [desc hash]);
    cloned.layouts[0].stride = 128;
    CHECK(desc.layouts[0].stride == 28 && ![cloned isEqual:desc]);

    MDLVertexDescriptor *copyDesc = [desc copy];
    CHECK([copyDesc isEqual:desc]);
    [copyDesc removeAttributeNamed:MDLVertexAttributeTangent];
    CHECK([copyDesc attributeNamed:MDLVertexAttributeTangent] == nil);
    CHECK(copyDesc.attributes.count == 31);
    CHECK([desc attributeNamed:MDLVertexAttributeTangent] != nil);

    [desc reset];
    CHECK(desc.attributes.count == 31 && desc.layouts.count == 31);
    CHECK([desc attributeNamed:MDLVertexAttributePosition] == nil);
    CHECK(desc.layouts[0].stride == 0);

    [pos release];
    [pos2 release];
    [halfNorm release];
    [packed release];
    [upacked release];
    [uv release];
    [cloned release];
    [copyDesc release];
    [desc release];
}

static void testMeshBuffersAndAllocators(void)
{
    __block int deallocCount = 0;
    uint8_t stackBytes[4] = {1, 2, 3, 4};
    MDLMeshBufferMap *manualMap = [[MDLMeshBufferMap alloc] initWithBytes:stackBytes deallocator:^{
        deallocCount++;
    }];
    CHECK(manualMap.bytes == stackBytes && deallocCount == 0);
    [manualMap release];
    CHECK(deallocCount == 1);

    MDLMeshBufferDataAllocator *alloc1 = [[MDLMeshBufferDataAllocator alloc] init];
    MDLMeshBufferAllocatorDefault *alloc2 = [[MDLMeshBufferAllocatorDefault alloc] init];
    id<MDLMeshBufferZone> zone1 = [alloc1 newZone:128];
    id<MDLMeshBufferZone> zone2 = [alloc1 newZoneForBuffersWithSize:@[@16, @32]
                                                            andType:@[@(MDLMeshBufferTypeVertex), @(MDLMeshBufferTypeIndex)]];
    CHECK(zone1.capacity == 128 && zone1.allocator == alloc1);
    CHECK(zone2.capacity == 48 && zone2.allocator == alloc1);

    CHECK([alloc2 newBufferFromZone:zone1 length:16 type:MDLMeshBufferTypeVertex] == nil);

    id<MDLMeshBuffer> zbuf = [alloc1 newBufferFromZone:zone1 length:16 type:MDLMeshBufferTypeCustom];
    CHECK(zbuf != nil && zbuf.zone == zone1 && zbuf.allocator == alloc1);
    CHECK(zbuf.length == 16 && zbuf.type == MDLMeshBufferTypeCustom);

    const uint8_t payload[6] = {10, 20, 30, 40, 50, 60};
    NSData *payloadData = [NSData dataWithBytes:payload length:sizeof(payload)];
    [zbuf fillData:payloadData offset:12];
    MDLMeshBufferMap *zmap = [[zbuf map] retain];
    CHECK(zmap != nil && zmap.bytes != NULL);
    const uint8_t *zb = (const uint8_t *)zmap.bytes;
    CHECK(zb[12] == 10 && zb[13] == 20 && zb[14] == 30 && zb[15] == 40);

    // Map retains the buffer data across buffer release.
    [zbuf release];
    CHECK(((const uint8_t *)zmap.bytes)[15] == 40);
    [zmap release];

    MDLMeshBufferData *bufData = [[MDLMeshBufferData alloc] initWithType:MDLMeshBufferTypeVertex data:payloadData];
    MDLMeshBufferData *bufCopy = [bufData copy];
    CHECK(bufCopy.length == 6 && bufCopy.type == MDLMeshBufferTypeVertex);
    const uint8_t patch = 99;
    [bufCopy fillData:[NSData dataWithBytes:&patch length:1] offset:0];
    CHECK(((const uint8_t *)bufData.data.bytes)[0] == 10);
    CHECK(((const uint8_t *)bufCopy.data.bytes)[0] == 99);

    [bufData release];
    [bufCopy release];
    [zone1 release];
    [zone2 release];
    [alloc1 release];
    [alloc2 release];
}

static void testObjectParentChild(void)
{
    MDLObject *parent = [[MDLObject alloc] init];
    MDLObject *a = [[MDLObject alloc] init];
    MDLObject *b = [[MDLObject alloc] init];
    CHECK(parent.children == nil);

    [parent addChild:nil];
    [parent addChild:parent];
    CHECK(parent.children == nil && parent.parent == nil);

    [parent addChild:a];
    CHECK(parent.children != nil && parent.children.count == 1);
    CHECK(a.parent == parent && parent.children[0] == a);
    [parent addChild:a];
    CHECK(parent.children.count == 1);
    [parent addChild:b];
    CHECK(parent.children.count == 2 && b.parent == parent);

    NSUInteger seen = 0;
    for (MDLObject *c in parent.children) {
        CHECK(c.parent == parent);
        seen++;
    }
    CHECK(seen == 2);

    // Re-parenting moves the child.
    MDLObject *other = [[MDLObject alloc] init];
    [other addChild:a];
    CHECK(a.parent == other && parent.children.count == 1 && other.children.count == 1);
    [other release];
    CHECK(a.parent == nil);

    // The parent is gone: children must not keep a dangling pointer.
    [parent release];
    CHECK(b.parent == nil);
    [a release];
    [b release];
}

static MDLVertexDescriptor *positionDescriptor(MDLVertexFormat format)
{
    MDLVertexDescriptor *desc = [[MDLVertexDescriptor alloc] init];
    MDLVertexAttribute *attr = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                 format:format
                                                                 offset:0
                                                            bufferIndex:0];
    [desc addOrReplaceAttribute:attr];
    [attr release];
    [desc setPackedOffsets];
    [desc setPackedStrides];
    return desc;
}

static BOOL boxEquals(MDLAxisAlignedBoundingBox box, float minx, float miny, float minz,
                      float maxx, float maxy, float maxz)
{
    return fabsf(box.minBounds.x - minx) < 1e-5f && fabsf(box.minBounds.y - miny) < 1e-5f &&
           fabsf(box.minBounds.z - minz) < 1e-5f && fabsf(box.maxBounds.x - maxx) < 1e-5f &&
           fabsf(box.maxBounds.y - maxy) < 1e-5f && fabsf(box.maxBounds.z - maxz) < 1e-5f;
}

static void testMeshBoundingBox(void)
{
    MDLMeshBufferDataAllocator *alloc = [[MDLMeshBufferDataAllocator alloc] init];
    const float f1[6] = {0.0f, 0.0f, 0.0f, 1.0f, 2.0f, 3.0f};
    const float f2[6] = {-5.0f, -6.0f, -7.0f, 8.0f, 9.0f, 10.0f};
    id<MDLMeshBuffer> b1 = [alloc newBufferWithData:[NSData dataWithBytes:f1 length:sizeof(f1)]
                                               type:MDLMeshBufferTypeVertex];
    id<MDLMeshBuffer> b2 = [alloc newBufferWithData:[NSData dataWithBytes:f2 length:sizeof(f2)]
                                               type:MDLMeshBufferTypeVertex];
    MDLVertexDescriptor *fdesc = positionDescriptor(MDLVertexFormatFloat3);
    MDLMesh *mesh = [[MDLMesh alloc] initWithVertexBuffer:b1 vertexCount:2 descriptor:fdesc submeshes:nil];
    CHECK(boxEquals(mesh.boundingBox, 0, 0, 0, 1, 2, 3));

    // Replacing the buffers changes the box without any explicit refresh.
    mesh.vertexBuffers = @[b2];
    CHECK(boxEquals(mesh.boundingBox, -5, -6, -7, 8, 9, 10));

    // So does writing into the buffer.
    const float patch[3] = {20.0f, 0.0f, 0.0f};
    [b2 fillData:[NSData dataWithBytes:patch length:sizeof(patch)] offset:12];
    CHECK(boxEquals(mesh.boundingBox, -5, -6, -7, 20, 0, 0));

    // Half3 positions: (1,-2,0.5) and (4,0,-1).
    const uint16_t h[6] = {0x3C00, 0xC000, 0x3800, 0x4400, 0x0000, 0xBC00};
    id<MDLMeshBuffer> hb = [alloc newBufferWithData:[NSData dataWithBytes:h length:sizeof(h)]
                                               type:MDLMeshBufferTypeVertex];
    mesh.vertexBuffers = @[hb];
    MDLVertexDescriptor *hdesc = positionDescriptor(MDLVertexFormatHalf3);
    mesh.vertexDescriptor = hdesc;
    CHECK(boxEquals(mesh.boundingBox, 1, -2, -1, 4, 0, 0.5f));

    // Unsupported position formats yield the zero box.
    MDLVertexDescriptor *udesc = positionDescriptor(MDLVertexFormatUChar4);
    mesh.vertexDescriptor = udesc;
    CHECK(boxEquals(mesh.boundingBox, 0, 0, 0, 0, 0, 0));

    // Tangent basis generation is not implemented and must fail loudly.
    BOOL raised = NO;
    @try {
        [mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
                                           normalAttributeNamed:MDLVertexAttributeNormal
                                          tangentAttributeNamed:MDLVertexAttributeTangent];
    } @catch (NSException *e) {
        raised = [e.name isEqualToString:NSGenericException];
    }
    CHECK(raised);
    raised = NO;
    @try {
        [mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
                                          tangentAttributeNamed:MDLVertexAttributeTangent
                                        bitangentAttributeNamed:MDLVertexAttributeBitangent];
    } @catch (NSException *e) {
        raised = [e.name isEqualToString:NSGenericException];
    }
    CHECK(raised);

    [mesh release];
    [fdesc release];
    [hdesc release];
    [udesc release];
    [b1 release];
    [b2 release];
    [hb release];
    [alloc release];
}

static void testSubmeshAndMesh(void)
{
    MDLMeshBufferDataAllocator *alloc = [[MDLMeshBufferDataAllocator alloc] init];

    const float verts[9] = {
        -1.0f, 0.0f, 2.0f,
         3.0f, 4.0f, -2.0f,
         0.5f, -3.0f, 1.0f,
    };
    NSData *vdata = [NSData dataWithBytes:verts length:sizeof(verts)];
    id<MDLMeshBuffer> vbuf = [alloc newBufferWithData:vdata type:MDLMeshBufferTypeVertex];

    const uint16_t indices[3] = {0, 1, 2};
    NSData *idata = [NSData dataWithBytes:indices length:sizeof(indices)];
    id<MDLMeshBuffer> ibuf = [alloc newBufferWithData:idata type:MDLMeshBufferTypeIndex];

    MDLSubmesh *sub = [[MDLSubmesh alloc] initWithName:@"tri"
                                           indexBuffer:ibuf
                                            indexCount:3
                                             indexType:MDLIndexBitDepthUInt16
                                          geometryType:MDLGeometryTypeTriangles
                                              material:nil];
    CHECK([sub.name isEqualToString:@"tri"]);
    CHECK(sub.indexBuffer == ibuf && sub.indexCount == 3);
    CHECK(sub.indexType == MDLIndexBitDepthUInt16 && sub.geometryType == MDLGeometryTypeTriangles);

    id<MDLMeshBuffer> ibuf32 = [sub indexBufferAsIndexType:MDLIndexBitDepthUInt32];
    CHECK(ibuf32 != nil && ibuf32.length == 12);
    MDLMeshBufferMap *imap = [ibuf32 map];
    const uint32_t *i32 = (const uint32_t *)imap.bytes;
    CHECK(i32[0] == 0 && i32[1] == 1 && i32[2] == 2);

    MDLVertexDescriptor *desc = [[MDLVertexDescriptor alloc] init];
    MDLVertexAttribute *posAttr = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                    format:MDLVertexFormatFloat3
                                                                    offset:0
                                                               bufferIndex:0];
    [desc addOrReplaceAttribute:posAttr];
    [desc setPackedOffsets];
    [desc setPackedStrides];

    MDLMesh *mesh = [[MDLMesh alloc] initWithVertexBuffer:vbuf
                                              vertexCount:3
                                               descriptor:desc
                                                submeshes:@[sub]];
    mesh.name = @"triangleMesh";
    CHECK([mesh.name isEqualToString:@"triangleMesh"]);
    CHECK(mesh.vertexCount == 3);
    CHECK(mesh.vertexBuffers.count == 1);
    CHECK(mesh.submeshes.count == 1);

    MDLAxisAlignedBoundingBox box = mesh.boundingBox;
    CHECK(fabsf(box.minBounds.x - (-1.0f)) < 1e-5f);
    CHECK(fabsf(box.minBounds.y - (-3.0f)) < 1e-5f);
    CHECK(fabsf(box.minBounds.z - (-2.0f)) < 1e-5f);
    CHECK(fabsf(box.maxBounds.x - 3.0f) < 1e-5f);
    CHECK(fabsf(box.maxBounds.y - 4.0f) < 1e-5f);
    CHECK(fabsf(box.maxBounds.z - 2.0f) < 1e-5f);

    MDLVertexAttributeData *attrData = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    CHECK(attrData != nil && attrData.dataStart != NULL);
    CHECK(attrData.stride == 12 && attrData.format == MDLVertexFormatFloat3 && attrData.bufferSize == sizeof(verts));
    const float *readVerts = (const float *)attrData.dataStart;
    CHECK(readVerts[3] == 3.0f && readVerts[4] == 4.0f);
    CHECK([mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeNormal] == nil);
    CHECK([mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition asFormat:MDLVertexFormatFloat2] == nil);

    [mesh release];
    [posAttr release];
    [desc release];
    [sub release];
    [ibuf release];
    [vbuf release];
    [alloc release];
}

int main(void)
{
    @autoreleasepool {
        testConstantsAndTypes();
        testVertexAttributesAndLayouts();
        testVertexDescriptor();
        testMeshBuffersAndAllocators();
        testObjectParentChild();
        testMeshBoundingBox();
        testSubmeshAndMesh();
    }
    if (g_failures == 0) {
        printf("PASS\n");
    }
    return g_failures ? 1 : 0;
}
