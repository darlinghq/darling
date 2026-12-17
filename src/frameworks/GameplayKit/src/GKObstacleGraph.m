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

#import "GKInternal.h"

static NSString *const kGKObstacleGraphObstaclesKey = @"_obstacles";
static NSString *const kGKObstacleGraphBufferRadiusKey = @"_bufferRadius";
static NSString *const kGKObstacleGraphNodeClassKey = @"_nodeClass";

static NSArray *gkConnectionKey(GKGraphNode2D *startNode, GKGraphNode2D *endNode)
{
    return [NSArray arrayWithObjects:
        [NSValue valueWithPointer:(const void *)startNode],
        [NSValue valueWithPointer:(const void *)endNode],
        nil];
}

@implementation GKObstacleGraph

+ (instancetype)graphWithObstacles:(NSArray<GKPolygonObstacle *> *)obstacles bufferRadius:(float)bufferRadius
{
    return [[[self alloc] initWithObstacles:obstacles bufferRadius:bufferRadius] autorelease];
}

- (instancetype)initWithObstacles:(NSArray<GKPolygonObstacle *> *)obstacles bufferRadius:(float)bufferRadius
{
    return [self initWithObstacles:obstacles bufferRadius:bufferRadius nodeClass:[GKGraphNode2D class]];
}

+ (instancetype)graphWithObstacles:(NSArray<GKPolygonObstacle *> *)obstacles
                      bufferRadius:(float)bufferRadius
                         nodeClass:(Class)nodeClass
{
    return [[[self alloc] initWithObstacles:obstacles bufferRadius:bufferRadius nodeClass:nodeClass] autorelease];
}

- (instancetype)init
{
    return [self initWithObstacles:[NSArray array] bufferRadius:0.0f nodeClass:[GKGraphNode2D class]];
}

- (instancetype)initWithObstacles:(NSArray<GKPolygonObstacle *> *)obstacles
                     bufferRadius:(float)bufferRadius
                        nodeClass:(Class)nodeClass
{
    if (nodeClass != Nil && ![nodeClass isSubclassOfClass:[GKGraphNode2D class]]) {
        [self release];
        [NSException raise:NSInvalidArgumentException
                    format:@"nodeClass %@ must be a subclass of GKGraphNode2D", NSStringFromClass(nodeClass)];
        return nil;
    }

    self = [super initWithNodes:[NSArray array]];
    if (self != nil) {
        _obstacles = [[NSMutableArray alloc] init];
        _nodesByObstacle = [[NSMutableDictionary alloc] init];
        _lockedConnections = [[NSMutableSet alloc] init];
        _bufferRadius = bufferRadius < 0.0f ? 0.0f : bufferRadius;
        _nodeClass = (nodeClass != Nil) ? nodeClass : [GKGraphNode2D class];
        [self addObstacles:obstacles];
    }
    return self;
}

- (void)dealloc
{
    [_obstacles release];
    _obstacles = nil;
    [_nodesByObstacle release];
    _nodesByObstacle = nil;
    [_lockedConnections release];
    _lockedConnections = nil;
    [super dealloc];
}

- (NSArray<GKPolygonObstacle *> *)obstacles
{
    return [[_obstacles copy] autorelease];
}

- (float)bufferRadius
{
    return _bufferRadius;
}

- (BOOL)_isSegmentVisibleFrom:(vector_float2)p
                           to:(vector_float2)q
            ignoringObstacles:(NSArray<GKPolygonObstacle *> *)ignoredObstacles
        ignoringBufferRadius:(NSArray<GKPolygonObstacle *> *)ignoredBufferObstacles
{
    for (GKPolygonObstacle *obs in _obstacles) {
        if (ignoredObstacles != nil && [ignoredObstacles indexOfObjectIdenticalTo:obs] != NSNotFound) {
            continue;
        }
        float radius = _bufferRadius;
        if (ignoredBufferObstacles != nil && [ignoredBufferObstacles indexOfObjectIdenticalTo:obs] != NSNotFound) {
            radius = 0.0f;
        }
        if (GKSegmentBlockedByObstacle(p, q, obs, radius)) {
            return NO;
        }
    }
    return YES;
}

- (void)_connectNode:(GKGraphNode2D *)node
   ignoringObstacles:(NSArray<GKPolygonObstacle *> *)ignoredObstacles
ignoringBufferRadius:(NSArray<GKPolygonObstacle *> *)ignoredBufferObstacles
{
    if (node == nil) {
        return;
    }
    vector_float2 p = [node position];
    for (GKGraphNode *cand in [self nodes]) {
        if (cand == node || ![cand isKindOfClass:[GKGraphNode2D class]]) {
            continue;
        }
        GKGraphNode2D *cand2D = (GKGraphNode2D *)cand;
        if ([self _isSegmentVisibleFrom:p
                                     to:[cand2D position]
                      ignoringObstacles:ignoredObstacles
                   ignoringBufferRadius:ignoredBufferObstacles]) {
            [node addConnectionsToNodes:[NSArray arrayWithObject:cand2D] bidirectional:YES];
        }
    }
}

