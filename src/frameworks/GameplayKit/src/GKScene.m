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

#import <GameplayKit/GKScene.h>
#import <GameplayKit/GKEntity.h>
#import <GameplayKit/GKGraph.h>

static NSString *const kGKSceneEntitiesKey = @"_entities";
static NSString *const kGKSceneGraphsKey = @"_graphs";

@implementation GKScene

+ (instancetype)sceneWithFileNamed:(NSString *)filename
{
    if (filename == nil || [filename length] == 0) {
        return nil;
    }

    NSBundle *bundle = [NSBundle mainBundle];
    NSString *path = [bundle pathForResource:filename ofType:nil];
    if (path == nil && [[filename pathExtension] length] == 0) {
        path = [bundle pathForResource:filename ofType:@"gks"];
    }
    if (path == nil && [[NSFileManager defaultManager] fileExistsAtPath:filename]) {
        path = filename;
    }
    if (path == nil) {
        return nil;
    }

    NSData *data = [NSData dataWithContentsOfFile:path];
    if (data == nil) {
        return nil;
    }

    NSError *error = nil;
    GKScene *scene = [NSKeyedUnarchiver unarchivedObjectOfClass:[GKScene class]
                                                       fromData:data
                                                          error:&error];
    if (scene == nil || error != nil) {
        return nil;
    }
    return scene;
}

+ (instancetype)sceneWithFileNamed:(NSString *)filename rootNode:(id<GKSceneRootNodeType>)rootNode
{
    GKScene *scene = [self sceneWithFileNamed:filename];
    if (scene != nil) {
        [scene setRootNode:rootNode];
    }
    return scene;
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _entities = [[NSMutableArray alloc] init];
        _graphs = [[NSMutableDictionary alloc] init];
        _rootNode = nil;
    }
    return self;
}

- (void)dealloc
{
    [_entities release];
    _entities = nil;
    [_graphs release];
    _graphs = nil;
    [_rootNode release];
    _rootNode = nil;
    [super dealloc];
}

- (NSArray<GKEntity *> *)entities
{
    return [[_entities copy] autorelease];
}

- (id<GKSceneRootNodeType>)rootNode
{
    return [[_rootNode retain] autorelease];
}

- (void)setRootNode:(id<GKSceneRootNodeType>)rootNode
{
    if (_rootNode != rootNode) {
        [_rootNode release];
        _rootNode = [rootNode retain];
    }
}

- (NSDictionary<NSString *, GKGraph *> *)graphs
{
    return [[_graphs copy] autorelease];
}

- (void)addEntity:(GKEntity *)entity
{
    if (entity != nil && [_entities indexOfObjectIdenticalTo:entity] == NSNotFound) {
        [_entities addObject:entity];
    }
}

- (void)removeEntity:(GKEntity *)entity
{
    if (entity != nil) {
        [_entities removeObjectIdenticalTo:entity];
    }
}

- (void)addGraph:(GKGraph *)graph name:(NSString *)name
{
    if (graph != nil && name != nil) {
        [_graphs setObject:graph forKey:name];
    }
}

- (void)removeGraph:(NSString *)name
{
    if (name != nil) {
        [_graphs removeObjectForKey:name];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    GKScene *copy = [[[self class] allocWithZone:zone] init];
    if (copy == nil) {
        return nil;
    }

    for (GKEntity *entity in _entities) {
        GKEntity *entityCopy = [entity copyWithZone:zone];
        if (entityCopy != nil) {
            [copy addEntity:entityCopy];
            [entityCopy release];
        }
    }

    for (NSString *name in _graphs) {
        GKGraph *graph = [_graphs objectForKey:name];
        GKGraph *graphCopy = [graph copyWithZone:zone];
        if (graphCopy != nil) {
            [copy addGraph:graphCopy name:name];
            [graphCopy release];
        }
    }

    [copy setRootNode:_rootNode];
    return copy;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_entities forKey:kGKSceneEntitiesKey];
        [coder encodeObject:_graphs forKey:kGKSceneGraphsKey];
    } else {
        [coder encodeObject:_entities];
        [coder encodeObject:_graphs];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [self init];
    if (self == nil) {
        return nil;
    }

    id decodedEntities = nil;
    id decodedGraphs = nil;
    if ([coder allowsKeyedCoding]) {
        NSSet *entityClasses = [NSSet setWithObjects:[NSArray class], [GKEntity class], nil];
        NSSet *graphClasses = [NSSet setWithObjects:[NSDictionary class], [NSString class], [GKGraph class], nil];
        decodedEntities = [coder decodeObjectOfClasses:entityClasses forKey:kGKSceneEntitiesKey];
        decodedGraphs = [coder decodeObjectOfClasses:graphClasses forKey:kGKSceneGraphsKey];
    } else {
        decodedEntities = [coder decodeObject];
        decodedGraphs = [coder decodeObject];
    }

    if ([coder error] != nil ||
        (decodedEntities != nil && ![decodedEntities isKindOfClass:[NSArray class]]) ||
        (decodedGraphs != nil && ![decodedGraphs isKindOfClass:[NSDictionary class]])) {
        [self release];
        return nil;
    }

    for (id item in (NSArray *)decodedEntities) {
        if (![item isKindOfClass:[GKEntity class]]) {
            [self release];
            return nil;
        }
        [self addEntity:(GKEntity *)item];
    }

    NSDictionary *graphDict = (NSDictionary *)decodedGraphs;
    for (id key in graphDict) {
        id val = [graphDict objectForKey:key];
        if (![key isKindOfClass:[NSString class]] || ![val isKindOfClass:[GKGraph class]]) {
            [self release];
            return nil;
        }
        [self addGraph:(GKGraph *)val name:(NSString *)key];
    }

    return self;
}

@end
