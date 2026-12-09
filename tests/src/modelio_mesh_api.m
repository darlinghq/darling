// CFLAGS: -framework Foundation -framework ModelIO
// Copyright (C) 2026 Lubos Dolezel
//
// The declarations of the ModelIO mesh API that code which draws meshes is written against: the classes and
// properties of MDLMesh, MDLSubmesh, MDLObject, MDLVertexDescriptor and friends, the mesh buffer protocols and the
// values of the public enumerations. Darling has no importer, so no mesh can be created; this compiles the
// declarations and checks the values (those of the macOS header), the classes and the protocols.
#import <Foundation/Foundation.h>
#import <ModelIO/ModelIO.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

// Never called: it only has to compile.
static void declarations(MDLAsset *asset, MDLMesh *mesh, id<MDLMeshBufferAllocator> allocator) {
	MDLAsset *loaded = [[MDLAsset alloc] initWithURL:[NSURL fileURLWithPath:@"/x"] vertexDescriptor:nil bufferAllocator:allocator];
	for (MDLObject *object in loaded) {
		for (MDLObject *child in object.children)
			(void)child;
		NSString *name = object.name;
		(void)name;
	}
	MDLVertexDescriptor *descriptor = mesh.vertexDescriptor;
	descriptor.attributes[0].name = MDLVertexAttributePosition;
	descriptor.attributes[1].format = MDLVertexFormatFloat3;
	descriptor.attributes[1].offset = 12;
	descriptor.attributes[1].bufferIndex = 0;
	descriptor.layouts[0].stride = 32;
	mesh.vertexDescriptor = descriptor;
	[mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
	                                   normalAttributeNamed:MDLVertexAttributeNormal
	                                  tangentAttributeNamed:MDLVertexAttributeTangent];
	[mesh addTangentBasisForTextureCoordinateAttributeNamed:MDLVertexAttributeTextureCoordinate
	                                  tangentAttributeNamed:MDLVertexAttributeTangent
	                                bitangentAttributeNamed:MDLVertexAttributeBitangent];
	NSUInteger vertexCount = mesh.vertexCount;
	for (id<MDLMeshBuffer> buffer in mesh.vertexBuffers)
		vertexCount += buffer.length + buffer.type;
	for (MDLSubmesh *submesh in mesh.submeshes) {
		vertexCount += submesh.indexCount + submesh.indexType + submesh.geometryType;
		id<MDLMeshBuffer> indexBuffer = submesh.indexBuffer;
		(void)indexBuffer;
	}
	(void)vertexCount;
	[loaded loadTextures];
	[allocator newBuffer:16 type:MDLMeshBufferTypeVertex];
}

int main(void) {
	CHECK([MDLMesh isSubclassOfClass:[MDLObject class]]);
	CHECK([MDLAsset class] != Nil && [MDLSubmesh class] != Nil && [MDLVertexDescriptor class] != Nil);
	CHECK([MDLVertexAttributePosition isEqualToString:@"position"]);
	CHECK([MDLVertexAttributeTextureCoordinate isEqualToString:@"textureCoordinate"]);

	// Values of the public header
	CHECK(MDLMeshBufferTypeVertex == 1 && MDLMeshBufferTypeIndex == 2 && MDLMeshBufferTypeCustom == 3);
	CHECK(MDLGeometryTypePoints == 0 && MDLGeometryTypeLines == 1 && MDLGeometryTypeTriangles == 2);
	CHECK(MDLGeometryTypeTriangleStrips == 3 && MDLGeometryTypeQuads == 4 && MDLGeometryTypeVariableTopology == 5);
	CHECK(MDLIndexBitDepthInvalid == 0 && MDLIndexBitDepthUInt8 == 8 && MDLIndexBitDepthUInt16 == 16 && MDLIndexBitDepthUInt32 == 32);
	CHECK(MDLVertexFormatInvalid == 0 && MDLVertexFormatPackedBit == 0x1000);
	CHECK(MDLVertexFormatUCharBits == 0x10000 && MDLVertexFormatFloatBits == 0xC0000);
	CHECK(MDLVertexFormatUChar4 == 0x10004 && MDLVertexFormatUChar4Normalized == 0x30004);
	CHECK(MDLVertexFormatShort2 == 0x60002 && MDLVertexFormatUShort3Normalized == 0x70003);
	CHECK(MDLVertexFormatUInt == 0x90001 && MDLVertexFormatInt3 == 0xA0003);
	CHECK(MDLVertexFormatHalf2 == 0xB0002 && MDLVertexFormatHalf4 == 0xB0004);
	CHECK(MDLVertexFormatFloat == 0xC0001 && MDLVertexFormatFloat2 == 0xC0002);
	CHECK(MDLVertexFormatFloat3 == 0xC0003 && MDLVertexFormatFloat4 == 0xC0004);
	CHECK(MDLVertexFormatInt1010102Normalized == 0xA1004 && MDLVertexFormatUInt1010102Normalized == 0x91004);
	CHECK(&declarations != NULL);
	if (failures == 0) printf("PASS\n");
	return failures ? 1 : 0;
}
