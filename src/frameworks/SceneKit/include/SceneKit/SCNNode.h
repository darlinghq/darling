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
#import <SceneKit/SceneKitTypes.h>
#import <SceneKit/SCNBoundingVolume.h>

@class SCNLight, SCNGeometry, SCNCamera;

// A node of the scene graph. The local state is a position, an orientation (unit quaternion) and a
// scale; the transform is derived from them, scale first, then rotation, then translation. Nodes keep
// their children and carry no rendering state.
@interface SCNNode : NSObject <SCNBoundingVolume>
{
    NSString *_name;
    NSMutableArray *_childNodes;
    SCNNode *_parentNode;
    SCNLight *_light;
    SCNGeometry *_geometry;
    SCNCamera *_camera;
    SCNVector3 _position;
    SCNVector4 _orientation;
    SCNVector3 _scale;
    CGFloat _opacity;
    NSUInteger _categoryBitMask;
    NSInteger _renderingOrder;
    BOOL _hidden;
    BOOL _castsShadow;
    BOOL _hasBoundingBoxOverride;
    SCNVector3 _boundingBoxMin;
    SCNVector3 _boundingBoxMax;
}

+ (instancetype)node;

@property (nonatomic, copy) NSString *name;
@property (nonatomic, readonly, retain) NSArray *childNodes;
@property (nonatomic, readonly, assign) SCNNode *parentNode;
@property (nonatomic, retain) SCNLight *light;
@property (nonatomic, retain) SCNGeometry *geometry;
@property (nonatomic, retain) SCNCamera *camera;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) CGFloat opacity;
@property (nonatomic) BOOL castsShadow;
@property (nonatomic) NSUInteger categoryBitMask;
@property (nonatomic) NSInteger renderingOrder;

@property (nonatomic) SCNVector3 position;
@property (nonatomic) SCNVector3 scale;
// A unit quaternion (x, y, z, w).
@property (nonatomic) SCNVector4 orientation;
// The same rotation as axis (x, y, z) and angle in radians (w).
@property (nonatomic) SCNVector4 rotation;
@property (nonatomic) SCNMatrix4 transform;

@property (nonatomic) SCNMatrix4 worldTransform;
@property (nonatomic) SCNVector3 worldPosition;
@property (nonatomic) SCNVector4 worldOrientation;

- (void)addChildNode:(SCNNode *)child;
- (void)removeFromParentNode;
- (SCNNode *)childNodeWithName:(NSString *)name recursively:(BOOL)recursively;
- (void)enumerateChildNodesUsingBlock:(void (^)(SCNNode *child, BOOL *stop))block;

// Converts a point between the coordinate space of this node and that of another one; nil is the scene's
// world space.
- (SCNVector3)convertPosition:(SCNVector3)position toNode:(SCNNode *)node;
- (SCNVector3)convertPosition:(SCNVector3)position fromNode:(SCNNode *)node;

@end
