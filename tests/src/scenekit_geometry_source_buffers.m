// Copyright (C) 2026 Darling Developers
//
// +[SCNGeometrySource geometrySourceWithVertices:count:], ...Normals:count: and ...TextureCoordinates:count:, per the
// public SceneKit header (SCNGeometry.h): the CGFloat components are converted to tightly packed 32-bit floats
// (3 for vertices and normals, 2 for texture coordinates), with semantic strings "kGeometrySourceSemantic<Name>".
// Values from Mac probe X98. Marker: SCN-GEOMETRY-SOURCE-BUFFERS.
#import <SceneKit/SceneKit.h>
#include <stdio.h>
#include <string.h>

static int gFailures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); gFailures++; } } while (0)

int main(void)
{
    @autoreleasepool {
        CHECK([SCNGeometrySourceSemanticVertex isEqual:@"kGeometrySourceSemanticVertex"]);
        CHECK([SCNGeometrySourceSemanticNormal isEqual:@"kGeometrySourceSemanticNormal"]);
        CHECK([SCNGeometrySourceSemanticColor isEqual:@"kGeometrySourceSemanticColor"]);
        CHECK([SCNGeometrySourceSemanticTexcoord isEqual:@"kGeometrySourceSemanticTexcoord"]);
        CHECK([SCNGeometrySourceSemanticTangent isEqual:@"kGeometrySourceSemanticTangent"]);
        CHECK([SCNGeometrySourceSemanticVertexCrease isEqual:@"kGeometrySourceSemanticVertexCrease"]);
        CHECK([SCNGeometrySourceSemanticEdgeCrease isEqual:@"kGeometrySourceSemanticEdgeCrease"]);
        CHECK([SCNGeometrySourceSemanticBoneWeights isEqual:@"kGeometrySourceSemanticBoneWeights"]);
        CHECK([SCNGeometrySourceSemanticBoneIndices isEqual:@"kGeometrySourceSemanticBoneIndices"]);

        SCNVector3 vertices[2] = {{1, 2, 3}, {4, 5.5, 6}};
        SCNGeometrySource *v = [SCNGeometrySource geometrySourceWithVertices:vertices count:2];
        CHECK(v != nil);
        CHECK([v.semantic isEqual:@"kGeometrySourceSemanticVertex"]);
        CHECK(v.vectorCount == 2 && v.floatComponents && v.componentsPerVector == 3);
        CHECK(v.bytesPerComponent == 4 && v.dataOffset == 0 && v.dataStride == 12);
        CHECK(v.data.length == 24);
        const float *vf = v.data.bytes;
        CHECK(v.data.length == 24 && vf[0] == 1 && vf[2] == 3 && vf[4] == 5.5f && vf[5] == 6);

        SCNVector3 normals[1] = {{0, 0, 1}};
        SCNGeometrySource *n = [SCNGeometrySource geometrySourceWithNormals:normals count:1];
        CHECK(n.vectorCount == 1 && n.componentsPerVector == 3 && n.bytesPerComponent == 4);
        CHECK(n.dataStride == 12 && n.data.length == 12 && n.floatComponents && n.dataOffset == 0);
        CHECK([n.semantic isEqual:@"kGeometrySourceSemanticNormal"]);
        CHECK(n.data.length == 12 && ((const float *)n.data.bytes)[2] == 1);

        CGPoint uvs[3] = {{0, 0}, {1, 0}, {0.5, 1}};
        SCNGeometrySource *t = [SCNGeometrySource geometrySourceWithTextureCoordinates:uvs count:3];
        CHECK(t.vectorCount == 3 && t.componentsPerVector == 2 && t.floatComponents);
        CHECK(t.bytesPerComponent == 4 && t.dataStride == 8 && t.data.length == 24 && t.dataOffset == 0);
        CHECK([t.semantic isEqual:@"kGeometrySourceSemanticTexcoord"]);
        const float *tf = t.data.bytes;
        CHECK(t.data.length == 24 && tf[2] == 1 && tf[4] == 0.5f && tf[5] == 1);

        // The buffer is converted and copied: later changes to it do not reach the source.
        vertices[0].x = 99;
        CHECK(((const float *)v.data.bytes)[0] == 1);

        SCNGeometrySource *z = [SCNGeometrySource geometrySourceWithVertices:vertices count:0];
        CHECK(z.vectorCount == 0 && z.data.length == 0);
    }
    printf("SCN-GEOMETRY-SOURCE-BUFFERS %s\n", gFailures ? "FAIL" : "PASS");
    return gFailures;
}
