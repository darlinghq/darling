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

#ifndef _GAMEPLAYKIT_INTERNAL_H_
#define _GAMEPLAYKIT_INTERNAL_H_

#import <GameplayKit/GameplayKit.h>

@interface GKComponent (GKInternal)
- (void)_gkSetEntity:(nullable GKEntity *)entity;
@end

@protocol GKNodeEntityBridge <NSObject>
- (nullable GKEntity *)entity;
- (void)setEntity:(nullable GKEntity *)entity;
@end

#ifdef __cplusplus
extern "C" {
#endif

__attribute__((visibility("hidden"))) float GKPolygonSignedArea(GKPolygonObstacle *obs);
__attribute__((visibility("hidden"))) vector_float2 GKExtrudePolygonVertex(GKPolygonObstacle *obs, NSUInteger idx, float windingSign, float bufferRadius);
__attribute__((visibility("hidden"))) BOOL GKSegmentBlockedByObstacle(vector_float2 p, vector_float2 q, GKPolygonObstacle *obs, float radius);

#ifdef __cplusplus
}
#endif

#endif /* _GAMEPLAYKIT_INTERNAL_H_ */
