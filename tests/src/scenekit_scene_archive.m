// Copyright (C) 2026 Darling Developers
//
// Loading of scene archives (.scn files) into a scene graph held as data.
//
// A .scn file is a keyed archive (NSKeyedArchiver layout) of SCNScene and the objects below it. The fixtures
// here are written with NSKeyedArchiver from stand-in classes registered under the SceneKit class names, in
// the layout the API documentation implies for the properties involved: names and children as objects, the
// vectors of a node (position, scale, orientation, rotation) as raw floats, colors as text components. The
// expected values are computed by hand from the documented behavior of the API: the transform of a node is
// scale, then rotation, then translation, a node's world transform composes it with its parents, a rotation
// is counterclockwise about its axis (https://developer.apple.com/documentation/scenekit/scnnode), loaders
// return nil and set the error when the scene cannot be loaded
// (https://developer.apple.com/documentation/scenekit/scnscene/1522656-scenewithurl).
#import <SceneKit/SceneKit.h>
#import <AppKit/NSColor.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int gFailures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); gFailures++; } } while (0)

static bool near(double a, double b) { return fabs(a - b) < 1e-5; }
static bool nearVector(SCNVector3 v, double x, double y, double z) { return near(v.x, x) && near(v.y, y) && near(v.z, z); }

// A stand-in for one class of the archive: it writes its fields under their keys. NSData values with the
// "bytes:" key prefix are written as raw bytes (how vectors are stored), other data as objects.
@interface FakeRecord : NSObject <NSCoding>
{
    @public
    NSDictionary *fields;
}
@end

@implementation FakeRecord
- (instancetype)initWithCoder:(NSCoder *)coder { return nil; }
- (void)encodeWithCoder:(NSCoder *)coder
{
    for (NSString *key in fields) {
        id value = [fields objectForKey:key];
        if ([key hasPrefix:@"bytes:"] && [value isKindOfClass:[NSData class]])
            [coder encodeBytes:[value bytes] length:[value length] forKey:[key substringFromIndex:6]];
        else if ([value isKindOfClass:[NSNumber class]] && strchr("cBsSiIlLqQ", *[value objCType]))
            [coder encodeInt64:[value longLongValue] forKey:key];
        else if ([value isKindOfClass:[NSNumber class]])
            [coder encodeDouble:[value doubleValue] forKey:key];
        else
            [coder encodeObject:value forKey:key];
    }
}
@end

#define FAKE_CLASSES(X) X(SCNScene) X(SCNNode) X(SCNLight) X(SCNCamera) X(SCNGeometry) X(SCNPlane) X(SCNCapsule) \
    X(SCNGeometrySource) X(SCNGeometryElement) X(SCNMaterial) X(SCNMaterialProperty) X(NSColor) X(SCNHologram) \
    X(SCNPhysicsWorld)
#define DECLARE_FAKE(name) @interface Fake_##name : FakeRecord @end @implementation Fake_##name @end
FAKE_CLASSES(DECLARE_FAKE)

static id Record(Class stand_in, NSDictionary *fields)
{
    FakeRecord *record = [[[stand_in alloc] init] autorelease];
    record->fields = [fields retain];
    return record;
}

#define R(name, ...) Record([Fake_##name class], [NSDictionary dictionaryWithObjectsAndKeys:__VA_ARGS__, nil])

static NSData *Floats(const float *values, int count) { return [NSData dataWithBytes:values length:count * sizeof(float)]; }
static NSData *Vec3(float x, float y, float z) { float v[3] = { x, y, z }; return Floats(v, 3); }
static NSData *Vec4(float x, float y, float z, float w) { float v[4] = { x, y, z, w }; return Floats(v, 4); }

static NSData *ArchiveObject(id root)
{
    NSMutableData *data = [NSMutableData data];
    NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initForWritingWithMutableData:data];
#define REGISTER_FAKE(name) [archiver setClassName:@#name forClass:[Fake_##name class]];
    FAKE_CLASSES(REGISTER_FAKE)
    [archiver encodeObject:root forKey:@"root"];
    [archiver finishEncoding];
    [archiver release];
    return data;
}

static id Property(NSDictionary *extra)
{
    NSMutableDictionary *fields = [NSMutableDictionary dictionaryWithObject:[NSNumber numberWithDouble:1] forKey:@"intensity"];
    [fields addEntriesFromDictionary:extra];
    return Record([Fake_SCNMaterialProperty class], fields);
}

