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

#ifndef _GAMEPLAYKIT_GKOBSTACLE_H_
#define _GAMEPLAYKIT_GKOBSTACLE_H_

#import <GameplayKit/GameplayKitBase.h>

NS_ASSUME_NONNULL_BEGIN

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKObstacle : NSObject
@end

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKPolygonObstacle : GKObstacle <NSSecureCoding>
{
@private
    vector_float2 *_vertices;
    NSUInteger _vertexCount;
}

@property (nonatomic, readonly) NSUInteger vertexCount;

+ (instancetype)obstacleWithPoints:(vector_float2 *)points count:(size_t)numPoints;
- (instancetype)initWithPoints:(vector_float2 *)points count:(size_t)numPoints NS_DESIGNATED_INITIALIZER;
- (vector_float2)vertexAtIndex:(NSUInteger)index;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKOBSTACLE_H_ */
