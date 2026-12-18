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
#import <ModelIO/MDLMeshBuffer.h>
#import <ModelIO/MDLMeshBufferAllocator.h>
#import <ModelIO/MDLObject.h>
#import <ModelIO/MDLSubmesh.h>
#import <ModelIO/MDLTypes.h>
#import <ModelIO/MDLVertexAttributeData.h>
#import <ModelIO/MDLVertexDescriptor.h>

// A mesh: vertex buffers, a descriptor saying how the vertices are laid out in them, and the submeshes
// that index them.
@interface MDLMesh : MDLObject

- (instancetype)initWithBufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator;
- (instancetype)initWithVertexBuffer:(id<MDLMeshBuffer>)vertexBuffer
                         vertexCount:(NSUInteger)vertexCount
                          descriptor:(MDLVertexDescriptor *)descriptor
                           submeshes:(NSArray<MDLSubmesh *> *)submeshes;
- (instancetype)initWithVertexBuffers:(NSArray<id<MDLMeshBuffer>> *)vertexBuffers
                          vertexCount:(NSUInteger)vertexCount
                           descriptor:(MDLVertexDescriptor *)descriptor
                            submeshes:(NSArray<MDLSubmesh *> *)submeshes;

- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name;
- (MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name asFormat:(MDLVertexFormat)format;
- (void)addAttributeWithName:(NSString *)name format:(MDLVertexFormat)format;

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                     normalAttributeNamed:(NSString *)normalAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName;

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
                                  bitangentAttributeNamed:(NSString *)bitangentAttributeName;

// The box around the position attribute, computed on each call. Invalid (maxBounds below minBounds) when the mesh has
// no position attribute or no vertices.
@property (nonatomic, readonly) MDLAxisAlignedBoundingBox boundingBox;
@property (nonatomic, readonly) NSUInteger vertexCount;
@property (nonatomic, copy) MDLVertexDescriptor *vertexDescriptor;
@property (nonatomic, retain) NSArray<id<MDLMeshBuffer>> *vertexBuffers;
@property (nonatomic, retain) NSMutableArray<MDLSubmesh *> *submeshes;

@end
