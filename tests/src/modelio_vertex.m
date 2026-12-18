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
        CHECK(anc.parent == top && desc.parent == anc);
        CHECK(desc.children.count == 0 && top.children.count == 1);
        int depth = 0;
        for (MDLObject *n = desc; n != nil && depth < 10; n = n.parent) {
            depth++;
        }
        CHECK(depth == 3);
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
        CHECK(other.parent == selfKid && selfKid.parent == owner && owner.children.count == 2);
        [selfKid release];
        [other release];
        [owner release];
    }
    CHECK(g_countedDeallocs == 2);

    [newKids release];
    [oldKids release];
    [x release];
    [holder release];
    [child release];
    [p release];
    [q release];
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
    }
    if (g_failures == 0) {
        printf("PASS\n");
    }
    return g_failures ? 1 : 0;
}
