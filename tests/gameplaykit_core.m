/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <GameplayKit/GameplayKit.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>

static int gFailures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        gFailures++; \
    } \
} while (0)

@interface GKTestComponent : GKComponent
{
@private
    NSInteger _addCount;
    NSInteger _removeCount;
    double _accumulatedTime;
}
@property (nonatomic, readonly) NSInteger addCount;
@property (nonatomic, readonly) NSInteger removeCount;
@property (nonatomic, readonly) double accumulatedTime;
@end

@implementation GKTestComponent

- (NSInteger)addCount { return _addCount; }
- (NSInteger)removeCount { return _removeCount; }
- (double)accumulatedTime { return _accumulatedTime; }

- (void)didAddToEntity { _addCount++; }
- (void)willRemoveFromEntity { _removeCount++; }
- (void)updateWithDeltaTime:(NSTimeInterval)seconds { _accumulatedTime += seconds; }

- (id)copyWithZone:(NSZone *)zone
{
    GKTestComponent *copy = [super copyWithZone:zone];
    if (copy != nil) {
        copy->_accumulatedTime = _accumulatedTime;
    }
    return copy;
}

@end

@interface GKTestSubComponent : GKTestComponent
@end

@implementation GKTestSubComponent
@end

@interface GKMockNode : NSObject <NSSecureCoding>
{
@private
    GKEntity *_entity;
    NSString *_name;
}
@property (nonatomic, assign) GKEntity *entity;
@property (nonatomic, copy) NSString *name;
@end

@implementation GKMockNode
- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _name = [@"" copy];
    }
    return self;
}
- (void)dealloc
{
    [_name release];
    _name = nil;
    [super dealloc];
}
- (GKEntity *)entity { return _entity; }
- (void)setEntity:(GKEntity *)entity { _entity = entity; }
- (NSString *)name { return [[_name copy] autorelease]; }
- (void)setName:(NSString *)name
{
    if (_name != name) {
        [_name release];
        _name = [name copy] ?: [@"" copy];
    }
}
+ (BOOL)supportsSecureCoding { return YES; }
- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_name forKey:@"_name"];
    } else {
        [coder encodeObject:_name];
    }
}
- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [self init];
    if (self != nil) {
        id n = [coder allowsKeyedCoding]
            ? [coder decodeObjectOfClass:[NSString class] forKey:@"_name"]
            : [coder decodeObject];
        if ([n isKindOfClass:[NSString class]]) {
            [self setName:(NSString *)n];
        }
    }
    return self;
}
@end

@interface GKMockRootNode : NSObject <GKSceneRootNodeType>
@end

@implementation GKMockRootNode
@end

