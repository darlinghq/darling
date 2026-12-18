// Copyright (C) 2026 Lubos Dolezel
//
// ModelIO reads the meshes of a USD file into MDLMesh objects, builds the tangent basis, and lays the vertex
// data out as a vertex descriptor says. Also checks the mesh buffers, allocator and vertex descriptor classes.
//
// The fixtures are small usda files written for this test (tests/fixtures/modelio-usd). The expected values follow the
// documented ModelIO API and the USD schema (counter-clockwise polygons, fan triangulation of polygons, face-varying
// and vertex interpolation of normals and texture coordinates).
//
//   guest-cc.sh -a x86_64 -o modelio-usd-meshes tests/modelio-usd-meshes.m -fno-objc-arc -framework Foundation -framework ModelIO
//   modelio-usd-meshes tests/fixtures/modelio-usd
//
// Exits 0 if everything passed, 1 on failure.
#import <Foundation/Foundation.h>
#import <ModelIO/ModelIO.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static MDLAsset *loadAsset(NSString *directory, NSString *name)
{
    NSURL *url = [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:name]];
    return [[[MDLAsset alloc] initWithURL:url vertexDescriptor:nil bufferAllocator:nil] autorelease];
}

static MDLMesh *firstMesh(MDLAsset *asset)
{
    return (MDLMesh *) [[asset childObjectsOfClass:[MDLMesh class]] firstObject];
}

static BOOL near(float a, float b)
{
    return a > b - 1e-6f && a < b + 1e-6f;
}

static const float *floatsAt(MDLVertexAttributeData *data, NSUInteger vertex)
{
    return (const float *) ((const char *) data.dataStart + vertex * data.stride);
}

// A new descriptor has unused slots, so the attributes in use are the ones with a format.
static NSUInteger usedAttributes(MDLVertexDescriptor *descriptor)
{
    NSUInteger used = 0;
    for (MDLVertexAttribute *attribute in descriptor.attributes)
        used += attribute.format != MDLVertexFormatInvalid;
    return used;
}

