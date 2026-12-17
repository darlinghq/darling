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
static NSString *const kGKObstacleGraphObsNodesKey = @"_nodesByObstacle";
static NSString *const kGKObstacleGraphLockedKey = @"_lockedConnections";
static NSString *const kGKObstacleGraphManagedKey = @"_managedNodes";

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
        _bufferRadius = (bufferRadius > 0.0f) ? bufferRadius : 0.0f;
        _nodeClass = (nodeClass != Nil) ? nodeClass : [GKGraphNode2D class];
        [self addObstacles:obstacles];
    }
    return self;
}

- (NSMutableSet *)_managedNodeKeys
{
    NSMutableSet *set = [_nodesByObstacle objectForKey:[NSNull null]];
    if (set == nil) {
        set = [[NSMutableSet alloc] init];
        [_nodesByObstacle setObject:set forKey:[NSNull null]];
        [set release];
    }
    return set;
}

- (void)dealloc
{
    for (GKPolygonObstacle *obs in _obstacles) {
        NSArray *obsNodes = [_nodesByObstacle objectForKey:[NSValue valueWithPointer:(const void *)obs]];
        for (GKGraphNode *node in obsNodes) {
            [node removeConnectionsToNodes:[node connectedNodes] bidirectional:YES];
        }
    }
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
    [[self _managedNodeKeys] addObject:[NSValue valueWithPointer:(const void *)node]];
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

- (void)removeNodes:(NSArray<GKGraphNode *> *)nodes
{
    if (nodes == nil || [nodes count] == 0) {
        return;
    }

    NSMutableSet *removedSet = [NSMutableSet set];
    NSMutableSet *removedKeys = [NSMutableSet set];
    for (GKGraphNode *node in nodes) {
        if (node != nil) {
            [removedSet addObject:node];
            [removedKeys addObject:[NSValue valueWithPointer:(const void *)node]];
        }
    }

    [[self _managedNodeKeys] minusSet:removedKeys];

    for (GKPolygonObstacle *obs in _obstacles) {
        NSValue *obsKey = [NSValue valueWithPointer:(const void *)obs];
        NSArray *obsNodes = [_nodesByObstacle objectForKey:obsKey];
        if (obsNodes == nil || [obsNodes count] == 0) {
            continue;
        }
        NSMutableArray *filtered = [NSMutableArray arrayWithCapacity:[obsNodes count]];
        for (GKGraphNode *n in obsNodes) {
            if (![removedSet containsObject:n]) {
                [filtered addObject:n];
            }
        }
        [_nodesByObstacle setObject:filtered forKey:obsKey];
    }

    NSMutableSet *toDiscard = [NSMutableSet set];
    for (NSArray *pair in _lockedConnections) {
        id a = (id)[[pair objectAtIndex:0] pointerValue];
        id b = (id)[[pair objectAtIndex:1] pointerValue];
        if ([removedSet containsObject:a] || [removedSet containsObject:b]) {
            [toDiscard addObject:pair];
        }
    }
    [_lockedConnections minusSet:toDiscard];

    [super removeNodes:nodes];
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
        NSMutableSet *managed = [self _managedNodeKeys];
        for (GKGraphNode2D *obsNode in obsNodes) {
            [managed addObject:[NSValue valueWithPointer:(const void *)obsNode]];
        }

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

    NSMutableArray *removedObstacles = [NSMutableArray array];
    for (GKPolygonObstacle *obs in obstacles) {
        if (obs == nil || [_obstacles indexOfObjectIdenticalTo:obs] == NSNotFound) {
            continue;
        }
        [removedObstacles addObject:obs];
        NSValue *obsKey = [NSValue valueWithPointer:(const void *)obs];
        NSArray *obsNodes = [[[_nodesByObstacle objectForKey:obsKey] retain] autorelease];
        [_nodesByObstacle removeObjectForKey:obsKey];
        [_obstacles removeObjectIdenticalTo:obs];
        if (obsNodes != nil) {
            [self removeNodes:obsNodes];
        }
    }

    if ([removedObstacles count] > 0) {
        NSSet *managed = [self _managedNodeKeys];
        NSArray *remaining = [self nodes];
        NSUInteger count = [remaining count];
        for (NSUInteger i = 0; i < count; i++) {
            GKGraphNode *ni = [remaining objectAtIndex:i];
            if (![ni isKindOfClass:[GKGraphNode2D class]] ||
                ![managed containsObject:[NSValue valueWithPointer:(const void *)ni]]) {
                continue;
            }
            GKGraphNode2D *a = (GKGraphNode2D *)ni;
            for (NSUInteger j = i + 1; j < count; j++) {
                GKGraphNode *nj = [remaining objectAtIndex:j];
                if (![nj isKindOfClass:[GKGraphNode2D class]] ||
                    ![managed containsObject:[NSValue valueWithPointer:(const void *)nj]]) {
                    continue;
                }
                GKGraphNode2D *b = (GKGraphNode2D *)nj;
                if ([[a connectedNodes] indexOfObjectIdenticalTo:b] != NSNotFound &&
                    [[b connectedNodes] indexOfObjectIdenticalTo:a] != NSNotFound) {
                    continue;
                }
                BOOL blockedByRemoved = NO;
                for (GKPolygonObstacle *remObs in removedObstacles) {
                    if (GKSegmentBlockedByObstacle([a position], [b position], remObs, _bufferRadius)) {
                        blockedByRemoved = YES;
                        break;
                    }
                }
                if (blockedByRemoved &&
                    [self _isSegmentVisibleFrom:[a position] to:[b position] ignoringObstacles:nil ignoringBufferRadius:nil]) {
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
    GKObstacleGraph *copy = [[[self class] allocWithZone:zone] initWithObstacles:[self obstacles]
                                                                    bufferRadius:_bufferRadius
                                                                       nodeClass:_nodeClass];
    if (copy == nil) {
        return nil;
    }

    NSMutableDictionary *nodeMap = [NSMutableDictionary dictionary];
    for (GKPolygonObstacle *obs in _obstacles) {
        NSArray *srcObsNodes = [self nodesForObstacle:obs];
        NSArray *dstObsNodes = [copy nodesForObstacle:obs];
        NSUInteger count = [srcObsNodes count] < [dstObsNodes count] ? [srcObsNodes count] : [dstObsNodes count];
        for (NSUInteger i = 0; i < count; i++) {
            [nodeMap setObject:[dstObsNodes objectAtIndex:i]
                        forKey:[NSValue valueWithPointer:(const void *)[srcObsNodes objectAtIndex:i]]];
        }
    }

    NSSet *managed = [self _managedNodeKeys];
    NSMutableSet *copyManaged = [copy _managedNodeKeys];
    for (GKGraphNode *node in [self nodes]) {
        NSValue *key = [NSValue valueWithPointer:(const void *)node];
        if ([nodeMap objectForKey:key] != nil) {
            continue;
        }
        GKGraphNode *cloned = nil;
        if ([node isKindOfClass:[GKGraphNode2D class]]) {
            cloned = [[[node class] allocWithZone:zone] initWithPoint:[(GKGraphNode2D *)node position]];
        } else {
            cloned = [[[node class] allocWithZone:zone] init];
        }
        if (cloned != nil) {
            [copy addNodes:[NSArray arrayWithObject:cloned]];
            [nodeMap setObject:cloned forKey:key];
            if ([managed containsObject:key]) {
                [copyManaged addObject:[NSValue valueWithPointer:(const void *)cloned]];
            }
            [cloned release];
        }
    }

    for (GKGraphNode *dstNode in [copy nodes]) {
        [dstNode removeConnectionsToNodes:[dstNode connectedNodes] bidirectional:NO];
    }
    for (GKGraphNode *srcNode in [self nodes]) {
        GKGraphNode *dstSrc = [nodeMap objectForKey:[NSValue valueWithPointer:(const void *)srcNode]];
        if (dstSrc == nil) {
            continue;
        }
        NSMutableArray *dstTargets = [NSMutableArray array];
        for (GKGraphNode *srcTarget in [srcNode connectedNodes]) {
            GKGraphNode *dstTarget = [nodeMap objectForKey:[NSValue valueWithPointer:(const void *)srcTarget]];
            if (dstTarget != nil) {
                [dstTargets addObject:dstTarget];
            }
        }
        [dstSrc addConnectionsToNodes:dstTargets bidirectional:NO];
    }

    for (NSArray *pair in _lockedConnections) {
        GKGraphNode2D *dstA = [nodeMap objectForKey:[pair objectAtIndex:0]];
        GKGraphNode2D *dstB = [nodeMap objectForKey:[pair objectAtIndex:1]];
        if (dstA != nil && dstB != nil) {
            [copy lockConnectionFromNode:dstA toNode:dstB];
        }
    }
    return copy;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    NSString *className = NSStringFromClass(_nodeClass != Nil ? _nodeClass : [GKGraphNode2D class]);
    NSMutableArray *obsNodeLists = [NSMutableArray arrayWithCapacity:[_obstacles count]];
    for (GKPolygonObstacle *obs in _obstacles) {
        [obsNodeLists addObject:[self nodesForObstacle:obs]];
    }
    NSMutableArray *lockedPairs = [NSMutableArray arrayWithCapacity:[_lockedConnections count]];
    for (NSArray *pair in _lockedConnections) {
        id a = (id)[[pair objectAtIndex:0] pointerValue];
        id b = (id)[[pair objectAtIndex:1] pointerValue];
        if (a != nil && b != nil) {
            [lockedPairs addObject:[NSArray arrayWithObjects:a, b, nil]];
        }
    }
    NSSet *managed = [self _managedNodeKeys];
    NSMutableArray *managedNodes = [NSMutableArray array];
    for (GKGraphNode *n in [self nodes]) {
        if ([managed containsObject:[NSValue valueWithPointer:(const void *)n]]) {
            [managedNodes addObject:n];
        }
    }

    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_obstacles forKey:kGKObstacleGraphObstaclesKey];
        [coder encodeFloat:_bufferRadius forKey:kGKObstacleGraphBufferRadiusKey];
        [coder encodeObject:className forKey:kGKObstacleGraphNodeClassKey];
        [coder encodeObject:obsNodeLists forKey:kGKObstacleGraphObsNodesKey];
        [coder encodeObject:lockedPairs forKey:kGKObstacleGraphLockedKey];
        [coder encodeObject:managedNodes forKey:kGKObstacleGraphManagedKey];
    } else {
        [coder encodeObject:_obstacles];
        float r = _bufferRadius;
        [coder encodeValueOfObjCType:@encode(float) at:&r];
        [coder encodeObject:className];
        [coder encodeObject:obsNodeLists];
        [coder encodeObject:lockedPairs];
        [coder encodeObject:managedNodes];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self == nil) {
        return nil;
    }

    id decodedObstacles = nil;
    float radius = 0.0f;
    id decodedClassName = nil;
    id decodedObsNodes = nil;
    id decodedLocked = nil;
    id decodedManaged = nil;
    if ([coder allowsKeyedCoding]) {
        NSSet *obsClasses = [NSSet setWithObjects:[NSArray class], [GKPolygonObstacle class], nil];
        NSSet *nodeArrayClasses = [NSSet setWithObjects:[NSArray class], [GKGraphNode class], nil];
        decodedObstacles = [coder decodeObjectOfClasses:obsClasses forKey:kGKObstacleGraphObstaclesKey];
        radius = [coder decodeFloatForKey:kGKObstacleGraphBufferRadiusKey];
        decodedClassName = [coder decodeObjectOfClass:[NSString class] forKey:kGKObstacleGraphNodeClassKey];
        decodedObsNodes = [coder decodeObjectOfClasses:nodeArrayClasses forKey:kGKObstacleGraphObsNodesKey];
        decodedLocked = [coder decodeObjectOfClasses:nodeArrayClasses forKey:kGKObstacleGraphLockedKey];
        decodedManaged = [coder decodeObjectOfClasses:nodeArrayClasses forKey:kGKObstacleGraphManagedKey];
    } else {
        decodedObstacles = [coder decodeObject];
        [coder decodeValueOfObjCType:@encode(float) at:&radius];
        decodedClassName = [coder decodeObject];
        decodedObsNodes = [coder decodeObject];
        decodedLocked = [coder decodeObject];
        decodedManaged = [coder decodeObject];
    }

    if ([coder error] != nil ||
        (decodedObstacles != nil && ![decodedObstacles isKindOfClass:[NSArray class]]) ||
        (decodedObsNodes != nil && ![decodedObsNodes isKindOfClass:[NSArray class]]) ||
        (decodedLocked != nil && ![decodedLocked isKindOfClass:[NSArray class]]) ||
        (decodedManaged != nil && ![decodedManaged isKindOfClass:[NSArray class]])) {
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

    _obstacles = [[NSMutableArray alloc] initWithArray:(decodedObstacles ?: [NSArray array])];
    _nodesByObstacle = [[NSMutableDictionary alloc] init];
    _lockedConnections = [[NSMutableSet alloc] init];
    _bufferRadius = (radius > 0.0f) ? radius : 0.0f;
    _nodeClass = nodeCls;

    if (decodedObsNodes != nil && [(NSArray *)decodedObsNodes count] == [_obstacles count]) {
        for (NSUInteger i = 0; i < [_obstacles count]; i++) {
            id list = [(NSArray *)decodedObsNodes objectAtIndex:i];
            if (![list isKindOfClass:[NSArray class]]) {
                [self release];
                return nil;
            }
            for (id n in (NSArray *)list) {
                if (![n isKindOfClass:[GKGraphNode2D class]]) {
                    [self release];
                    return nil;
                }
            }
            [_nodesByObstacle setObject:list
                                 forKey:[NSValue valueWithPointer:(const void *)[_obstacles objectAtIndex:i]]];
        }
    }

    for (id pair in (NSArray *)decodedLocked) {
        if ([pair isKindOfClass:[NSArray class]] && [(NSArray *)pair count] == 2) {
            id a = [(NSArray *)pair objectAtIndex:0];
            id b = [(NSArray *)pair objectAtIndex:1];
            if ([a isKindOfClass:[GKGraphNode2D class]] && [b isKindOfClass:[GKGraphNode2D class]]) {
                [self lockConnectionFromNode:(GKGraphNode2D *)a toNode:(GKGraphNode2D *)b];
            }
        }
    }

    NSMutableSet *managed = [self _managedNodeKeys];
    for (id n in (NSArray *)decodedManaged) {
        if ([n isKindOfClass:[GKGraphNode class]]) {
            [managed addObject:[NSValue valueWithPointer:(const void *)n]];
        }
    }

    return self;
}

@end
