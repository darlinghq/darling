// Copyright (C) 2026 Darling developers
//
// SCNBoundingVolume on SCNGeometry and SCNNode. Expected values follow the documented behavior
// (https://developer.apple.com/documentation/scenekit/scnboundingvolume): a geometry is measured from its
// vertex positions (a plane or capsule from its dimensions), a node from its geometry and child nodes, and an object with nothing to measure reads as
// zeroes. Sphere values on vertex data and child nodes pin what Darling computes where SceneKit is not documented.
#import <SceneKit/SceneKit.h>
#include <math.h>
#include <stdio.h>

static int gFailures;

#define EXPECT(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); gFailures++; } } while (0)

static bool near(double a, double b) { return fabs(a - b) < 1e-5; }
static bool nearVector(SCNVector3 v, double x, double y, double z) { return near(v.x, x) && near(v.y, y) && near(v.z, z); }

static SCNGeometry *Box(void)
{
    SCNVector3 corners[8];
    for (int i = 0; i < 8; i++)
        corners[i] = SCNVector3Make(i & 1 ? 3 : -1, i & 2 ? 4 : 0, i & 4 ? 5 : 2);
    SCNGeometrySource *source = [SCNGeometrySource geometrySourceWithVertices:corners count:8];
    return [SCNGeometry geometryWithSources:@[ source ] elements:@[]];
}

static void Place(SCNNode *node, SCNVector3 position, SCNVector4 rotation, SCNVector3 scale)
{
    [node setPosition:position];
    [node setRotation:rotation];
    [node setScale:scale];
}

static void TestTransformsAndLayouts(void)
{
    SCNVector3 min, max, center, zero = SCNVector3Make(0, 0, 0), one = SCNVector3Make(1, 1, 1);
    CGFloat radius;
    SCNNode *parent = [SCNNode node], *child = [SCNNode node];
    [child setGeometry:Box()];
    [parent addChildNode:child];

    // A quarter turn counterclockwise about z takes (x, y) to (-y, x).
    Place(child, zero, SCNVector4Make(0, 0, 1, M_PI_2), one);
    EXPECT([parent getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -4, -1, 2) && nearVector(max, 0, 3, 5));

    Place(child, zero, SCNVector4Zero, SCNVector3Make(-1, 1, 1));
    EXPECT([parent getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -3, 0, 2) && nearVector(max, 1, 4, 5));

    Place(child, SCNVector3Make(10, 0, 0), SCNVector4Zero, one);
    EXPECT([parent getBoundingSphereCenter:&center radius:&radius]);
    EXPECT(nearVector(center, 11, 2, 3.5) && near(radius, sqrt(41) / 2));

    [parent setGeometry:Box()];
    EXPECT([parent getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -1, 0, 2) && nearVector(max, 13, 4, 5));

    // Positions at offset 12 of 28-byte vertices; the other floats must not be read.
    float interleaved[] = { 90, 90, 90, 1, 2, 3, 90, 90, 90, 90, -1, -2, -3, 90 };
    double wide[] = { 1, 2, 3, -1, -2, -3 };
    NSData *data[] = { [NSData dataWithBytes:interleaved length:sizeof(interleaved)],
                       [NSData dataWithBytes:wide length:sizeof(wide)] };
    for (int i = 0; i < 2; i++) {
        SCNGeometrySource *source = [SCNGeometrySource geometrySourceWithData:data[i]
            semantic:SCNGeometrySourceSemanticVertex vectorCount:2 floatComponents:YES componentsPerVector:3
            bytesPerComponent:i ? 8 : 4 dataOffset:i ? 0 : 12 dataStride:i ? 24 : 28];
        EXPECT([[SCNGeometry geometryWithSources:@[ source ] elements:@[]] getBoundingBoxMin:&min max:&max]);
        EXPECT(nearVector(min, -1, -2, -3) && nearVector(max, 1, 2, 3));
    }

    // One vertex needs no stride.
    SCNGeometrySource *single = [SCNGeometrySource geometrySourceWithData:data[1]
        semantic:SCNGeometrySourceSemanticVertex vectorCount:1 floatComponents:YES componentsPerVector:3
        bytesPerComponent:8 dataOffset:0 dataStride:0];
    EXPECT([[SCNGeometry geometryWithSources:@[ single ] elements:@[]] getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, 1, 2, 3) && nearVector(max, 1, 2, 3));
}

