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

#import <GameplayKit/GKGraphNode.h>
#include <float.h>

static NSString *const kGKGraphNodeConnectedNodesKey = @"_connectedNodes";
static NSString *const kGKGraphNode2DPosXKey = @"_positionX";
static NSString *const kGKGraphNode2DPosYKey = @"_positionY";

@implementation GKGraphNode

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _connectedNodes = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_connectedNodes release];
    _connectedNodes = nil;
    [super dealloc];
}

- (NSArray<GKGraphNode *> *)connectedNodes
{
    return [[_connectedNodes copy] autorelease];
}

- (void)addConnectionsToNodes:(NSArray<GKGraphNode *> *)nodes bidirectional:(BOOL)bidirectional
{
    for (GKGraphNode *node in nodes) {
        if (node == nil) {
            continue;
        }
        if ([_connectedNodes indexOfObjectIdenticalTo:node] == NSNotFound) {
            [_connectedNodes addObject:node];
        }
        if (bidirectional && node != self) {
            [node addConnectionsToNodes:[NSArray arrayWithObject:self] bidirectional:NO];
        }
    }
}

- (void)removeConnectionsToNodes:(NSArray<GKGraphNode *> *)nodes bidirectional:(BOOL)bidirectional
{
    for (GKGraphNode *node in nodes) {
        if (node == nil) {
            continue;
        }
        [_connectedNodes removeObjectIdenticalTo:node];
        if (bidirectional && node != self) {
            [node removeConnectionsToNodes:[NSArray arrayWithObject:self] bidirectional:NO];
        }
    }
}

- (float)estimatedCostToNode:(GKGraphNode *)node
{
    (void)node;
    return 0.0f;
}

- (float)costToNode:(GKGraphNode *)node
{
    if (node == self) {
        return 0.0f;
    }
    return 1.0f;
}

- (NSArray<__kindof GKGraphNode *> *)findPathToNode:(GKGraphNode *)goalNode
{
    if (goalNode == nil) {
        return [NSArray array];
    }
    if (self == goalNode) {
        return [NSArray arrayWithObject:self];
    }

    NSMutableArray *openSet = [NSMutableArray arrayWithObject:self];
    NSMutableSet *openLookup = [NSMutableSet setWithObject:[NSValue valueWithPointer:(const void *)self]];
    NSMutableSet *closedSet = [NSMutableSet set];
    NSMutableDictionary *cameFrom = [NSMutableDictionary dictionary];
    NSMutableDictionary *gScore = [NSMutableDictionary dictionary];
    NSMutableDictionary *fScore = [NSMutableDictionary dictionary];

    NSValue *startKey = [NSValue valueWithPointer:(const void *)self];
    [gScore setObject:[NSNumber numberWithFloat:0.0f] forKey:startKey];
    [fScore setObject:[NSNumber numberWithFloat:[self estimatedCostToNode:goalNode]] forKey:startKey];

    while ([openSet count] > 0) {
        NSUInteger bestIdx = 0;
        GKGraphNode *current = [openSet objectAtIndex:0];
        NSValue *currentKey = [NSValue valueWithPointer:(const void *)current];
        float bestF = [[fScore objectForKey:currentKey] floatValue];

        NSUInteger count = [openSet count];
        for (NSUInteger i = 1; i < count; i++) {
            GKGraphNode *cand = [openSet objectAtIndex:i];
            NSValue *candKey = [NSValue valueWithPointer:(const void *)cand];
            NSNumber *candFNum = [fScore objectForKey:candKey];
            float candF = candFNum != nil ? [candFNum floatValue] : FLT_MAX;
            if (candF < bestF) {
                bestF = candF;
                bestIdx = i;
                current = cand;
                currentKey = candKey;
            }
        }

        if (current == goalNode) {
            NSMutableArray *path = [NSMutableArray array];
            GKGraphNode *step = current;
            while (step != nil) {
                [path insertObject:step atIndex:0];
                NSValue *stepKey = [NSValue valueWithPointer:(const void *)step];
                step = [cameFrom objectForKey:stepKey];
            }
            return path;
        }

        [openSet removeObjectAtIndex:bestIdx];
        [openLookup removeObject:currentKey];
        [closedSet addObject:currentKey];

        float currentG = [[gScore objectForKey:currentKey] floatValue];
        NSArray *neighbors = [current connectedNodes];
        for (GKGraphNode *neighbor in neighbors) {
            NSValue *neighborKey = [NSValue valueWithPointer:(const void *)neighbor];
            if ([closedSet containsObject:neighborKey]) {
                continue;
            }

            float stepCost = [current costToNode:neighbor];
            if (stepCost < 0.0f) {
                stepCost = 0.0f;
            }
            float tentativeG = currentG + stepCost;

            NSNumber *existingGNum = [gScore objectForKey:neighborKey];
            if (existingGNum == nil || tentativeG < [existingGNum floatValue]) {
                [cameFrom setObject:current forKey:neighborKey];
                [gScore setObject:[NSNumber numberWithFloat:tentativeG] forKey:neighborKey];
                float est = [neighbor estimatedCostToNode:goalNode];
                [fScore setObject:[NSNumber numberWithFloat:(tentativeG + est)] forKey:neighborKey];
                if (![openLookup containsObject:neighborKey]) {
                    [openSet addObject:neighbor];
                    [openLookup addObject:neighborKey];
                }
            }
        }
    }

    return [NSArray array];
}