- (void)connectNodeUsingObstacles:(GKGraphNode2D *)node
{
    [self _connectNode:node ignoringObstacles:nil ignoringBufferRadius:nil];
}

- (void)connectNodeUsingObstacles:(GKGraphNode2D *)node
                ignoringObstacles:(NSArray<GKPolygonObstacle *> *)obstaclesToIgnore
{
    [self _connectNode:node ignoringObstacles:obstaclesToIgnore ignoringBufferRadius:nil];
}

- (void)connectNodeUsingObstacles:(GKGraphNode2D *)node
   ignoringBufferRadiusOfObstacles:(NSArray<GKPolygonObstacle *> *)obstaclesBufferRadiusToIgnore
{
    [self _connectNode:node ignoringObstacles:nil ignoringBufferRadius:obstaclesBufferRadiusToIgnore];
}

- (void)addObstacles:(NSArray<GKPolygonObstacle *> *)obstacles
{
    if (obstacles == nil || [obstacles count] == 0) {
        return;
    }

    for (GKPolygonObstacle *obs in obstacles) {
        if (obs == nil || [_obstacles indexOfObjectIdenticalTo:obs] != NSNotFound) {
            continue;
        }
        [_obstacles addObject:obs];

        NSUInteger n = [obs vertexCount];
        NSMutableArray *obsNodes = [NSMutableArray arrayWithCapacity:n];
        if (n >= 3) {
            float area = GKPolygonSignedArea(obs);
            float windingSign = (area >= 0.0f) ? 1.0f : -1.0f;
            for (NSUInteger i = 0; i < n; i++) {
                vector_float2 pos = GKExtrudePolygonVertex(obs, i, windingSign, _bufferRadius);
                GKGraphNode2D *node = [[[_nodeClass alloc] initWithPoint:pos] autorelease];
                if (node != nil) {
                    [obsNodes addObject:node];
                }
            }
        }

        [_nodesByObstacle setObject:obsNodes forKey:[NSValue valueWithPointer:(const void *)obs]];

        for (GKGraphNode *n1 in [self nodes]) {
            if (![n1 isKindOfClass:[GKGraphNode2D class]]) {
                continue;
            }
            GKGraphNode2D *a = (GKGraphNode2D *)n1;
            for (GKGraphNode *n2 in [a connectedNodes]) {
                if (![n2 isKindOfClass:[GKGraphNode2D class]]) {
                    continue;
                }
                GKGraphNode2D *b = (GKGraphNode2D *)n2;
                if (![self isConnectionLockedFromNode:a toNode:b] &&
                    GKSegmentBlockedByObstacle([a position], [b position], obs, _bufferRadius)) {
                    [a removeConnectionsToNodes:[NSArray arrayWithObject:b] bidirectional:NO];
                }
            }
        }

        [self addNodes:obsNodes];
        for (GKGraphNode2D *obsNode in obsNodes) {
            [self connectNodeUsingObstacles:obsNode];
        }
    }
}

- (void)removeObstacles:(NSArray<GKPolygonObstacle *> *)obstacles
{
    if (obstacles == nil || [obstacles count] == 0) {
        return;
    }

    BOOL removedAny = NO;
    for (GKPolygonObstacle *obs in obstacles) {
        if (obs == nil || [_obstacles indexOfObjectIdenticalTo:obs] == NSNotFound) {
            continue;
        }
        removedAny = YES;
        NSValue *obsKey = [NSValue valueWithPointer:(const void *)obs];
        NSArray *obsNodes = [[[_nodesByObstacle objectForKey:obsKey] retain] autorelease];
        [_nodesByObstacle removeObjectForKey:obsKey];
        [_obstacles removeObjectIdenticalTo:obs];
        if (obsNodes != nil) {
            [self removeNodes:obsNodes];
            NSSet *removedSet = [NSSet setWithArray:obsNodes];
            NSMutableSet *toDiscard = [NSMutableSet set];
            for (NSArray *pair in _lockedConnections) {
                id a = (id)[[pair objectAtIndex:0] pointerValue];
                id b = (id)[[pair objectAtIndex:1] pointerValue];
                if ([removedSet containsObject:a] || [removedSet containsObject:b]) {
                    [toDiscard addObject:pair];
                }
            }
            [_lockedConnections minusSet:toDiscard];
        }
    }

    if (removedAny) {
        NSArray *remaining = [self nodes];
        NSUInteger count = [remaining count];
        for (NSUInteger i = 0; i < count; i++) {
            GKGraphNode *ni = [remaining objectAtIndex:i];
            if (![ni isKindOfClass:[GKGraphNode2D class]]) {
                continue;
            }
            GKGraphNode2D *a = (GKGraphNode2D *)ni;
            for (NSUInteger j = i + 1; j < count; j++) {
                GKGraphNode *nj = [remaining objectAtIndex:j];
                if (![nj isKindOfClass:[GKGraphNode2D class]]) {
                    continue;
                }
                GKGraphNode2D *b = (GKGraphNode2D *)nj;
                if ([self _isSegmentVisibleFrom:[a position] to:[b position] ignoringObstacles:nil ignoringBufferRadius:nil]) {
                    [a addConnectionsToNodes:[NSArray arrayWithObject:b] bidirectional:YES];
                }
            }
        }
    }
}

