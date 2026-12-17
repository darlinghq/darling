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

#import <Foundation/Foundation.h>
#import <ModelIO/ModelIOExports.h>
#import <ModelIO/MDLVertexAttribute.h>
#import <ModelIO/MDLVertexBufferLayout.h>

// Names of the default vertex attributes.
MDL_EXTERN NSString * const MDLVertexAttributeAnisotropy;
MDL_EXTERN NSString * const MDLVertexAttributeBinormal;
MDL_EXTERN NSString * const MDLVertexAttributeBitangent;
MDL_EXTERN NSString * const MDLVertexAttributeColor;
MDL_EXTERN NSString * const MDLVertexAttributeEdgeCrease;
MDL_EXTERN NSString * const MDLVertexAttributeJointIndices;
MDL_EXTERN NSString * const MDLVertexAttributeJointWeights;
MDL_EXTERN NSString * const MDLVertexAttributeNormal;
MDL_EXTERN NSString * const MDLVertexAttributeOcclusionValue;
MDL_EXTERN NSString * const MDLVertexAttributePosition;
MDL_EXTERN NSString * const MDLVertexAttributeShadingBasisU;
MDL_EXTERN NSString * const MDLVertexAttributeShadingBasisV;
MDL_EXTERN NSString * const MDLVertexAttributeSubdivisionStencil;
MDL_EXTERN NSString * const MDLVertexAttributeTangent;
MDL_EXTERN NSString * const MDLVertexAttributeTextureCoordinate;

MDL_EXPORT
@interface MDLVertexDescriptor : NSObject <NSCopying> {
@private
    NSMutableArray<MDLVertexAttribute *> *_attributes;
    NSMutableArray<MDLVertexBufferLayout *> *_layouts;
}

- (instancetype)init;
- (instancetype)initWithVertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor;

- (nullable MDLVertexAttribute *)attributeNamed:(NSString *)name;
- (void)addOrReplaceAttribute:(MDLVertexAttribute *)attribute;
- (void)removeAttributeNamed:(NSString *)name;

@property (nonatomic, retain) NSMutableArray<MDLVertexAttribute *> *attributes;
@property (nonatomic, retain) NSMutableArray<MDLVertexBufferLayout *> *layouts;

- (void)reset;
- (void)setPackedOffsets;
- (void)setPackedStrides;

@end