static void testQuad(NSString *directory)
{
    MDLAsset *asset = loadAsset(directory, @"quad.usda");
    CHECK(asset != nil, "quad.usda loads");
    CHECK(asset.count == 1, "one top level object, got %lu", (unsigned long) asset.count);

    MDLObject *root = asset[0];
    CHECK([root.name isEqualToString:@"Root"], "top level object is Root");
    CHECK(![root isKindOfClass:[MDLMesh class]], "the Xform is a plain object");
    CHECK(root.children.count == 1, "Root has one child");
    MDLMesh *mesh = (MDLMesh *) root.children[0];
    CHECK([mesh isKindOfClass:[MDLMesh class]], "the child is a mesh");
    CHECK([mesh.name isEqualToString:@"Quad"], "the mesh is named Quad");
    CHECK(mesh.parent == root, "the mesh knows its parent");
    CHECK(firstMesh(asset) == mesh, "childObjectsOfClass finds the mesh");

    // face-varying normals and texture coordinates: one vertex for each corner
    CHECK(mesh.vertexCount == 4, "four vertices, got %lu", (unsigned long) mesh.vertexCount);
    CHECK(mesh.submeshes.count == 1, "one submesh");
    MDLSubmesh *submesh = mesh.submeshes[0];
    CHECK(submesh.geometryType == MDLGeometryTypeTriangles, "triangles");
    CHECK(submesh.indexCount == 6, "a quad is two triangles, got %lu", (unsigned long) submesh.indexCount);
    CHECK(submesh.indexType == MDLIndexBitDepthUInt32, "32-bit indices");
    CHECK(submesh.indexBuffer.length == 6 * 4, "index buffer length");
    const uint32_t *indices = [submesh.indexBuffer map].bytes;
    static const uint32_t expected[6] = { 0, 1, 2, 0, 2, 3 };
    CHECK(memcmp(indices, expected, sizeof expected) == 0, "fan triangulation 0 1 2, 0 2 3");

    // the default layout: position, normal and texture coordinate interleaved in one buffer
    MDLVertexDescriptor *descriptor = mesh.vertexDescriptor;
    MDLVertexAttribute *position = [descriptor attributeNamed:MDLVertexAttributePosition];
    MDLVertexAttribute *normal = [descriptor attributeNamed:MDLVertexAttributeNormal];
    MDLVertexAttribute *uv = [descriptor attributeNamed:MDLVertexAttributeTextureCoordinate];
    CHECK(position.format == MDLVertexFormatFloat3 && position.offset == 0, "position float3 at 0");
    CHECK(normal.format == MDLVertexFormatFloat3 && normal.offset == 12, "normal float3 at 12");
    CHECK(uv.format == MDLVertexFormatFloat2 && uv.offset == 24, "texture coordinate float2 at 24");
    CHECK(descriptor.layouts[0].stride == 32, "stride 32");
    CHECK(mesh.vertexBuffers.count == 1 && mesh.vertexBuffers[0].length == 4 * 32, "one buffer of four vertices");

    MDLVertexAttributeData *positions = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    MDLVertexAttributeData *normals = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeNormal];
    MDLVertexAttributeData *uvs = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTextureCoordinate];
    CHECK(positions != nil && normals != nil && uvs != nil, "attribute data");
    CHECK(positions.stride == 32 && positions.format == MDLVertexFormatFloat3, "position data layout");
    const float *p2 = floatsAt(positions, 2);
    CHECK(near(p2[0], 1) && near(p2[1], 1) && near(p2[2], 0), "vertex 2 is (1, 1, 0)");
    const float *n3 = floatsAt(normals, 3);
    CHECK(near(n3[0], 0) && near(n3[1], 0) && near(n3[2], 1), "normal (0, 0, 1)");
    const float *t3 = floatsAt(uvs, 3);
    CHECK(near(t3[0], 0) && near(t3[1], 1), "vertex 3 has texture coordinate (0, 1)");

    // the data converted to another format
    MDLVertexAttributeData *halfUVs = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTextureCoordinate
                                                                         asFormat:MDLVertexFormatHalf2];
    CHECK(halfUVs != nil && halfUVs.format == MDLVertexFormatHalf2 && halfUVs.stride == 4, "half texture coordinates");
    const uint16_t *h2 = (const uint16_t *) ((const char *) halfUVs.dataStart + 2 * halfUVs.stride);
    CHECK(h2[0] == 0x3C00 && h2[1] == 0x3C00, "vertex 2 texture coordinate is (1, 1) in half precision");

    // tangent basis: the texture coordinates run along +x and +y, the normal is +z
    [mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
                                       normalAttributeNamed:MDLVertexAttributeNormal
                                      tangentAttributeNamed:MDLVertexAttributeTangent];
    [mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
                                      tangentAttributeNamed:MDLVertexAttributeTangent
                                    bitangentAttributeNamed:MDLVertexAttributeBitangent];
    MDLVertexAttributeData *tangents = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTangent];
    MDLVertexAttributeData *bitangents = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeBitangent];
    CHECK(tangents != nil && bitangents != nil, "tangents and bitangents were added");
    for (NSUInteger v = 0; v < 4 && tangents && bitangents; v++)
    {
        const float *t = floatsAt(tangents, v);
        const float *b = floatsAt(bitangents, v);
        CHECK(near(t[0], 1) && near(t[1], 0) && near(t[2], 0), "tangent %lu is +x", (unsigned long) v);
        CHECK(near(b[0], 0) && near(b[1], 1) && near(b[2], 0), "bitangent %lu is +y", (unsigned long) v);
    }
    CHECK(positions != nil && near(floatsAt([mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition], 2)[0], 1),
          "the original attributes survive");

    // a new vertex descriptor lays the data out again, converting the formats
    MDLVertexDescriptor *layout = [[[MDLVertexDescriptor alloc] init] autorelease];
    [layout addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition format:MDLVertexFormatFloat3 offset:0 bufferIndex:0] autorelease]];
    [layout addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeTextureCoordinate format:MDLVertexFormatHalf2 offset:12 bufferIndex:0] autorelease]];
    [layout addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeNormal format:MDLVertexFormatHalf3 offset:16 bufferIndex:0] autorelease]];
    [layout addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeBitangent format:MDLVertexFormatFloat3 offset:0 bufferIndex:1] autorelease]];
    layout.layouts[0].stride = 24;
    layout.layouts[1].stride = 12;
    mesh.vertexDescriptor = layout;

    CHECK(mesh.vertexBuffers.count == 2, "two buffers after the re-layout");
    CHECK(mesh.vertexBuffers[0].length == 4 * 24 && mesh.vertexBuffers[1].length == 4 * 12, "buffer sizes follow the strides");
    CHECK(mesh.vertexCount == 4, "same vertex count");
    CHECK([mesh.vertexDescriptor attributeNamed:MDLVertexAttributeTangent] == nil, "attributes outside the descriptor are gone");
    const char *first = [mesh.vertexBuffers[0] map].bytes;
    const float *relaidPosition = (const float *) (first + 2 * 24);
    CHECK(near(relaidPosition[0], 1) && near(relaidPosition[1], 1), "position of vertex 2 is kept");
    const uint16_t *relaidUV = (const uint16_t *) (first + 2 * 24 + 12);
    CHECK(relaidUV[0] == 0x3C00 && relaidUV[1] == 0x3C00, "texture coordinate is half precision");
    const uint16_t *relaidNormal = (const uint16_t *) (first + 2 * 24 + 16);
    CHECK(relaidNormal[0] == 0 && relaidNormal[1] == 0 && relaidNormal[2] == 0x3C00, "normal is half precision (0, 0, 1)");
    const float *relaidBitangent = (const float *) ((const char *) [mesh.vertexBuffers[1] map].bytes + 2 * 12);
    CHECK(near(relaidBitangent[0], 0) && near(relaidBitangent[1], 1) && near(relaidBitangent[2], 0), "bitangent in its own buffer");
    CHECK(mesh.submeshes.count == 1 && mesh.submeshes[0].indexCount == 6, "submeshes are untouched");
}