static void TestShapes(void)
{
    SCNVector3 min, max, center;
    CGFloat radius;
    SCNPlane *plane = [SCNPlane planeWithWidth:4 height:2];
    EXPECT([plane getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -2, -1, 0) && nearVector(max, 2, 1, 0));
    EXPECT([plane getBoundingSphereCenter:&center radius:&radius]);
    EXPECT(nearVector(center, 0, 0, 0) && near(radius, sqrt(5)));

    SCNCapsule *capsule = [SCNCapsule capsuleWithCapRadius:0.5 height:4];
    EXPECT([capsule getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -0.5, -2, -0.5) && nearVector(max, 0.5, 2, 0.5));
    EXPECT([capsule getBoundingSphereCenter:&center radius:&radius] && near(radius, 2));

    EXPECT(![[SCNPlane planeWithWidth:0 height:2] getBoundingBoxMin:&min max:&max]);
    EXPECT(![[SCNCapsule capsuleWithCapRadius:2 height:2] getBoundingSphereCenter:&center radius:&radius] && radius == 0);

    SCNNode *parent = [SCNNode node], *child = [SCNNode node];
    [child setGeometry:plane];
    [child setPosition:SCNVector3Make(0, 10, 0)];
    [parent addChildNode:child];
    EXPECT([parent getBoundingBoxMin:&min max:&max]);
    EXPECT(nearVector(min, -2, 9, 0) && nearVector(max, 2, 11, 0));

    SCNVector3 low = SCNVector3Make(0, 0, 0), high = SCNVector3Make(2, 2, 2);
    [plane setBoundingBoxMin:&low max:&high];
    EXPECT([plane getBoundingBoxMin:&min max:&max] && nearVector(max, 2, 2, 2));
    EXPECT([plane getBoundingSphereCenter:&center radius:&radius] && near(radius, sqrt(3)));
}

int main(void)
{
    @autoreleasepool {
        SCNVector3 min, max, center;
        CGFloat radius;

        SCNGeometry *box = Box();
        EXPECT([box getBoundingBoxMin:&min max:&max]);
        EXPECT(nearVector(min, -1, 0, 2) && nearVector(max, 3, 4, 5));
        EXPECT([box getBoundingSphereCenter:&center radius:&radius]);
        EXPECT(nearVector(center, 1, 2, 3.5) && near(radius, sqrt(4 + 4 + 2.25)));

        SCNGeometry *empty = [SCNGeometry geometryWithSources:@[] elements:@[]];
        min = max = SCNVector3Make(9, 9, 9);
        EXPECT(![empty getBoundingBoxMin:&min max:&max]);
        EXPECT(nearVector(min, 0, 0, 0) && nearVector(max, 0, 0, 0));
        EXPECT(![[SCNNode node] getBoundingSphereCenter:&center radius:&radius] && radius == 0);

        // Data too short for the declared layout is not measured.
        SCNGeometrySource *broken = [SCNGeometrySource geometrySourceWithData:[NSData dataWithBytes:"abcd" length:4]
            semantic:SCNGeometrySourceSemanticVertex vectorCount:100 floatComponents:YES componentsPerVector:3
            bytesPerComponent:4 dataOffset:0 dataStride:12];
        EXPECT(![[SCNGeometry geometryWithSources:@[ broken ] elements:@[]] getBoundingBoxMin:&min max:&max]);

        SCNNode *node = [SCNNode node];
        [node setGeometry:Box()];
        EXPECT([node getBoundingBoxMin:&min max:&max]);
        EXPECT(nearVector(min, -1, 0, 2) && nearVector(max, 3, 4, 5));

        // A parent with no geometry encloses its moved and scaled child.
        SCNNode *parent = [SCNNode node];
        [node setPosition:SCNVector3Make(10, 0, 0)];
        [node setScale:SCNVector3Make(2, 1, 1)];
        [parent addChildNode:node];
        EXPECT([parent getBoundingBoxMin:&min max:&max]);
        EXPECT(nearVector(min, 8, 0, 2) && nearVector(max, 16, 4, 5));

        SCNVector3 low = SCNVector3Make(0, 0, 0), high = SCNVector3Make(2, 2, 2);
        [node setBoundingBoxMin:&low max:&high];
        EXPECT([node getBoundingBoxMin:&min max:&max] && nearVector(min, 0, 0, 0) && nearVector(max, 2, 2, 2));
        EXPECT([parent getBoundingBoxMin:&min max:&max] && nearVector(min, 10, 0, 0) && nearVector(max, 14, 2, 2));
        [node setBoundingBoxMin:NULL max:NULL];
        EXPECT([node getBoundingBoxMin:&min max:NULL] && nearVector(min, -1, 0, 2));
        TestTransformsAndLayouts();
        TestShapes();
    }
    printf(gFailures ? "FAILED\n" : "PASS\n");
    return gFailures;
}