- (NSArray<__kindof GKGraphNode *> *)findPathFromNode:(GKGraphNode *)startNode
{
    if (startNode == nil) {
        return [NSArray array];
    }
    return [startNode findPathToNode:self];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_connectedNodes forKey:kGKGraphNodeConnectedNodesKey];
    } else {
        [coder encodeObject:_connectedNodes];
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
        decoded = [coder decodeObjectOfClasses:allowed forKey:kGKGraphNodeConnectedNodesKey];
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
        [_connectedNodes addObject:item];
    }

    return self;
}

@end

@implementation GKGraphNode2D

+ (instancetype)nodeWithPoint:(vector_float2)point
{
    return [[[self alloc] initWithPoint:point] autorelease];
}

- (instancetype)init
{
    return [self initWithPoint:(vector_float2){0.0f, 0.0f}];
}

- (instancetype)initWithPoint:(vector_float2)point
{
    self = [super init];
    if (self != nil) {
        _position = point;
    }
    return self;
}

- (vector_float2)position
{
    return _position;
}

- (void)setPosition:(vector_float2)position
{
    _position = position;
}

- (float)estimatedCostToNode:(GKGraphNode *)node
{
    if ([node isKindOfClass:[GKGraphNode2D class]]) {
        return simd_distance(_position, [(GKGraphNode2D *)node position]);
    }
    return [super estimatedCostToNode:node];
}

- (float)costToNode:(GKGraphNode *)node
{
    if (node == self) {
        return 0.0f;
    }
    if ([node isKindOfClass:[GKGraphNode2D class]]) {
        return simd_distance(_position, [(GKGraphNode2D *)node position]);
    }
    return [super costToNode:node];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeFloat:_position.x forKey:kGKGraphNode2DPosXKey];
        [coder encodeFloat:_position.y forKey:kGKGraphNode2DPosYKey];
    } else {
        float x = _position.x;
        float y = _position.y;
        [coder encodeValueOfObjCType:@encode(float) at:&x];
        [coder encodeValueOfObjCType:@encode(float) at:&y];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self == nil) {
        return nil;
    }

    if ([coder allowsKeyedCoding]) {
        _position.x = [coder decodeFloatForKey:kGKGraphNode2DPosXKey];
        _position.y = [coder decodeFloatForKey:kGKGraphNode2DPosYKey];
    } else {
        float x = 0.0f;
        float y = 0.0f;
        [coder decodeValueOfObjCType:@encode(float) at:&x];
        [coder decodeValueOfObjCType:@encode(float) at:&y];
        _position = (vector_float2){x, y};
    }
    return self;
}

@end
