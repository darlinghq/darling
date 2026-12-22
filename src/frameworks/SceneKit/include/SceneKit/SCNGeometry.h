/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#include <Foundation/Foundation.h>
#import <SceneKit/SCNBoundingVolume.h>

@class SCNGeometrySource, SCNGeometryElement, SCNMaterial;

@interface SCNGeometry : NSObject <SCNBoundingVolume>
{
    NSString *_name;
    NSArray *_materials;
    NSArray *_geometrySources;
    NSArray *_elements;
    BOOL _hasBoundingBoxOverride;
    SCNVector3 _boundingBoxMin;
    SCNVector3 _boundingBoxMax;
}

// Geometry is held as data only: it is never tessellated or drawn.
+ (instancetype)geometryWithSources:(NSArray *)sources elements:(NSArray *)elements;

@property (nonatomic, copy) NSString *name;
@property (nonatomic, copy) NSArray *materials;
// The first of the materials. Setting it replaces the first material, or becomes the only one if there is none;
// setting nil removes the first material.
@property (nonatomic, retain) SCNMaterial *firstMaterial;
@property (nonatomic, readonly, copy) NSArray *geometrySources;
@property (nonatomic, readonly, copy) NSArray *elements;
@property (nonatomic, readonly) NSInteger geometryElementCount;

- (NSArray *)geometrySourcesForSemantic:(NSString *)semantic;
- (SCNGeometryElement *)geometryElementAtIndex:(NSInteger)elementIndex;

@end