static void testBent(NSString *directory)
{
    MDLAsset *asset = loadAsset(directory, @"bent.usda");
    CHECK(asset != nil, "bent.usda loads");
    MDLMesh *mesh = firstMesh(asset);
    CHECK(mesh != nil && asset.count == 1 && asset[0] == mesh, "the mesh is a top level object");
    // the two triangles share two points, but with different normals, so those points are two vertices each
    CHECK(mesh.vertexCount == 6, "six vertices, got %lu", (unsigned long) mesh.vertexCount);
    const uint32_t *indices = [mesh.submeshes[0].indexBuffer map].bytes;
    static const uint32_t expected[6] = { 0, 1, 2, 3, 4, 5 };
    CHECK(mesh.submeshes[0].indexCount == 6 && memcmp(indices, expected, sizeof expected) == 0, "indices 0 to 5");
    CHECK([mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTextureCoordinate] == nil, "no texture coordinates");
    MDLVertexAttributeData *normals = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeNormal];
    CHECK(near(floatsAt(normals, 0)[2], 1) && near(floatsAt(normals, 3)[1], 1), "each corner keeps its normal");
    MDLVertexAttributeData *positions = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributePosition];
    CHECK(near(floatsAt(positions, 0)[0], floatsAt(positions, 3)[0]) && near(floatsAt(positions, 0)[1], floatsAt(positions, 3)[1]),
          "vertices 0 and 3 are at the same point");
}

static void testVertexInterpolation(NSString *directory)
{
    MDLAsset *asset = loadAsset(directory, @"vertex.usda");
    MDLMesh *mesh = firstMesh(asset);
    CHECK(mesh != nil, "vertex.usda loads");
    // per-point normals and texture coordinates: the pentagon keeps its five vertices
    CHECK(mesh.vertexCount == 5, "five vertices, got %lu", (unsigned long) mesh.vertexCount);
    MDLSubmesh *submesh = mesh.submeshes[0];
    CHECK(submesh.indexCount == 9, "a pentagon is three triangles, got %lu", (unsigned long) submesh.indexCount);
    const uint32_t *indices = [submesh.indexBuffer map].bytes;
    static const uint32_t expected[9] = { 0, 1, 2, 0, 2, 3, 0, 3, 4 };
    CHECK(memcmp(indices, expected, sizeof expected) == 0, "fan around the first corner");
    // the first texCoord2f primvar is the texture coordinate, whatever its name
    MDLVertexAttributeData *uvs = [mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTextureCoordinate];
    CHECK(uvs != nil && near(floatsAt(uvs, 3)[0], 0.5f) && near(floatsAt(uvs, 3)[1], 1), "texture coordinate of vertex 3");
}

