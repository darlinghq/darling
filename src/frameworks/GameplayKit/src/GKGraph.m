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

#import <GameplayKit/GKGraph.h>
#import <GameplayKit/GKGraphNode.h>
#include <float.h>

static NSString *const kGKGraphNodesKey = @"_nodes";

@implementation GKGraph

+ (instancetype)graphWithNodes:(NSArray<GKGraphNode *> *)nodes
{
    return [[[self alloc] initWithNodes:nodes] autorelease];
}

- (instancetype)init
{
    return [self initWithNodes:[NSArray array]];
}

- (instancetype)initWithNodes:(NSArray<GKGraphNode *> *)nodes
{
    self = [super init];
    if (self != nil) {
        _nodes = [[NSMutableArray alloc] init];
        [self addNodes:nodes];
    }
    return self;
}

- (void)dealloc
{
    [_nodes release];
    _nodes = nil;
    [super dealloc];
}

- (NSArray<GKGraphNode *> *)nodes
{
    return [[_nodes copy] autorelease];
}

- (void)addNodes:(NSArray<GKGraphNode *> *)nodes
{
    for (GKGraphNode *node in nodes) {
        if (node != nil && [_nodes indexOfObjectIdenticalTo:node] == NSNotFound) {
            [_nodes addObject:node];
        }
    }
}

- (void)removeNodes:(NSArray<GKGraphNode *> *)nodes
{
    for (GKGraphNode *node in nodes) {
        if (node == nil) {
            continue;
        }
        [[node retain] autorelease];
        [_nodes removeObjectIdenticalTo:node];
        [node removeConnectionsToNodes:[node connectedNodes] bidirectional:NO];
        for (GKGraphNode *other in _nodes) {
            [other removeConnectionsToNodes:[NSArray arrayWithObject:node] bidirectional:NO];
        }
    }
}

- (void)connectNodeToLowestCostNode:(GKGraphNode *)node bidirectional:(BOOL)bidirectional
{
    if (node == nil) {
        return;
    }

    GKGraphNode *bestNode = nil;
    float bestCost = FLT_MAX;
    for (GKGraphNode *candidate in _nodes) {
        if (candidate == node) {
            continue;
        }
        float cost = [node costToNode:candidate];
        if (bestNode == nil || cost < bestCost) {
            bestCost = cost;
            bestNode = candidate;
        }
    }

    if (bestNode != nil) {
        [node addConnectionsToNodes:[NSArray arrayWithObject:bestNode] bidirectional:bidirectional];
    }
}

- (NSArray<__kindof GKGraphNode *> *)findPathFromNode:(GKGraphNode *)startNode toNode:(GKGraphNode *)endNode
{
    if (startNode == nil || endNode == nil) {
        return [NSArray array];
    }
    if ([_nodes indexOfObjectIdenticalTo:startNode] == NSNotFound ||
        [_nodes indexOfObjectIdenticalTo:endNode] == NSNotFound) {
        return [NSArray array];
    }
    return [startNode findPathToNode:endNode];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithNodes:_nodes];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_nodes forKey:kGKGraphNodesKey];
    } else {
        [coder encodeObject:_nodes];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [self init];
    if (self == nil) {
        return nil;
    }

    id decoded = nil;
    if ([coder allowsKeyedCoding]) {
        NSSet *allowed = [NSSet setWithObjects:[NSArray class], [GKGraphNode class], nil];
        decoded = [coder decodeObjectOfClasses:allowed forKey:kGKGraphNodesKey];
    } else {
        decoded = [coder decodeObject];
    }

    if ([coder error] != nil || (decoded != nil && ![decoded isKindOfClass:[NSArray class]])) {
        [self release];
        return nil;
    }

    for (id item in (NSArray *)decoded) {
        if (![item isKindOfClass:[GKGraphNode class]]) {
            [self release];
            return nil;
        }
    }
    [self addNodes:(NSArray *)decoded];

    return self;
}

@end