static void test_entity_and_component(void)
{
    CHECK(GK_VERSION == 101002000);

    GKEntity *entity = [GKEntity entity];
    GKTestComponent *comp = [[[GKTestComponent alloc] init] autorelease];
    CHECK(comp.entity == nil);

    [entity addComponent:comp];
    CHECK(comp.entity == entity);
    CHECK(comp.addCount == 1);
    CHECK(entity.components.count == 1);
    CHECK([entity componentForClass:[GKTestComponent class]] == comp);

    [entity updateWithDeltaTime:0.25];
    [entity updateWithDeltaTime:0.5];
    CHECK(fabs(comp.accumulatedTime - 0.75) < 1e-6);

    GKTestComponent *replacement = [[[GKTestComponent alloc] init] autorelease];
    [entity addComponent:replacement];
    CHECK(comp.removeCount == 1);
    CHECK(comp.entity == nil);
    CHECK(replacement.entity == entity);
    CHECK(replacement.addCount == 1);
    CHECK([entity componentForClass:[GKTestComponent class]] == replacement);

    GKEntity *copied = [[entity copy] autorelease];
    GKTestComponent *copiedComp = (GKTestComponent *)[copied componentForClass:[GKTestComponent class]];
    CHECK(copied != entity);
    CHECK(copiedComp != nil && copiedComp != replacement);
    CHECK(copiedComp.entity == copied);

    [entity removeComponentForClass:[GKTestComponent class]];
    CHECK(replacement.removeCount == 1);
    CHECK(replacement.entity == nil);
    CHECK(entity.components.count == 0);

    // Subclass lookup via base componentForClass:
    GKTestSubComponent *subComp = [[[GKTestSubComponent alloc] init] autorelease];
    [entity addComponent:subComp];
    CHECK([entity componentForClass:[GKTestComponent class]] == subComp);
    [entity removeComponentForClass:[GKTestSubComponent class]];

    // Weak entity pointer must clear if owning GKEntity is deallocated.
    GKTestComponent *retainedComp = [[GKTestComponent alloc] init];
    @autoreleasepool {
        GKEntity *tempEntity = [[GKEntity alloc] init];
        [tempEntity addComponent:retainedComp];
        CHECK(retainedComp.entity == tempEntity);
        [tempEntity release];
    }
    CHECK(retainedComp.entity == nil);
    [retainedComp release];

    // GKEntity dealloc must also clear _node.entity on node components.
    GKMockNode *deallocScn = [[[GKMockNode alloc] init] autorelease];
    GKMockNode *deallocSk = [[[GKMockNode alloc] init] autorelease];
    @autoreleasepool {
        GKEntity *tempNodeEntity = [[GKEntity alloc] init];
        [tempNodeEntity addComponent:[GKSCNNodeComponent componentWithNode:(SCNNode *)deallocScn]];
        [tempNodeEntity addComponent:[GKSKNodeComponent componentWithNode:(SKNode *)deallocSk]];
        CHECK(deallocScn.entity == tempNodeEntity);
        CHECK(deallocSk.entity == tempNodeEntity);
        [tempNodeEntity release];
    }
    CHECK(deallocScn.entity == nil);
    CHECK(deallocSk.entity == nil);
}

static void test_graph_and_nodes(void)
{
    GKGraphNode2D *n1 = [GKGraphNode2D nodeWithPoint:(vector_float2){0.0f, 0.0f}];
    GKGraphNode2D *n2 = [GKGraphNode2D nodeWithPoint:(vector_float2){3.0f, 4.0f}];
    GKGraphNode2D *n3 = [GKGraphNode2D nodeWithPoint:(vector_float2){6.0f, 4.0f}];
    GKGraphNode2D *isolated = [GKGraphNode2D nodeWithPoint:(vector_float2){20.0f, 20.0f}];

    CHECK(fabsf([n1 costToNode:n2] - 5.0f) < 1e-4f);
    CHECK(fabsf([n1 estimatedCostToNode:n2] - 5.0f) < 1e-4f);

    [n1 addConnectionsToNodes:@[ n2 ] bidirectional:YES];
    [n2 addConnectionsToNodes:@[ n3 ] bidirectional:YES];

    GKGraph *graph = [GKGraph graphWithNodes:@[ n1, n2, n3, isolated ]];
    CHECK(graph.nodes.count == 4);

    NSArray<GKGraphNode *> *path = [graph findPathFromNode:n1 toNode:n3];
    CHECK(path.count == 3);
    CHECK([path objectAtIndex:0] == n1);
    CHECK([path objectAtIndex:1] == n2);
    CHECK([path objectAtIndex:2] == n3);

    CHECK([graph findPathFromNode:n1 toNode:isolated].count == 0);

    [graph connectNodeToLowestCostNode:isolated bidirectional:YES];
    CHECK([graph findPathFromNode:n1 toNode:isolated].count > 0);

    [graph removeNodes:@[ n2 ]];
    CHECK(graph.nodes.count == 3);
    CHECK([n1.connectedNodes indexOfObjectIdenticalTo:n2] == NSNotFound);
    CHECK([n3.connectedNodes indexOfObjectIdenticalTo:n2] == NSNotFound);

    NSError *err = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:graph requiringSecureCoding:YES error:&err];
    CHECK(data != nil && err == nil);
    GKGraph *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[GKGraph class] fromData:data error:&err];
    CHECK(decoded != nil && err == nil && decoded.nodes.count == 3);
    GKGraphNode2D *decN1 = (GKGraphNode2D *)[decoded.nodes objectAtIndex:0];
    GKGraphNode2D *decN3 = (GKGraphNode2D *)[decoded.nodes objectAtIndex:1];
    GKGraphNode2D *decIso = (GKGraphNode2D *)[decoded.nodes objectAtIndex:2];
    CHECK(fabsf(decN1.position.x - 0.0f) < 1e-4f);
    CHECK(fabsf(decN3.position.x - 6.0f) < 1e-4f);
    CHECK(fabsf(decIso.position.x - 20.0f) < 1e-4f);
    CHECK([decoded findPathFromNode:decN1 toNode:decIso].count == 0);
    CHECK([decoded findPathFromNode:decN3 toNode:decIso].count == 2);
}

