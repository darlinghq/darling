// Copyright (C) 2026 Darling Developers
//
// The node hierarchy and transforms of SCNNode. Expected values are computed by hand from the documented
// behavior (https://developer.apple.com/documentation/scenekit/scnnode): a node has one parent, the transform
// is scale, then rotation, then translation, the world transform composes it with the parents', and a rotation
// is counterclockwise about its axis.
#import <SceneKit/SceneKit.h>
#include <math.h>
#include <stdio.h>

static int gFailures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); gFailures++; } } while (0)

static bool near(double a, double b) { return fabs(a - b) < 1e-5; }
static bool nearVector(SCNVector3 v, double x, double y, double z) { return near(v.x, x) && near(v.y, y) && near(v.z, z); }

static void TestNodeApi(void)
{
    SCNNode *a = [SCNNode node], *b = [SCNNode node], *c = [SCNNode node];
    [a setName:@"a"];
    [b setName:@"b"];
    [c setName:@"c"];
    CHECK(nearVector([a position], 0, 0, 0) && nearVector([a scale], 1, 1, 1));
    CHECK(![a isHidden] && near([a opacity], 1) && [a castsShadow]);
    SCNMatrix4 identity = [a transform];
    CHECK(SCNMatrix4IsIdentity(identity));

    [a addChildNode:b];
    [b addChildNode:c];
    CHECK([[a childNodes] count] == 1 && [c parentNode] == b);
    CHECK([a childNodeWithName:@"c" recursively:YES] == c);
    // A node has one parent: adding it elsewhere moves it.
    [a addChildNode:c];
    CHECK([[b childNodes] count] == 0 && [[a childNodes] count] == 2 && [c parentNode] == a);
    [c removeFromParentNode];
    CHECK([c parentNode] == nil && [[a childNodes] count] == 1);
    [c removeFromParentNode];  // already detached: nothing happens
    // A node cannot become its own ancestor.
    BOOL raised = NO;
    @try { [a addChildNode:a]; } @catch (NSException *e) { raised = YES; }
    CHECK(raised);
    raised = NO;
    @try { [b addChildNode:a]; } @catch (NSException *e) { raised = YES; }
    CHECK(raised);
    CHECK([b parentNode] == a);

    // Setting the transform splits it into position, orientation and scale, and back.
    SCNMatrix4 t = SCNMatrix4MakeTranslation(5, 6, 7);
    t = SCNMatrix4Mult(SCNMatrix4MakeRotation(M_PI / 2, 0, 0, 1), t);
    [b setTransform:t];
    CHECK(nearVector([b position], 5, 6, 7));
    SCNVector4 q = [b orientation];
    CHECK(near(q.z, sin(M_PI / 4)) && near(q.w, cos(M_PI / 4)));
    SCNMatrix4 back = [b transform];
    CHECK(near(back.m12, 1) && near(back.m21, -1) && near(back.m41, 5));

    // Axis and angle: a rotation of zero or about no axis is the identity; the axis is normalized.
    [b setRotation:(SCNVector4){ 0, 0, 0, 1 }];
    q = [b orientation];
    CHECK(near(q.w, 1) && near(q.x, 0));
    [b setRotation:(SCNVector4){ 0, 3, 0, M_PI }];
    q = [b orientation];
    CHECK(near(q.y, 1) && near(q.w, 0));
    SCNVector4 r = [b rotation];
    CHECK(near(r.y, 1) && near(r.w, M_PI));

    // A quarter turn about y takes the point (1, 0, 0) to (0, 0, -1).
    [b setOrientation:(SCNVector4){ 0, sqrt(0.5), 0, sqrt(0.5) }];
    SCNMatrix4 ry = [b transform];
    CHECK(near(ry.m11, 0) && near(ry.m13, -1) && near(ry.m31, 1) && near(ry.m33, 0));

    // World setters keep the other levels consistent.
    [a setPosition:(SCNVector3){ 10, 0, 0 }];
    [b setTransform:SCNMatrix4Identity];
    [b setWorldPosition:(SCNVector3){ 12, 1, 0 }];
    CHECK(nearVector([b position], 2, 1, 0));
    CHECK(nearVector([b worldPosition], 12, 1, 0));
    [b setWorldTransform:SCNMatrix4MakeTranslation(20, 0, 0)];
    CHECK(nearVector([b position], 10, 0, 0));

    // Enumeration visits the descendants and honors stop.
    [b addChildNode:c];
    __block NSInteger visited = 0;
    [a enumerateChildNodesUsingBlock:^(SCNNode *node, BOOL *stop) { visited++; *stop = YES; }];
    CHECK(visited == 1);
}

int main(void)
{
    @autoreleasepool {
        TestNodeApi();
    }
    if (gFailures) {
        printf("%d checks failed\n", gFailures);
        return 1;
    }
    printf("OK\n");
    return 0;
}
