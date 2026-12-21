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

#ifndef _GAMEPLAYKIT_GKGRAPHNODE_H_
#define _GAMEPLAYKIT_GKGRAPHNODE_H_

#import <GameplayKit/GameplayKitBase.h>

NS_ASSUME_NONNULL_BEGIN

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKGraphNode : NSObject <NSSecureCoding>
{
@private
    NSMutableArray *_connectedNodes;
}

@property (nonatomic, readonly) NSArray<GKGraphNode *> *connectedNodes;

- (void)addConnectionsToNodes:(NSArray<GKGraphNode *> *)nodes bidirectional:(BOOL)bidirectional;
- (void)removeConnectionsToNodes:(NSArray<GKGraphNode *> *)nodes bidirectional:(BOOL)bidirectional;
- (float)estimatedCostToNode:(GKGraphNode *)node;
- (float)costToNode:(GKGraphNode *)node;
- (NSArray<__kindof GKGraphNode *> *)findPathToNode:(GKGraphNode *)goalNode;
- (NSArray<__kindof GKGraphNode *> *)findPathFromNode:(GKGraphNode *)startNode;

@end

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKGraphNode2D : GKGraphNode
{
@private
    vector_float2 _position;
}

@property (nonatomic) vector_float2 position;

+ (instancetype)nodeWithPoint:(vector_float2)point;
- (instancetype)initWithPoint:(vector_float2)point;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKGRAPHNODE_H_ */
