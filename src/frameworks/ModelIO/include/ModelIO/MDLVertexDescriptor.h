/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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
#import <ModelIO/MDLVertexAttribute.h>
#import <ModelIO/MDLVertexBufferLayout.h>

// Names of the default vertex attributes.
FOUNDATION_EXPORT NSString * const MDLVertexAttributeAnisotropy;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeAOCoord;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeBinormal;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeBitangent;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeColor;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeEdgeCrease;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeJointIndices;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeJointWeights;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeLightmapCoord;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeNormal;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeOcclusionValue;
FOUNDATION_EXPORT NSString * const MDLVertexAttributePosition;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeShadingBasisU;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeShadingBasisV;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeSubdivisionStencil;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeTangent;
FOUNDATION_EXPORT NSString * const MDLVertexAttributeTextureCoordinate;

@interface MDLVertexDescriptor : NSObject <NSCopying>

- (instancetype)initWithVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor;

- (MDLVertexAttribute *)attributeNamed:(NSString *)name;
- (void)addOrReplaceAttribute:(MDLVertexAttribute *)attribute;
- (void)removeAttributeNamed:(NSString *)name;
- (void)reset;
- (void)setPackedStrides;
- (void)setPackedOffsets;

@property (nonatomic, retain) NSMutableArray<MDLVertexAttribute *> *attributes;
@property (nonatomic, retain) NSMutableArray<MDLVertexBufferLayout *> *layouts;

@end