- (void)removeAllObstacles
{
    [self removeObstacles:[self obstacles]];
}

- (NSArray<GKGraphNode2D *> *)nodesForObstacle:(GKPolygonObstacle *)obstacle
{
    if (obstacle == nil) {
        return [NSArray array];
    }
    NSArray *nodes = [_nodesByObstacle objectForKey:[NSValue valueWithPointer:(const void *)obstacle]];
    return nodes != nil ? [[nodes copy] autorelease] : [NSArray array];
}

- (void)lockConnectionFromNode:(GKGraphNode2D *)startNode toNode:(GKGraphNode2D *)endNode
{
    if (startNode != nil && endNode != nil) {
        [_lockedConnections addObject:gkConnectionKey(startNode, endNode)];
    }
}

- (void)unlockConnectionFromNode:(GKGraphNode2D *)startNode toNode:(GKGraphNode2D *)endNode
{
    if (startNode != nil && endNode != nil) {
        [_lockedConnections removeObject:gkConnectionKey(startNode, endNode)];
    }
}

- (BOOL)isConnectionLockedFromNode:(GKGraphNode2D *)startNode toNode:(GKGraphNode2D *)endNode
{
    if (startNode == nil || endNode == nil) {
        return NO;
    }
    return [_lockedConnections containsObject:gkConnectionKey(startNode, endNode)];
}

- (Class)classForGenericArgumentAtIndex:(NSUInteger)index
{
    (void)index;
    return _nodeClass != Nil ? _nodeClass : [GKGraphNode2D class];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithObstacles:[self obstacles]
                                                    bufferRadius:_bufferRadius
                                                       nodeClass:_nodeClass];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    NSString *className = NSStringFromClass(_nodeClass != Nil ? _nodeClass : [GKGraphNode2D class]);
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_obstacles forKey:kGKObstacleGraphObstaclesKey];
        [coder encodeFloat:_bufferRadius forKey:kGKObstacleGraphBufferRadiusKey];
        [coder encodeObject:className forKey:kGKObstacleGraphNodeClassKey];
    } else {
        [coder encodeObject:_obstacles];
        float r = _bufferRadius;
        [coder encodeValueOfObjCType:@encode(float) at:&r];
        [coder encodeObject:className];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    id decodedObstacles = nil;
    float radius = 0.0f;
    id decodedClassName = nil;
    if ([coder allowsKeyedCoding]) {
        NSSet *obsClasses = [NSSet setWithObjects:[NSArray class], [GKPolygonObstacle class], nil];
        decodedObstacles = [coder decodeObjectOfClasses:obsClasses forKey:kGKObstacleGraphObstaclesKey];
        radius = [coder decodeFloatForKey:kGKObstacleGraphBufferRadiusKey];
        decodedClassName = [coder decodeObjectOfClass:[NSString class] forKey:kGKObstacleGraphNodeClassKey];
    } else {
        decodedObstacles = [coder decodeObject];
        [coder decodeValueOfObjCType:@encode(float) at:&radius];
        decodedClassName = [coder decodeObject];
    }

    if ([coder error] != nil || (decodedObstacles != nil && ![decodedObstacles isKindOfClass:[NSArray class]])) {
        [self release];
        return nil;
    }

    for (id item in (NSArray *)decodedObstacles) {
        if (![item isKindOfClass:[GKPolygonObstacle class]]) {
            [self release];
            return nil;
        }
    }

    Class nodeCls = [GKGraphNode2D class];
    if ([decodedClassName isKindOfClass:[NSString class]]) {
        Class candidate = NSClassFromString((NSString *)decodedClassName);
        if (candidate != Nil && [candidate isSubclassOfClass:[GKGraphNode2D class]]) {
            nodeCls = candidate;
        }
    }

    return [self initWithObstacles:(decodedObstacles ?: [NSArray array])
                      bufferRadius:radius
                         nodeClass:nodeCls];
}

@end