static void test_obstacle_graph(void)
{
    vector_float2 pts[4] = {
        {0.0f, 0.0f},
        {10.0f, 0.0f},
        {10.0f, 10.0f},
        {0.0f, 10.0f},
    };
    GKPolygonObstacle *box = [GKPolygonObstacle obstacleWithPoints:pts count:4];
    CHECK(box.vertexCount == 4);
    CHECK(fabsf([box vertexAtIndex:2].x - 10.0f) < 1e-5f);

    BOOL threw = NO;
    @try {
        (void)[box vertexAtIndex:99];
    } @catch (NSException *ex) {
        (void)ex;
        threw = YES;
    }
    CHECK(threw);

    GKObstacleGraph<GKGraphNode2D *> *negRadiusGraph =
        [GKObstacleGraph graphWithObstacles:@[] bufferRadius:-2.0f];
    CHECK(negRadiusGraph.bufferRadius == 0.0f);

    GKObstacleGraph<GKGraphNode2D *> *graph =
        [GKObstacleGraph graphWithObstacles:@[ box ] bufferRadius:1.0f];
    CHECK(graph.obstacles.count == 1);
    CHECK([graph nodesForObstacle:box].count == 4);
    CHECK([graph classForGenericArgumentAtIndex:0] == [GKGraphNode2D class]);

    GKGraphNode2D *start = [GKGraphNode2D nodeWithPoint:(vector_float2){-5.0f, 5.0f}];
    GKGraphNode2D *goal = [GKGraphNode2D nodeWithPoint:(vector_float2){15.0f, 5.0f}];
    [graph addNodes:@[ start, goal ]];
    [graph connectNodeUsingObstacles:start];
    [graph connectNodeUsingObstacles:goal];

    NSArray<GKGraphNode2D *> *detour = (NSArray<GKGraphNode2D *> *)[graph findPathFromNode:start toNode:goal];
    CHECK(detour.count >= 4);

    [graph lockConnectionFromNode:start toNode:goal];
    CHECK([graph isConnectionLockedFromNode:start toNode:goal]);
    [graph unlockConnectionFromNode:start toNode:goal];
    CHECK(![graph isConnectionLockedFromNode:start toNode:goal]);

    GKGraphNode2D *ignStart = [GKGraphNode2D nodeWithPoint:(vector_float2){-5.0f, 5.0f}];
    GKGraphNode2D *ignGoal = [GKGraphNode2D nodeWithPoint:(vector_float2){15.0f, 5.0f}];
    [graph addNodes:@[ ignStart, ignGoal ]];
    [graph connectNodeUsingObstacles:ignStart ignoringObstacles:@[ box ]];
    CHECK([ignStart.connectedNodes indexOfObjectIdenticalTo:ignGoal] != NSNotFound);

    GKGraphNode2D *bufNode = [GKGraphNode2D nodeWithPoint:(vector_float2){5.0f, -0.5f}];
    [graph addNodes:@[ bufNode ]];
    [graph connectNodeUsingObstacles:bufNode ignoringBufferRadiusOfObstacles:@[ box ]];
    CHECK(bufNode.connectedNodes.count > 0);

    GKObstacleGraph<GKGraphNode2D *> *smallBufGraph =
        [GKObstacleGraph graphWithObstacles:@[ box ] bufferRadius:1e-5f];
    GKGraphNode2D *sbStart = [GKGraphNode2D nodeWithPoint:(vector_float2){-5.0f, 5.0f}];
    GKGraphNode2D *sbGoal = [GKGraphNode2D nodeWithPoint:(vector_float2){15.0f, 5.0f}];
    [smallBufGraph addNodes:@[ sbStart, sbGoal ]];
    [smallBufGraph connectNodeUsingObstacles:sbStart];
    [smallBufGraph connectNodeUsingObstacles:sbGoal];
    CHECK([sbStart.connectedNodes indexOfObjectIdenticalTo:sbGoal] == NSNotFound);
    CHECK([smallBufGraph findPathFromNode:sbStart toNode:sbGoal].count >= 4);

    // Locked connection survives addObstacles: that intersects it.
    GKObstacleGraph<GKGraphNode2D *> *lockGraph =
        [GKObstacleGraph graphWithObstacles:@[] bufferRadius:0.5f];
    GKGraphNode2D *lkA = [GKGraphNode2D nodeWithPoint:(vector_float2){-5.0f, 5.0f}];
    GKGraphNode2D *lkB = [GKGraphNode2D nodeWithPoint:(vector_float2){15.0f, 5.0f}];
    [lockGraph addNodes:@[ lkA, lkB ]];
    [lockGraph connectNodeUsingObstacles:lkA];
    [lockGraph lockConnectionFromNode:lkA toNode:lkB];
    [lockGraph addObstacles:@[ box ]];
    CHECK([lkA.connectedNodes indexOfObjectIdenticalTo:lkB] != NSNotFound);

    // Copy and secure coding preserve user nodes and locked connections.
    GKObstacleGraph<GKGraphNode2D *> *copiedGraph = [[lockGraph copy] autorelease];
    CHECK(copiedGraph.nodes.count == lockGraph.nodes.count);
    NSError *obsErr = nil;
    NSData *obsData = [NSKeyedArchiver archivedDataWithRootObject:lockGraph requiringSecureCoding:YES error:&obsErr];
    CHECK(obsData != nil && obsErr == nil);
    GKObstacleGraph<GKGraphNode2D *> *decodedObsGraph =
        [NSKeyedUnarchiver unarchivedObjectOfClass:[GKObstacleGraph class] fromData:obsData error:&obsErr];
    CHECK(decodedObsGraph != nil && obsErr == nil);
    CHECK(decodedObsGraph.obstacles.count == 1);
    CHECK(decodedObsGraph.nodes.count == lockGraph.nodes.count);

    // removeNodes: updates nodesForObstacle: and prunes locked connections.
    NSArray<GKGraphNode2D *> *boxNodes = [graph nodesForObstacle:box];
    CHECK(boxNodes.count == 4);
    [graph removeNodes:@[ [boxNodes objectAtIndex:0] ]];
    CHECK([graph nodesForObstacle:box].count == 3);

    // removeAllObstacles leaves isolated nodes unconnected while restoring blocked managed edges.
    GKGraphNode2D *isolatedUser = [GKGraphNode2D nodeWithPoint:(vector_float2){-20.0f, -20.0f}];
    [graph addNodes:@[ isolatedUser ]];
    [graph removeAllObstacles];
    CHECK(graph.obstacles.count == 0);
    CHECK(isolatedUser.connectedNodes.count == 0);
    CHECK([start.connectedNodes indexOfObjectIdenticalTo:goal] != NSNotFound);
}

