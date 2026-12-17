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

@interface GKMockNode : NSObject
{
@private
    GKEntity *_entity;
}
@property (nonatomic, assign) GKEntity *entity;
@end

@implementation GKMockNode
- (GKEntity *)entity { return _entity; }
- (void)setEntity:(GKEntity *)entity { _entity = entity; }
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

    [graph removeAllObstacles];
    CHECK(graph.obstacles.count == 0);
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
    GKMockNode *mockSk = [[[GKMockNode alloc] init] autorelease];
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