static NSData *SceneArchive(void)
{
    id vertexData = [NSData dataWithBytes:(float[]){ 0, 0, 0, 1, 0, 0, 0, 1, 0 } length:9 * sizeof(float)];
    id indexData = [NSData dataWithBytes:(uint32_t[]){ 0, 1, 2 } length:3 * sizeof(uint32_t)];
    id source = R(SCNGeometrySource, vertexData, @"data", @"kGeometrySourceSemanticVertex", @"semantic",
                  [NSNumber numberWithInt:3], @"vectorCount", [NSNumber numberWithInt:1], @"floatComponents",
                  [NSNumber numberWithInt:3], @"componentsPerVector", [NSNumber numberWithInt:4], @"bytesPerComponent",
                  [NSNumber numberWithInt:0], @"dataOffset", [NSNumber numberWithInt:12], @"dataStride");
    id element = R(SCNGeometryElement, indexData, @"elementData", [NSNumber numberWithInt:0], @"primitiveType",
                   [NSNumber numberWithInt:1], @"primitiveCount", [NSNumber numberWithInt:4], @"bytesPerIndex");
    id color = R(NSColor, [@"0.25 0.5 0.75 1" dataUsingEncoding:NSASCIIStringEncoding], @"NSComponents");
    id material = R(SCNMaterial, @"Paint", @"name", @"SCNLightingModelPhysicallyBased", @"lightingModelName",
                    [NSNumber numberWithInt:1], @"doubleSided", [NSNumber numberWithDouble:0.75], @"transparency",
                    Property([NSDictionary dictionaryWithObject:color forKey:@"color"]), @"diffuse",
                    Property([NSDictionary dictionaryWithObject:[NSNumber numberWithDouble:0.5] forKey:@"float"]), @"roughness");
    id mesh = R(SCNGeometry, @"mesh", @"name", [NSArray arrayWithObject:source], @"kGeometrySourceSemanticVertex",
                [NSArray array], @"kGeometrySourceSemanticColor", [NSArray arrayWithObject:element], @"elements",
                [NSArray arrayWithObject:material], @"materials");
    id plane = R(SCNPlane, [NSNumber numberWithDouble:1], @"width", [NSNumber numberWithDouble:10], @"height", @"plane", @"name");
    id capsule = R(SCNCapsule, [NSNumber numberWithDouble:0.25], @"capsulecapRadius", [NSNumber numberWithDouble:2], @"capsuleheight");
    id light = R(SCNLight, @"omni", @"type", [NSNumber numberWithDouble:400], @"intensity", [NSNumber numberWithInt:1], @"castsShadow",
                 Vec4(0.5, 0.25, 1, 1), @"bytes:scncolor");
    id camera = R(SCNCamera, [NSNumber numberWithDouble:45], @"yFov", [NSNumber numberWithDouble:0], @"xFov",
                  [NSNumber numberWithDouble:0.1], @"zNear", [NSNumber numberWithDouble:50], @"zFar");
    id hologram = R(SCNHologram, @"x", @"name");

    // Parent: scaled by 2, turned 90 degrees about y (as a quaternion), at (1, 2, 3).
    id child = R(SCNNode, @"child", @"name", Vec3(1, 0, 0), @"bytes:position", Vec4(0, 0, 1, M_PI / 2), @"bytes:rotation",
                 [NSArray array], @"childNodes");
    id meshNode = R(SCNNode, @"mesh node", @"name", mesh, @"geometry");
    id parent = R(SCNNode, @"parent", @"name", Vec3(1, 2, 3), @"bytes:position", Vec3(2, 2, 2), @"bytes:scale",
                  Vec4(0, sqrtf(0.5f), 0, sqrtf(0.5f)), @"bytes:orientation",
                  [NSArray arrayWithObjects:child, meshNode, nil], @"childNodes");
    id lamp = R(SCNNode, @"lamp", @"name", light, @"light", [NSNumber numberWithInt:1], @"hidden",
                [NSNumber numberWithDouble:0.5], @"opacity", Vec3(0, 0, 10), @"bytes:position",
                Vec4(0, 0, 0, 0), @"bytes:rotation", Vec4(0, 0, 0, 1), @"bytes:orientation");
    id cameraNode = R(SCNNode, @"camera", @"name", camera, @"camera");
    id planeNode = R(SCNNode, @"plane node", @"name", plane, @"geometry", [NSNumber numberWithInt:2], @"categoryBitMask");
    id capsuleNode = R(SCNNode, @"capsule node", @"name", capsule, @"geometry");
    // The geometry of this node is of a class the loader does not know; so is one of the entries of its children.
    id mystery = R(SCNNode, @"mystery", @"name", hologram, @"geometry", [NSArray arrayWithObjects:hologram, nil], @"childNodes");
    id root = R(SCNNode, [NSArray arrayWithObjects:parent, lamp, cameraNode, planeNode, capsuleNode, mystery, nil], @"childNodes");
    id world = R(SCNPhysicsWorld, [NSNumber numberWithDouble:1], @"speed");
    return ArchiveObject(R(SCNScene, root, @"rootNode", world, @"physicsWorld"));
}

