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

    // The descriptor stores copies: equal values, distinct objects.
    CHECK([[desc attributeNamed:MDLVertexAttributePosition] isEqual:pos]);
    CHECK([desc attributeNamed:MDLVertexAttributePosition] != pos);
    CHECK([[desc attributeNamed:MDLVertexAttributeTextureCoordinate] isEqual:uv]);

    MDLVertexAttribute *pos2 = [[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition
                                                                 format:MDLVertexFormatFloat4
                                                                 offset:0
                                                            bufferIndex:0];
    [desc addOrReplaceAttribute:pos2];
    CHECK([[desc attributeNamed:MDLVertexAttributePosition] isEqual:pos2]);
    CHECK([desc.attributes[0] isEqual:pos2]);
    pos2.offset = 77;
    CHECK([desc attributeNamed:MDLVertexAttributePosition].offset == 0);

    [desc setPackedOffsets];
    [desc setPackedStrides];
    CHECK([desc attributeNamed:MDLVertexAttributePosition].offset == 0);
    CHECK([desc attributeNamed:MDLVertexAttributeNormal].offset == 16);
    CHECK([desc attributeNamed:MDLVertexAttributeColor].offset == 20);
    CHECK([desc attributeNamed:MDLVertexAttributeTangent].offset == 24);
    CHECK([desc attributeNamed:MDLVertexAttributeTextureCoordinate].offset == 0);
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

static void testDescriptorInvalidEntries(void)
{
    MDLVertexDescriptor *desc = [[MDLVertexDescriptor alloc] init];
    MDLVertexAttribute *unset = [[MDLVertexAttribute alloc] initWithName:@"x"
                                                                  format:MDLVertexFormatInvalid
                                                                  offset:0
                                                             bufferIndex:0];
    [desc addOrReplaceAttribute:unset];
    CHECK([desc attributeNamed:@"x"] == nil);
    MDLVertexAttribute *live = [[MDLVertexAttribute alloc] initWithName:@"x"
                                                                 format:MDLVertexFormatFloat2
                                                                 offset:0
                                                            bufferIndex:0];
    [desc addOrReplaceAttribute:live];
    CHECK([desc attributeNamed:@"x"].format == MDLVertexFormatFloat2);
    live.format = MDLVertexFormatFloat3;
    [desc addOrReplaceAttribute:live];
    CHECK([desc attributeNamed:@"x"].format == MDLVertexFormatFloat3);
    [desc removeAttributeNamed:@"x"];
    CHECK([desc attributeNamed:@"x"] == nil);
    CHECK(desc.attributes.count == 31);

    // An attribute of the same name at another time is a different attribute
    MDLVertexAttribute *timed = [[MDLVertexAttribute alloc] initWithName:@"y" format:MDLVertexFormatFloat offset:0 bufferIndex:0];
    [desc addOrReplaceAttribute:timed];
    timed.time = 1.0;
    timed.format = MDLVertexFormatFloat2;
    [desc addOrReplaceAttribute:timed];
    NSUInteger ys = 0;
    for (MDLVertexAttribute *a in desc.attributes)
        ys += [a.name isEqualToString:@"y"];
    CHECK(ys == 2);
    timed.format = MDLVertexFormatFloat3;
    [desc addOrReplaceAttribute:timed];
    ys = 0;
    for (MDLVertexAttribute *a in desc.attributes)
        ys += [a.name isEqualToString:@"y"];
    CHECK(ys == 2);
    [timed release];
    [unset release];
    [live release];
    [desc release];
}

static void testObjectParentChild(void)
{
    MDLObject *parent = [[MDLObject alloc] init];
    MDLObject *a = [[MDLObject alloc] init];
    MDLObject *b = [[MDLObject alloc] init];
    CHECK(parent.children.count == 0);

    [parent addChild:nil];
    [parent addChild:parent];
    CHECK(parent.children.count == 0 && parent.parent == nil);

    [parent addChild:a];
    CHECK(parent.children.count == 1);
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

static int g_countedDeallocs = 0;

@interface MDLCountedObject : MDLObject
@end
@implementation MDLCountedObject
- (void)dealloc
{
    g_countedDeallocs++;
    [super dealloc];
}
@end

// A container that notes what addChild: puts into it.
@interface CountingContainer : MDLObjectContainer
@property (nonatomic) int added;
@end
@implementation CountingContainer
- (void)addObject:(MDLObject *)object
{
    self.added++;
    [super addObject:object];
}
@end

// Containers hold the only retain of these children, so removal must not free them mid-call.
static void testObjectOwnershipEdgeCases(void)
{
    MDLObject *p = [[MDLObject alloc] init];
    MDLObject *q = [[MDLObject alloc] init];
    g_countedDeallocs = 0;
    @autoreleasepool {
        MDLObject *c = [[MDLCountedObject alloc] init];
        [p addChild:c];
        [c release];
        // Re-adding removes the container's only retain; the child must survive the call.
        [p addChild:p.children[0]];
        CHECK(g_countedDeallocs == 0);
    }
    CHECK(g_countedDeallocs == 0);
    CHECK(p.children.count == 1 && p.children[0].parent == p);

    [q addChild:p.children[0]];
    CHECK(p.children.count == 0 && q.children.count == 1 && q.children[0].parent == q);

    // Cycles are rejected.
    MDLObject *child = [q.children[0] retain];
    [child addChild:q];
    CHECK(q.parent == nil && child.children.count == 0);
    MDLObject *grand = [[MDLObject alloc] init];
    [child addChild:grand];
    [grand addChild:q];
    CHECK(q.parent == nil && grand.children.count == 0);
    [grand release];

    // setChildren: moves parent ownership between containers.
    id<MDLObjectContainerComponent> oldKids = [q.children retain];
    MDLObject *x = [[MDLObject alloc] init];
    MDLObject *holder = [[MDLObject alloc] init];
    [holder addChild:x];
    id<MDLObjectContainerComponent> newKids = [holder.children retain];
    q.children = newKids;
    CHECK(q.children == newKids);
    CHECK(child.parent == nil && x.parent == q);
    q.children = nil;
    CHECK(x.parent == nil);

    // setChildren: refuses self and ancestors and does not keep them in the container, so the
    // parent chain stays finite and nothing is retained in a cycle. Every object must dealloc.
    g_countedDeallocs = 0;
    @autoreleasepool {
        MDLObject *anc = [[MDLCountedObject alloc] init];
        MDLObject *desc = [[MDLCountedObject alloc] init];
        MDLObject *top = [[MDLCountedObject alloc] init];
        [anc addChild:desc];
        [top addChild:anc];
        desc.children = top.children;
        CHECK(desc.parent == anc && anc.parent == nil);
        CHECK(desc.children == top.children && desc.children.count == 0);
        int depth = 0;
        for (MDLObject *n = desc; n != nil && depth < 10; n = n.parent) {
            depth++;
        }
        CHECK(depth == 2);
        [top release];
        [desc release];
        [anc release];
    }
    CHECK(g_countedDeallocs == 3);

    // Passing the object's own container entry through setChildren: drops it too.
    g_countedDeallocs = 0;
    @autoreleasepool {
        MDLObject *selfKid = [[MDLCountedObject alloc] init];
        MDLObject *other = [[MDLCountedObject alloc] init];
        MDLObject *owner = [[MDLObject alloc] init];
        [owner addChild:selfKid];
        [owner addChild:other];
        selfKid.children = owner.children;
        CHECK(selfKid.children.count == 1 && selfKid.children[0] == other);
        CHECK(other.parent == selfKid && selfKid.parent == nil && selfKid.children == owner.children);
        [selfKid release];
        [other release];
        [owner release];
    }
    CHECK(g_countedDeallocs == 2);

    // setChildren: takes the children away from their previous parents and keeps the container it is given
    MDLObject *mover = [[MDLObject alloc] init];
    MDLObject *source = [[MDLObject alloc] init];
    MDLObject *member = [[MDLObject alloc] init];
    [source addChild:member];
    MDLObjectContainer *standalone = [[MDLObjectContainer alloc] init];
    [standalone addObject:member];
    mover.children = standalone;
    CHECK(mover.children == standalone && source.children.count == 0 && member.parent == mover);

    // addChild: goes through the container that was installed
    CountingContainer *counting = [[CountingContainer alloc] init];
    MDLObject *host = [[MDLObject alloc] init];
    host.children = counting;
    MDLObject *extra = [[MDLObject alloc] init];
    [host addChild:extra];
    CHECK(host.children == counting && counting.added == 1 && counting.count == 1 && extra.parent == host);
    [extra release];
    [host release];
    [counting release];
    [member release];
    [standalone release];
    [source release];
    [mover release];

    [newKids release];
    [oldKids release];
    [x release];
    [holder release];
    [child release];
    [p release];
    [q release];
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
    id<MDLMeshBufferZone> zone1 = [alloc1 newZone:128];
    id<MDLMeshBufferZone> zone2 = [alloc1 newZoneForBuffersWithSize:@[@16, @32]
                                                            andType:@[@(MDLMeshBufferTypeVertex), @(MDLMeshBufferTypeIndex)]];
    CHECK(zone1.capacity == 128 && zone1.allocator == alloc1);
    CHECK(zone2.capacity == 48 && zone2.allocator == alloc1);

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
}

static void testBufferEdgeCases(void)
{
    MDLMeshBufferDataAllocator *alloc = [[MDLMeshBufferDataAllocator alloc] init];
    const uint8_t seed[4] = {1, 2, 3, 4};
    NSData *seedData = [NSData dataWithBytes:seed length:sizeof(seed)];
    const uint8_t src[4] = {9, 9, 9, 9};
    NSData *srcData = [NSData dataWithBytes:src length:sizeof(src)];

    MDLMeshBufferData *buf = [[MDLMeshBufferData alloc] initWithType:MDLMeshBufferTypeVertex data:seedData];
    const uint8_t *bytes = (const uint8_t *)buf.data.bytes;

    // Offsets at or past the end, including values that would wrap offset + length, are no-ops.
    [buf fillData:srcData offset:4];
    [buf fillData:srcData offset:100];
    [buf fillData:srcData offset:NSUIntegerMax];
    [buf fillData:srcData offset:NSUIntegerMax - 1];
    [buf fillData:nil offset:0];
    [buf fillData:[NSData data] offset:0];
    CHECK(buf.length == 4 && memcmp(bytes, seed, 4) == 0);

    // Oversize data is clamped to the space after the offset.
    [buf fillData:srcData offset:2];
    CHECK(buf.length == 4 && bytes[0] == 1 && bytes[1] == 2 && bytes[2] == 9 && bytes[3] == 9);
    NSMutableData *big = [NSMutableData dataWithLength:64];
    memset([big mutableBytes], 7, 64);
    [buf fillData:big offset:0];
    CHECK(buf.length == 4 && bytes[0] == 7 && bytes[3] == 7);

    // A map keeps the storage valid after the buffer is released.
    [buf fillData:seedData offset:0];
    MDLMeshBufferMap *map = [[buf map] retain];
    [buf release];
    const uint8_t *mapped = (const uint8_t *)map.bytes;
    CHECK(mapped != NULL && mapped[0] == 1 && mapped[1] == 2 && mapped[2] == 3 && mapped[3] == 4);
    [map release];

    // Zone allocation with initial data.
    id<MDLMeshBufferZone> zone = [alloc newZone:64];
    id<MDLMeshBuffer> zbuf = [alloc newBufferFromZone:zone data:seedData type:MDLMeshBufferTypeIndex];
    CHECK(zbuf != nil && zbuf.zone == zone && zbuf.length == 4 && zbuf.type == MDLMeshBufferTypeIndex);
    CHECK(((const uint8_t *)[zbuf map].bytes)[3] == 4);
    id<MDLMeshBuffer> zempty = [alloc newBufferFromZone:zone data:nil type:MDLMeshBufferTypeVertex];
    CHECK(zempty != nil && zempty.length == 0);

    MDLMeshBufferDataAllocator *foreign = [[MDLMeshBufferDataAllocator alloc] init];
    CHECK([foreign newBufferFromZone:zone data:seedData type:MDLMeshBufferTypeIndex] == nil);
    [foreign release];

    // Zone sizes that overflow NSUInteger give the largest capacity, not a wrapped-around one.
    id<MDLMeshBufferZone> overflow = [alloc newZoneForBuffersWithSize:@[@(NSUIntegerMax), @2]
                                                              andType:@[@(MDLMeshBufferTypeVertex), @(MDLMeshBufferTypeIndex)]];
    CHECK(overflow != nil && overflow.capacity == NSUIntegerMax);
    id<MDLMeshBufferZone> maxZone = [alloc newZoneForBuffersWithSize:@[@(NSUIntegerMax)] andType:nil];
    CHECK(maxZone != nil && maxZone.capacity == NSUIntegerMax);

    [overflow release];
    [maxZone release];
    [zempty release];
    [zbuf release];
    [zone release];
    [alloc release];
}

static void testSubmeshNilIndexBuffer(void)
{
    MDLSubmesh *empty = [[MDLSubmesh alloc] initWithName:@"e"
                                             indexBuffer:nil
                                              indexCount:0
                                               indexType:MDLIndexBitDepthUInt16
                                            geometryType:MDLGeometryTypeTriangles
                                                material:nil];
    MDLSubmesh *conv = [[MDLSubmesh alloc] initWithMDLSubmesh:empty
                                                    indexType:MDLIndexBitDepthUInt32
                                                 geometryType:MDLGeometryTypeTriangles];
    CHECK(conv != nil && conv.indexCount == 0 && conv.indexType == MDLIndexBitDepthUInt32);
    [conv release];

    // Claims indices but has no buffer: conversion must fail, not crash.
    MDLSubmesh *broken = [[MDLSubmesh alloc] initWithName:@"b"
                                              indexBuffer:nil
                                               indexCount:3
                                                indexType:MDLIndexBitDepthUInt16
                                             geometryType:MDLGeometryTypeTriangles
                                                 material:nil];
    CHECK([broken indexBufferAsIndexType:MDLIndexBitDepthUInt32] == nil);
    MDLSubmesh *bad = [[MDLSubmesh alloc] initWithMDLSubmesh:broken
                                                   indexType:MDLIndexBitDepthUInt32
                                                geometryType:MDLGeometryTypeTriangles];
    CHECK(bad == nil);
    [broken release];
    [empty release];
}

static MDLSubmesh *newSubmesh(MDLMeshBufferDataAllocator *alloc, const void *bytes, NSUInteger length,
                               NSUInteger count, MDLIndexBitDepth type, MDLGeometryType geometry)
{
    id<MDLMeshBuffer> buf = [alloc newBufferWithData:[NSData dataWithBytes:bytes length:length]
                                                type:MDLMeshBufferTypeIndex];
    MDLSubmesh *sub = [[MDLSubmesh alloc] initWithName:@"s"
                                           indexBuffer:buf
                                            indexCount:count
                                             indexType:type
                                          geometryType:geometry
                                              material:nil];
    [buf release];
    return sub;
}

static void testSubmeshIndexConversion(void)
{
    MDLMeshBufferDataAllocator *alloc = [[MDLMeshBufferDataAllocator alloc] init];

    const uint16_t i16[4] = {0, 1, 200, 255};
    MDLSubmesh *s16 = newSubmesh(alloc, i16, sizeof(i16), 4, MDLIndexBitDepthUInt16, MDLGeometryTypeTriangles);

    MDLSubmesh *widened = [[MDLSubmesh alloc] initWithMDLSubmesh:s16
                                                       indexType:MDLIndexBitDepthUInt32
                                                    geometryType:MDLGeometryTypeTriangles];
    CHECK(widened != nil && widened.indexType == MDLIndexBitDepthUInt32 && widened.indexCount == 4);
    CHECK(widened.indexCount * 4 == widened.indexBuffer.length);
    CHECK(widened.geometryType == MDLGeometryTypeTriangles && [widened.name isEqualToString:@"s"]);
    CHECK(widened.indexBuffer.length == 16);
    const uint32_t *w = (const uint32_t *)[widened.indexBuffer map].bytes;
    CHECK(w[0] == 0 && w[1] == 1 && w[2] == 200 && w[3] == 255);
    [widened release];

    // 16 -> 8 bit succeeds when every value fits.
    MDLSubmesh *narrowed = [[MDLSubmesh alloc] initWithMDLSubmesh:s16
                                                        indexType:MDLIndexBitDepthUInt8
                                                     geometryType:MDLGeometryTypeTriangles];
    CHECK(narrowed != nil && narrowed.indexType == MDLIndexBitDepthUInt8 && narrowed.indexBuffer.length == 4);
    const uint8_t *n = (const uint8_t *)[narrowed.indexBuffer map].bytes;
    CHECK(n[0] == 0 && n[1] == 1 && n[2] == 200 && n[3] == 255);

    // 8 -> 16 bit from the narrowed copy.
    MDLSubmesh *rewidened = [[MDLSubmesh alloc] initWithMDLSubmesh:narrowed
                                                         indexType:MDLIndexBitDepthUInt16
                                                      geometryType:MDLGeometryTypeTriangles];
    CHECK(rewidened != nil && rewidened.indexBuffer.length == 8);
    const uint16_t *r = (const uint16_t *)[rewidened.indexBuffer map].bytes;
    CHECK(r[2] == 200 && r[3] == 255);
    [rewidened release];
    [narrowed release];

    // Same index type shares the buffer.
    MDLSubmesh *same = [[MDLSubmesh alloc] initWithMDLSubmesh:s16
                                                    indexType:MDLIndexBitDepthUInt16
                                                 geometryType:MDLGeometryTypeTriangles];
    CHECK(same != nil && same.indexBuffer == s16.indexBuffer);
    [same release];

    // A count that claims more indices than the buffer holds is cut to what is there.
    const uint16_t short16[2] = {7, 9};
    MDLSubmesh *sshort = newSubmesh(alloc, short16, sizeof(short16), 5, MDLIndexBitDepthUInt16, MDLGeometryTypeTriangles);
    MDLSubmesh *cut = [[MDLSubmesh alloc] initWithMDLSubmesh:sshort
                                                   indexType:MDLIndexBitDepthUInt32
                                                geometryType:MDLGeometryTypeTriangles];
    CHECK(cut != nil && cut.indexCount == 2 && cut.indexBuffer.length == 8);
    [cut release];
    [sshort release];

    // A different geometry type is unsupported.
    MDLSubmesh *lines = [[MDLSubmesh alloc] initWithMDLSubmesh:s16
                                                     indexType:MDLIndexBitDepthUInt16
                                                  geometryType:MDLGeometryTypeLines];
    CHECK(lines == nil);

    // Narrowing a value that does not fit is rejected, not truncated.
    const uint16_t big16[3] = {1, 256, 2};
    MDLSubmesh *sbig16 = newSubmesh(alloc, big16, sizeof(big16), 3, MDLIndexBitDepthUInt16, MDLGeometryTypeTriangles);
    CHECK([sbig16 indexBufferAsIndexType:MDLIndexBitDepthUInt8] == nil);
    MDLSubmesh *rejected8 = [[MDLSubmesh alloc] initWithMDLSubmesh:sbig16
                                                         indexType:MDLIndexBitDepthUInt8
                                                      geometryType:MDLGeometryTypeTriangles];
    CHECK(rejected8 == nil);
    CHECK([sbig16 indexBufferAsIndexType:MDLIndexBitDepthUInt32] != nil);

    const uint32_t big32[2] = {70000, 3};
    MDLSubmesh *sbig32 = newSubmesh(alloc, big32, sizeof(big32), 2, MDLIndexBitDepthUInt32, MDLGeometryTypeTriangles);
    CHECK([sbig32 indexBufferAsIndexType:MDLIndexBitDepthUInt16] == nil);
    CHECK([sbig32 indexBufferAsIndexType:MDLIndexBitDepthUInt8] == nil);
    const uint32_t ok32[2] = {65535, 3};
    MDLSubmesh *sok32 = newSubmesh(alloc, ok32, sizeof(ok32), 2, MDLIndexBitDepthUInt32, MDLGeometryTypeTriangles);
    id<MDLMeshBuffer> ok16 = [sok32 indexBufferAsIndexType:MDLIndexBitDepthUInt16];
    CHECK(ok16 != nil && ((const uint16_t *)[ok16 map].bytes)[0] == 65535);

    [sok32 release];
    [sbig32 release];
    [sbig16 release];
    [s16 release];
    [alloc release];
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

static BOOL boxIsInvalid(MDLAxisAlignedBoundingBox box)
{
    return box.maxBounds.x < box.minBounds.x && box.maxBounds.y < box.minBounds.y && box.maxBounds.z < box.minBounds.z;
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
    MDLVertexDescriptor *hdesc = positionDescriptor(MDLVertexFormatHalf3);
    MDLMesh *halfMesh = [[MDLMesh alloc] initWithVertexBuffer:hb vertexCount:2 descriptor:hdesc submeshes:nil];
    CHECK(boxEquals(halfMesh.boundingBox, 1, -2, -1, 4, 0, 0.5f));

    // Without a position attribute, or without vertices, the bounds are invalid: maxBounds below minBounds.
    MDLVertexDescriptor *none = [[MDLVertexDescriptor alloc] init];
    MDLMesh *noPosition = [[MDLMesh alloc] initWithVertexBuffer:b1 vertexCount:2 descriptor:none submeshes:nil];
    CHECK(boxIsInvalid(noPosition.boundingBox));
    MDLMesh *noVertices = [[MDLMesh alloc] initWithVertexBuffer:b1 vertexCount:0 descriptor:fdesc submeshes:nil];
    CHECK(boxIsInvalid(noVertices.boundingBox));

    // A vertex count beyond the buffer only counts the vertices that are there.
    MDLMesh *tooMany = [[MDLMesh alloc] initWithVertexBuffer:b1 vertexCount:100 descriptor:fdesc submeshes:nil];
    CHECK(boxEquals(tooMany.boundingBox, 0, 0, 0, 1, 2, 3));

    [tooMany release];
    [noVertices release];
    [noPosition release];
    [none release];
    [halfMesh release];
    [mesh release];
    [fdesc release];
    [hdesc release];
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
    // Another format is a packed converted copy
    MDLVertexAttributeData *converted = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition
                                                                          asFormat:MDLVertexFormatFloat2];
    CHECK(converted != nil && converted.stride == 8 && converted.format == MDLVertexFormatFloat2);
    const float *xy = (const float *)converted.dataStart;
    CHECK(xy[2] == 3.0f && xy[3] == 4.0f && xy[4] == 0.5f && xy[5] == -3.0f);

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
        testDescriptorInvalidEntries();
        testObjectParentChild();
        testObjectOwnershipEdgeCases();
        testMeshBuffersAndAllocators();
        testBufferEdgeCases();
        testSubmeshNilIndexBuffer();
        testSubmeshIndexConversion();
        testMeshBoundingBox();
        testSubmeshAndMesh();
    }
    if (g_failures == 0) {
        printf("PASS\n");
    }
    return g_failures ? 1 : 0;
}