static void testFailures(NSString *directory)
{
    MDLAsset *missing = loadAsset(directory, @"does-not-exist.usda");
    CHECK(missing == nil, "a missing file gives no asset");
    NSString *text = [NSTemporaryDirectory() stringByAppendingPathComponent:@"modelio-usd-meshes-not-usd.txt"];
    [@"not a model" writeToFile:text atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    MDLAsset *unsupported = [[[MDLAsset alloc] initWithURL:[NSURL fileURLWithPath:text] vertexDescriptor:nil bufferAllocator:nil] autorelease];
    CHECK(unsupported == nil, "an unsupported extension gives no asset");
    [[NSFileManager defaultManager] removeItemAtPath:text error:NULL];

    NSString *garbage = [NSTemporaryDirectory() stringByAppendingPathComponent:@"modelio-usd-meshes-garbage.usdc"];
    [@"PXR-USDC but not really" writeToFile:garbage atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    MDLAsset *broken = [[[MDLAsset alloc] initWithURL:[NSURL fileURLWithPath:garbage] vertexDescriptor:nil bufferAllocator:nil] autorelease];
    CHECK(broken == nil, "a damaged file gives no asset");
    [[NSFileManager defaultManager] removeItemAtPath:garbage error:NULL];

    CHECK([MDLAsset canImportFileExtension:@"usdc"] && [MDLAsset canImportFileExtension:@"USDZ"], "usd file extensions can be imported");
    CHECK(![MDLAsset canImportFileExtension:@"txt"], "text cannot be imported");
}

static void testBuffers(void)
{
    MDLMeshBufferDataAllocator *allocator = [[[MDLMeshBufferDataAllocator alloc] init] autorelease];
    id<MDLMeshBuffer> buffer = [allocator newBuffer:16 type:MDLMeshBufferTypeVertex];
    CHECK(buffer.length == 16 && buffer.type == MDLMeshBufferTypeVertex, "new buffer");
    const uint8_t *zero = [buffer map].bytes;
    BOOL allZero = YES;
    for (int i = 0; i < 16; i++)
        allZero = allZero && zero[i] == 0;
    CHECK(allZero, "a new buffer is zeroed");

    uint8_t bytes[4] = { 1, 2, 3, 4 };
    [buffer fillData:[NSData dataWithBytes:bytes length:4] offset:12];
    const uint8_t *filled = [buffer map].bytes;
    CHECK(filled[12] == 1 && filled[15] == 4 && filled[11] == 0, "fillData writes at the offset");
    [buffer fillData:[NSData dataWithBytes:bytes length:4] offset:14];
    CHECK(filled[14] == 1 && filled[15] == 2 && buffer.length == 16, "data past the end is dropped");

    id<MDLMeshBuffer> withData = [allocator newBufferWithData:[NSData dataWithBytes:bytes length:4] type:MDLMeshBufferTypeIndex];
    CHECK(withData.length == 4 && ((const uint8_t *) [withData map].bytes)[2] == 3, "buffer from data");
    id<MDLMeshBuffer> copy = [[(id) withData copy] autorelease];
    ((uint8_t *) [withData map].bytes)[0] = 9;
    CHECK(((const uint8_t *) [copy map].bytes)[0] == 1, "a copy does not share the bytes");
    [buffer release];
    [withData release];

    // the descriptor
    MDLVertexDescriptor *descriptor = [[[MDLVertexDescriptor alloc] init] autorelease];
    [descriptor addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition format:MDLVertexFormatFloat3 offset:0 bufferIndex:0] autorelease]];
    [descriptor addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeNormal format:MDLVertexFormatHalf4 offset:0 bufferIndex:0] autorelease]];
    [descriptor addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeTextureCoordinate format:MDLVertexFormatFloat2 offset:0 bufferIndex:1] autorelease]];
    [descriptor setPackedOffsets];
    [descriptor setPackedStrides];
    CHECK([descriptor attributeNamed:MDLVertexAttributeNormal].offset == 12, "packed offset after a float3");
    CHECK([descriptor attributeNamed:MDLVertexAttributeTextureCoordinate].offset == 0, "second buffer starts at 0");
    CHECK(descriptor.layouts[0].stride == 20 && descriptor.layouts[1].stride == 8, "packed strides");

    MDLVertexDescriptor *copyOfDescriptor = [[descriptor copy] autorelease];
    [copyOfDescriptor attributeNamed:MDLVertexAttributePosition].offset = 100;
    CHECK([descriptor attributeNamed:MDLVertexAttributePosition].offset == 0, "a descriptor copy is deep");
    [descriptor addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributeNormal format:MDLVertexFormatFloat3 offset:4 bufferIndex:0] autorelease]];
    CHECK(usedAttributes(descriptor) == 3 && [descriptor attributeNamed:MDLVertexAttributeNormal].format == MDLVertexFormatFloat3, "replacing keeps the count");
    [descriptor removeAttributeNamed:MDLVertexAttributeNormal];
    CHECK(usedAttributes(descriptor) == 2 && [descriptor attributeNamed:MDLVertexAttributeNormal] == nil, "removed");

    // a mesh built by hand, one triangle with 16-bit indices
    float vertices[9] = { 0, 0, 0, 1, 0, 0, 0, 1, 0 };
    uint16_t triangle[3] = { 0, 1, 2 };
    id<MDLMeshBuffer> vertexBuffer = [allocator newBufferWithData:[NSData dataWithBytes:vertices length:sizeof vertices] type:MDLMeshBufferTypeVertex];
    id<MDLMeshBuffer> indexBuffer = [allocator newBufferWithData:[NSData dataWithBytes:triangle length:sizeof triangle] type:MDLMeshBufferTypeIndex];
    MDLSubmesh *submesh = [[[MDLSubmesh alloc] initWithIndexBuffer:indexBuffer indexCount:3 indexType:MDLIndexBitDepthUInt16
                                                       geometryType:MDLGeometryTypeTriangles material:nil] autorelease];
    MDLVertexDescriptor *handDescriptor = [[[MDLVertexDescriptor alloc] init] autorelease];
    [handDescriptor addOrReplaceAttribute:[[[MDLVertexAttribute alloc] initWithName:MDLVertexAttributePosition format:MDLVertexFormatFloat3 offset:0 bufferIndex:0] autorelease]];
    handDescriptor.layouts[0].stride = 12;
    MDLMesh *mesh = [[[MDLMesh alloc] initWithVertexBuffer:vertexBuffer vertexCount:3 descriptor:handDescriptor submeshes:@[submesh]] autorelease];
    [vertexBuffer release];
    [indexBuffer release];
    CHECK(mesh.vertexCount == 3 && mesh.submeshes.count == 1 && mesh.vertexBuffers.count == 1, "hand-built mesh");
    // a mesh without texture coordinates gets no tangents
    [mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate normalAttributeNamed:MDLVertexAttributeNormal tangentAttributeNamed:MDLVertexAttributeTangent];
    CHECK([mesh vertexAttributeDataForAttributeNamed:MDLVertexAttributeTangent] == nil, "no tangents without the inputs");
    MDLObject *parent = [[[MDLObject alloc] init] autorelease];
    [parent addChild:mesh];
    CHECK(parent.children.count == 1 && mesh.parent == parent, "addChild sets the parent");
}

int main(int argc, char **argv)
{
    @autoreleasepool
    {
        if (argc < 2)
        {
            printf("usage: %s <fixtures directory>\n", argv[0]);
            return 1;
        }
        NSString *directory = [NSString stringWithUTF8String:argv[1]];
        testBuffers();
        testQuad(directory);
        testBent(directory);
        testVertexInterpolation(directory);
        testFailures(directory);
    }
    if (failures == 0)
        printf("PASS\n");
    return failures ? 1 : 0;
}