static NSString *CaptureLog(void (^block)(void))
{
    char path[] = "/tmp/scenekit-scene-archive-log-XXXXXX";
    int fd = mkstemp(path);
    fflush(stderr);
    int saved = dup(2);
    dup2(fd, 2);
    block();
    fflush(stderr);
    dup2(saved, 2);
    close(saved);
    close(fd);
    NSString *log = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:path] encoding:NSUTF8StringEncoding error:NULL];
    unlink(path);
    return log ?: @"";
}

static NSURL *WriteTemp(NSData *data, NSString *name)
{
    NSString *path = [NSString stringWithFormat:@"/tmp/scenekit-scene-archive-%d-%@", getpid(), name];
    [data writeToFile:path atomically:NO];
    return [NSURL fileURLWithPath:path];
}

static void CheckLoadFails(NSData *data, NSString *what)
{
    NSURL *url = WriteTemp(data, @"bad.scn");
    NSError *error = nil;
    SCNScene *scene = [SCNScene sceneWithURL:url options:nil error:&error];
    if (scene || !error || ![[error domain] isEqualToString:SCNErrorDomain] || [error code] != SCNSceneSourceStatusError
        || ![[error localizedDescription] length]) {
        printf("FAIL: %s did not fail with an SCNErrorDomain error (scene %p, error %s)\n", [what UTF8String], scene,
               [[error description] UTF8String]);
        gFailures++;
    }
    [[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
}

static void TestLoadedGraph(SCNScene *scene)
{
    CHECK(scene != nil);
    SCNNode *root = [scene rootNode];
    CHECK(root != nil);
    NSArray *names = [[root childNodes] valueForKey:@"name"];
    NSArray *expected = [NSArray arrayWithObjects:@"parent", @"lamp", @"camera", @"plane node", @"capsule node", @"mystery", nil];
    CHECK([names isEqualToArray:expected]);

    __block NSInteger count = 0;
    [root enumerateChildNodesUsingBlock:^(SCNNode *node, BOOL *stop) { count++; }];
    CHECK(count == 8);  // the six nodes, the child and the mesh node below the parent; the unknown entry is left out

    SCNNode *parent = [root childNodeWithName:@"parent" recursively:NO];
    SCNNode *child = [root childNodeWithName:@"child" recursively:YES];
    CHECK(child != nil);
    CHECK([root childNodeWithName:@"child" recursively:NO] == nil);
    CHECK([child parentNode] == parent);
    CHECK([parent parentNode] == root);

    // Local transform values as stored.
    CHECK(nearVector([parent position], 1, 2, 3));
    CHECK(nearVector([parent scale], 2, 2, 2));
    SCNVector4 q = [parent orientation];
    CHECK(near(q.x, 0) && near(q.y, sqrt(0.5)) && near(q.z, 0) && near(q.w, sqrt(0.5)));
    // The child only has an axis and angle; its orientation is that rotation as a quaternion.
    SCNVector4 r = [child rotation];
    CHECK(near(r.x, 0) && near(r.y, 0) && near(r.z, 1) && near(r.w, M_PI / 2));
    q = [child orientation];
    CHECK(near(q.z, sin(M_PI / 4)) && near(q.w, cos(M_PI / 4)));

    // The transform is scale, rotation, translation: the point (1, 0, 0) turns to (0, 0, -2) under the parent.
    SCNMatrix4 m = [parent transform];
    CHECK(near(m.m11, 0) && near(m.m13, -2) && near(m.m22, 2) && near(m.m31, 2) && near(m.m33, 0));
    CHECK(near(m.m41, 1) && near(m.m42, 2) && near(m.m43, 3) && near(m.m44, 1));

    // World space composes the parents: the child's origin is at its position (1, 0, 0), scaled, turned, moved.
    CHECK(nearVector([child worldPosition], 1, 2, 1));
    // (1, 0, 0) in the child is (1, 1, 0) in the parent after the child's 90 degrees about z, then (1, 4, 1).
    CHECK(nearVector([child convertPosition:(SCNVector3){ 1, 0, 0 } toNode:nil], 1, 4, 1));
    CHECK(nearVector([child convertPosition:(SCNVector3){ 1, 4, 1 } fromNode:nil], 1, 0, 0));
    CHECK(nearVector([child convertPosition:(SCNVector3){ 0, 0, 0 } toNode:parent], 1, 0, 0));
    SCNVector4 wq = [child worldOrientation];
    SCNMatrix4 w = [child worldTransform];
    CHECK(near(wq.x * wq.x + wq.y * wq.y + wq.z * wq.z + wq.w * wq.w, 1));
    CHECK(near(w.m41, 1) && near(w.m42, 2) && near(w.m43, 1));

    // Flags.
    SCNNode *lamp = [root childNodeWithName:@"lamp" recursively:NO];
    CHECK([lamp isHidden]);
    CHECK(near([lamp opacity], 0.5));
    CHECK(![parent isHidden]);
    CHECK([parent castsShadow]);
    CHECK([parent categoryBitMask] == 1);
    CHECK([[root childNodeWithName:@"plane node" recursively:NO] categoryBitMask] == 2);
    // A node with both an axis and angle of zero and an identity quaternion does not rotate.
    SCNVector4 lo = [lamp orientation];
    CHECK(near(lo.x, 0) && near(lo.y, 0) && near(lo.z, 0) && near(lo.w, 1));
    CHECK(nearVector([lamp worldPosition], 0, 0, 10));

    // Light, camera.
    SCNLight *plain = [[[SCNLight alloc] init] autorelease];
    CHECK([plain color] != nil && near([plain intensity], 1000) && near([plain temperature], 6500));
    SCNLight *light = [lamp light];
    CHECK(light != nil);
    CHECK([[light type] isEqualToString:SCNLightTypeOmni]);
    CHECK(near([light intensity], 400));
    CHECK([light castsShadow]);
    CGFloat red = 0, green = 0, blue = 0, alpha = 0;
    [(NSColor *)[light color] getRed:&red green:&green blue:&blue alpha:&alpha];
    CHECK(near(red, 0.5) && near(green, 0.25) && near(blue, 1) && near(alpha, 1));
    SCNCamera *camera = [[root childNodeWithName:@"camera" recursively:NO] camera];
    CHECK(camera != nil);
    CHECK(near([camera fieldOfView], 45) && near([camera zNear], 0.1) && near([camera zFar], 50));
    CHECK([child light] == nil && [child camera] == nil && [child geometry] == nil);

    // Geometry, kept as data.
    SCNGeometry *mesh = [[parent childNodeWithName:@"mesh node" recursively:NO] geometry];
    CHECK(mesh != nil);
    CHECK([[mesh name] isEqualToString:@"mesh"]);
    CHECK([[mesh geometrySources] count] == 1);
    SCNGeometrySource *source = [[mesh geometrySources] objectAtIndex:0];
    CHECK([[source semantic] isEqualToString:@"kGeometrySourceSemanticVertex"]);
    CHECK([source vectorCount] == 3 && [source floatComponents] && [source componentsPerVector] == 3);
    CHECK([source bytesPerComponent] == 4 && [source dataOffset] == 0 && [source dataStride] == 12);
    CHECK([[source data] length] == 36);
    float vertices[9];
    [[source data] getBytes:vertices length:sizeof(vertices)];
    CHECK(vertices[3] == 1 && vertices[7] == 1);
    CHECK([[mesh geometrySourcesForSemantic:@"kGeometrySourceSemanticVertex"] count] == 1);
    CHECK([[mesh geometrySourcesForSemantic:@"kGeometrySourceSemanticNormal"] count] == 0);
    CHECK([mesh geometryElementCount] == 1);
    SCNGeometryElement *element = [mesh geometryElementAtIndex:0];
    CHECK([element primitiveType] == SCNGeometryPrimitiveTypeTriangles);
    CHECK([element primitiveCount] == 1 && [element bytesPerIndex] == 4 && [[element data] length] == 12);

    SCNPlane *plane = (SCNPlane *)[[root childNodeWithName:@"plane node" recursively:NO] geometry];
    CHECK([plane isKindOfClass:[SCNPlane class]]);
    CHECK(near([plane width], 1) && near([plane height], 10));
    CHECK([[plane name] isEqualToString:@"plane"]);
    SCNCapsule *capsule = (SCNCapsule *)[[root childNodeWithName:@"capsule node" recursively:NO] geometry];
    CHECK([capsule isKindOfClass:[SCNCapsule class]] && [capsule isKindOfClass:[SCNGeometry class]]);
    CHECK(near([capsule capRadius], 0.25) && near([capsule height], 2));

    // Materials.
    SCNMaterial *material = [[mesh materials] objectAtIndex:0];
    CHECK([[mesh materials] count] == 1);
    CHECK([[material name] isEqualToString:@"Paint"]);
    CHECK([[material lightingModelName] isEqualToString:SCNLightingModelPhysicallyBased]);
    CHECK([material isDoubleSided] && near([material transparency], 0.75));
    CHECK([material writesToDepthBuffer] && [material readsFromDepthBuffer]);
    NSColor *diffuse = [[material diffuse] contents];
    CHECK([diffuse isKindOfClass:[NSColor class]]);
    [diffuse getRed:&red green:&green blue:&blue alpha:&alpha];
    CHECK(near(red, 0.25) && near(green, 0.5) && near(blue, 0.75) && near(alpha, 1));
    CHECK(near([[[material roughness] contents] doubleValue], 0.5));
    CHECK([[material metalness] contents] == nil);
    CHECK([mesh firstMaterial] == material);
    SCNGeometry *bare = [SCNGeometry geometryWithSources:nil elements:nil];
    SCNMaterial *first = [[[SCNMaterial alloc] init] autorelease], *second = [[[SCNMaterial alloc] init] autorelease];
    CHECK([bare firstMaterial] == nil);
    [bare setFirstMaterial:first];
    CHECK([[bare materials] count] == 1 && [bare firstMaterial] == first);
    [bare setFirstMaterial:second];
    CHECK([[bare materials] count] == 1 && [bare firstMaterial] == second);
    [bare setFirstMaterial:nil];
    CHECK([[bare materials] count] == 0 && [bare firstMaterial] == nil);

    // The unknown classes were left out: no geometry on the node, no entry among its children.
    SCNNode *mystery = [root childNodeWithName:@"mystery" recursively:NO];
    CHECK(mystery != nil && [mystery geometry] == nil && [[mystery childNodes] count] == 0);
}

static void TestLoaders(NSData *archive)
{
    NSURL *url = WriteTemp(archive, @"scene.scn");
    NSError *error = nil;
    __block SCNScene *scene = nil;
    NSString *log = CaptureLog(^{ scene = [SCNScene sceneWithURL:url options:nil error:NULL]; });
    TestLoadedGraph(scene);
    // Unknown classes are reported once for the whole load, in one line, and the load goes on.
    NSArray *lines = [log componentsSeparatedByString:@"\n"];
    NSInteger skipLines = 0;
    for (NSString *line in lines) {
        if ([line rangeOfString:@"SCNHologram"].location != NSNotFound)
            skipLines++;
    }
    CHECK(skipLines == 1);
    CHECK([log rangeOfString:@"SCNHologram (2)"].location != NSNotFound);
    CHECK([log rangeOfString:@"SCNPhysicsWorld"].location == NSNotFound);

    scene = [SCNScene sceneWithURL:url options:nil error:&error];
    CHECK(scene != nil && error == nil);
    [[NSFileManager defaultManager] removeItemAtURL:url error:NULL];

    // Missing file: nil, and a scene source error that carries the error of the read.
    error = nil;
    scene = [SCNScene sceneWithURL:url options:nil error:&error];
    CHECK(scene == nil && error != nil);
    CHECK([[error domain] isEqualToString:SCNErrorDomain] && [error code] == SCNSceneSourceStatusError);
    CHECK([[[error userInfo] objectForKey:NSUnderlyingErrorKey] isKindOfClass:[NSError class]]);
    // The error is optional.
    CHECK([SCNScene sceneWithURL:url options:nil error:NULL] == nil);
    error = nil;
    CHECK([SCNScene sceneWithURL:[NSURL URLWithString:@"http://localhost/scene.scn"] options:nil error:&error] == nil);
    CHECK([[error domain] isEqualToString:SCNErrorDomain] && [error code] == SCNSceneSourceStatusError);

    // An object referenced as one class must not come back as another: here one record is both the light
    // and a child of a node, and it is a light only.
    id sharedLight = R(SCNLight, @"omni", @"type");
    id confused = R(SCNNode, @"confused", @"name", sharedLight, @"light", [NSArray arrayWithObject:sharedLight], @"childNodes");
    NSURL *confusedURL = WriteTemp(ArchiveObject(R(SCNScene, R(SCNNode, [NSArray arrayWithObject:confused], @"childNodes"), @"rootNode")),
                                   @"confused.scn");
    scene = [SCNScene sceneWithURL:confusedURL options:nil error:&error];
    SCNNode *confusedNode = [[scene rootNode] childNodeWithName:@"confused" recursively:NO];
    CHECK(scene != nil && [confusedNode light] != nil && [[confusedNode childNodes] count] == 0);
    [[NSFileManager defaultManager] removeItemAtURL:confusedURL error:NULL];

    // A camera with only a horizontal field of view keeps the default vertical one.
    id horizontal = R(SCNCamera, [NSNumber numberWithDouble:90], @"xFov", [NSNumber numberWithDouble:0], @"yFov");
    NSURL *cameraURL = WriteTemp(ArchiveObject(R(SCNScene, R(SCNNode, horizontal, @"camera"), @"rootNode")), @"camera.scn");
    scene = [SCNScene sceneWithURL:cameraURL options:nil error:&error];
    CHECK(scene != nil && near([[[scene rootNode] camera] fieldOfView], 60));
    [[NSFileManager defaultManager] removeItemAtURL:cameraURL error:NULL];

    // Corrupt and foreign data: nil and a scene source error, never a partial scene.
    CheckLoadFails([NSData data], @"empty file");
    CheckLoadFails([@"this is not a property list" dataUsingEncoding:NSUTF8StringEncoding], @"text");
    CheckLoadFails([archive subdataWithRange:NSMakeRange(0, [archive length] / 2)], @"truncated archive");
    CheckLoadFails([NSPropertyListSerialization dataWithPropertyList:[NSDictionary dictionaryWithObject:@"x" forKey:@"a"]
                                                              format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL],
                   @"property list that is no archive");
    CheckLoadFails(ArchiveObject(@"just a string"), @"archive of another class");
    CheckLoadFails(ArchiveObject(R(SCNScene, @"x", @"name")), @"scene without a root node");
    CheckLoadFails(ArchiveObject(R(SCNScene, R(SCNHologram, @"x", @"name"), @"rootNode")), @"root node of another class");
}

static void TestNamedScenes(NSData *archive)
{
    NSString *resources = [[NSBundle mainBundle] resourcePath];
    NSString *directory = [NSString stringWithFormat:@"scenekit-scene-archive-%d.scnassets", getpid()];
    NSString *directoryPath = [resources stringByAppendingPathComponent:directory];
    if (![[NSFileManager defaultManager] createDirectoryAtPath:directoryPath withIntermediateDirectories:YES attributes:nil error:NULL]) {
        printf("SKIP: sceneNamed: tests need a writable resource directory (%s)\n", [resources UTF8String]);
        return;
    }
    [archive writeToFile:[directoryPath stringByAppendingPathComponent:@"ship.scn"] atomically:NO];

    NSString *path = [directory stringByAppendingPathComponent:@"ship.scn"];
    TestLoadedGraph([SCNScene sceneNamed:path]);
    TestLoadedGraph([SCNScene sceneNamed:@"ship.scn" inDirectory:directory options:nil]);
    TestLoadedGraph([SCNScene sceneNamed:[directory stringByAppendingPathComponent:@"ship"]]);
    CHECK([SCNScene sceneNamed:[directory stringByAppendingPathComponent:@"missing.scn"]] == nil);
    CHECK([SCNScene sceneNamed:@""] == nil);
    CHECK([SCNScene sceneNamed:nil] == nil);
    CHECK([SCNScene sceneNamed:directory] == nil);

    [[@"garbage" dataUsingEncoding:NSUTF8StringEncoding] writeToFile:[directoryPath stringByAppendingPathComponent:@"broken.scn"] atomically:NO];
    CHECK([SCNScene sceneNamed:[directory stringByAppendingPathComponent:@"broken.scn"]] == nil);
    [[NSFileManager defaultManager] removeItemAtPath:directoryPath error:NULL];
}

int main(void)
{
    @autoreleasepool {
        NSData *archive = SceneArchive();
        TestLoaders(archive);
        TestNamedScenes(archive);
        // A scene made in code starts with an empty root node.
        SCNScene *empty = [[[SCNScene alloc] init] autorelease];
        CHECK([empty rootNode] != nil && [[[empty rootNode] childNodes] count] == 0);
    }
    if (gFailures) {
        printf("%d checks failed\n", gFailures);
        return 1;
    }
    printf("OK\n");
    return 0;
}
