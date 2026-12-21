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

#ifndef _GAMEPLAYKIT_GKSCENE_H_
#define _GAMEPLAYKIT_GKSCENE_H_

#import <GameplayKit/GameplayKitBase.h>

@class GKEntity, GKGraph;

NS_ASSUME_NONNULL_BEGIN

@protocol GKSceneRootNodeType <NSObject>
@end

GK_DEFAULT GK_BASE_AVAILABILITY_2
@interface GKScene : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSMutableArray *_entities;
    NSMutableDictionary *_graphs;
    id<GKSceneRootNodeType> _rootNode;
}

+ (nullable instancetype)sceneWithFileNamed:(NSString *)filename;
+ (nullable instancetype)sceneWithFileNamed:(NSString *)filename rootNode:(id<GKSceneRootNodeType>)rootNode;

@property (nonatomic, readonly) NSArray<GKEntity *> *entities;
@property (nonatomic, strong, nullable) id<GKSceneRootNodeType> rootNode;
@property (nonatomic, readonly) NSDictionary<NSString *, GKGraph *> *graphs;

- (void)addEntity:(GKEntity *)entity;
- (void)removeEntity:(GKEntity *)entity;
- (void)addGraph:(GKGraph *)graph name:(NSString *)name;
- (void)removeGraph:(NSString *)name;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKSCENE_H_ */
