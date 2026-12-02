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
#import <CoreGraphics/CGBase.h>

@class SCNMaterialProperty;

@interface SCNMaterial : NSObject
{
    NSString *_name;
    NSString *_lightingModelName;
    SCNMaterialProperty *_diffuse;
    SCNMaterialProperty *_ambient;
    SCNMaterialProperty *_specular;
    SCNMaterialProperty *_emission;
    SCNMaterialProperty *_transparent;
    SCNMaterialProperty *_reflective;
    SCNMaterialProperty *_multiply;
    SCNMaterialProperty *_normal;
    SCNMaterialProperty *_displacement;
    SCNMaterialProperty *_ambientOcclusion;
    SCNMaterialProperty *_selfIllumination;
    SCNMaterialProperty *_metalness;
    SCNMaterialProperty *_roughness;
    NSDictionary *_shaderModifiers;
    CGFloat _transparency;
    BOOL _doubleSided;
    BOOL _writesToDepthBuffer;
    BOOL _readsFromDepthBuffer;
}

@property (nonatomic, copy) NSString *name;
@property (nonatomic, copy) NSString *lightingModelName;
@property (nonatomic, readonly, retain) SCNMaterialProperty *diffuse;
@property (nonatomic, readonly, retain) SCNMaterialProperty *ambient;
@property (nonatomic, readonly, retain) SCNMaterialProperty *specular;
@property (nonatomic, readonly, retain) SCNMaterialProperty *emission;
@property (nonatomic, readonly, retain) SCNMaterialProperty *transparent;
@property (nonatomic, readonly, retain) SCNMaterialProperty *reflective;
@property (nonatomic, readonly, retain) SCNMaterialProperty *multiply;
@property (nonatomic, readonly, retain) SCNMaterialProperty *normal;
@property (nonatomic, readonly, retain) SCNMaterialProperty *displacement;
@property (nonatomic, readonly, retain) SCNMaterialProperty *ambientOcclusion;
@property (nonatomic, readonly, retain) SCNMaterialProperty *selfIllumination;
@property (nonatomic, readonly, retain) SCNMaterialProperty *metalness;
@property (nonatomic, readonly, retain) SCNMaterialProperty *roughness;
@property (nonatomic, copy) NSDictionary *shaderModifiers;
@property (nonatomic) CGFloat transparency;
@property (nonatomic, getter=isDoubleSided) BOOL doubleSided;
@property (nonatomic) BOOL writesToDepthBuffer;
@property (nonatomic) BOOL readsFromDepthBuffer;

@end