static void test_noise_nodes_and_scene(void)
{
    GKRidgedNoiseSource *noise = [GKRidgedNoiseSource ridgedNoiseSourceWithFrequency:2.5
                                                                         octaveCount:4
                                                                          lacunarity:2.1
                                                                                seed:42];
    CHECK(fabs(noise.frequency - 2.5) < 1e-6);
    CHECK(noise.octaveCount == 4);
    CHECK(fabs(noise.lacunarity - 2.1) < 1e-6);
    CHECK(noise.seed == 42);
    noise.seed = 99;
    CHECK(noise.seed == 99);

    GKMockNode *mockScn = [[[GKMockNode alloc] init] autorelease];
    mockScn.name = @"scn";
    GKMockNode *mockSk = [[[GKMockNode alloc] init] autorelease];
    mockSk.name = @"sk";
    NSObject *plainObj = [[[NSObject alloc] init] autorelease];

    GKSCNNodeComponent *scnComp = [GKSCNNodeComponent componentWithNode:(SCNNode *)mockScn];
    GKSKNodeComponent *skComp = [GKSKNodeComponent componentWithNode:(SKNode *)mockSk];
    GKSCNNodeComponent *plainScnComp = [GKSCNNodeComponent componentWithNode:(SCNNode *)plainObj];

    GKEntity *e = [GKEntity entity];
    [e addComponent:scnComp];
    [e addComponent:skComp];
    CHECK(mockScn.entity == e);
    CHECK(mockSk.entity == e);

    GKMockNode *mockSk2 = [[[GKMockNode alloc] init] autorelease];
    mockSk2.name = @"sk2";
    skComp.node = (SKNode *)mockSk2;
    CHECK(mockSk.entity == nil);
    CHECK(mockSk2.entity == e);

    [scnComp agentWillUpdate:(GKAgent *)plainObj];
    [scnComp agentDidUpdate:(GKAgent *)plainObj];
    [skComp agentWillUpdate:(GKAgent *)plainObj];
    [skComp agentDidUpdate:(GKAgent *)plainObj];

    GKEntity *e2 = [GKEntity entity];
    [e2 addComponent:plainScnComp];
    [e2 removeComponentForClass:[GKSCNNodeComponent class]];

    GKScene *scene = [[[GKScene alloc] init] autorelease];
    GKMockRootNode *root = [[[GKMockRootNode alloc] init] autorelease];
    GKGraph *g = [GKGraph graphWithNodes:@[ [GKGraphNode2D nodeWithPoint:(vector_float2){1.0f, 2.0f}] ]];
    scene.rootNode = root;
    [scene addEntity:e];
    [scene addGraph:g name:@"nav"];
    CHECK(scene.rootNode == root);
    CHECK(scene.entities.count == 1);
    CHECK([scene.graphs objectForKey:@"nav"] == g);
    CHECK([GKScene sceneWithFileNamed:@"nonexistent_scene_file"] == nil);

    NSError *err = nil;
    NSData *sceneData = [NSKeyedArchiver archivedDataWithRootObject:scene requiringSecureCoding:YES error:&err];
    CHECK(sceneData != nil && err == nil);
    GKScene *decodedScene = [NSKeyedUnarchiver unarchivedObjectOfClass:[GKScene class] fromData:sceneData error:&err];
    CHECK(decodedScene != nil && err == nil);
    CHECK(decodedScene.entities.count == 1);
    CHECK([decodedScene.graphs objectForKey:@"nav"] != nil);
    GKEntity *decEntity = [decodedScene.entities objectAtIndex:0];
    GKSCNNodeComponent *decScnComp = (GKSCNNodeComponent *)[decEntity componentForClass:[GKSCNNodeComponent class]];
    GKSKNodeComponent *decSkComp = (GKSKNodeComponent *)[decEntity componentForClass:[GKSKNodeComponent class]];
    CHECK(decScnComp != nil && decScnComp.node != nil);
    CHECK([((GKMockNode *)decScnComp.node).name isEqualToString:@"scn"]);
    CHECK(((GKMockNode *)decScnComp.node).entity == decEntity);
    CHECK(decSkComp != nil && decSkComp.node != nil);
    CHECK([((GKMockNode *)decSkComp.node).name isEqualToString:@"sk2"]);
    CHECK(((GKMockNode *)decSkComp.node).entity == decEntity);

    [scene removeEntity:e];
    [scene removeGraph:@"nav"];
    CHECK(scene.entities.count == 0);
    CHECK(scene.graphs.count == 0);
}

int main(void)
{
    @autoreleasepool {
        test_entity_and_component();
        test_graph_and_nodes();
        test_obstacle_graph();
        test_noise_nodes_and_scene();
    }

    if (gFailures == 0) {
        printf("PASS: gameplaykit_core\n");
    }
    return gFailures == 0 ? 0 : 1;
}
