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
#import <ModelIO/MDLTypes.h>
#import <ModelIO/MDLMeshBuffer.h>
#import <ModelIO/MDLMeshBufferAllocator.h>
#import <ModelIO/MDLObject.h>
#import <ModelIO/MDLSubmesh.h>
#import <ModelIO/MDLVertexDescriptor.h>
#import <ModelIO/MDLVertexAttributeData.h>

MDL_EXPORT
@interface MDLMesh : MDLObject {
@private
    MDLAxisAlignedBoundingBox _boundingBox;
    MDLVertexDescriptor *_vertexDescriptor;
    NSArray<id<MDLMeshBuffer>> *_vertexBuffers;
    NSMutableArray<MDLSubmesh *> *_submeshes;
    NSUInteger _vertexCount;
    id<MDLMeshBufferAllocator> _allocator;
}

- (instancetype)initWithBufferAllocator:(nullable id<MDLMeshBufferAllocator>)bufferAllocator;
- (instancetype)initWithVertexBuffer:(id<MDLMeshBuffer>)vertexBuffer
                         vertexCount:(NSUInteger)vertexCount
                          descriptor:(MDLVertexDescriptor *)descriptor
                           submeshes:(NSArray<MDLSubmesh *> *)submeshes;
- (instancetype)initWithVertexBuffers:(NSArray<id<MDLMeshBuffer>> *)vertexBuffers
                          vertexCount:(NSUInteger)vertexCount
                           descriptor:(MDLVertexDescriptor *)descriptor
                            submeshes:(NSArray<MDLSubmesh *> *)submeshes;

- (nullable MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name;
- (nullable MDLVertexAttributeData *)vertexAttributeDataForAttributeNamed:(NSString *)name
                                                                 asFormat:(MDLVertexFormat)format;

@property (nonatomic, readonly) MDLAxisAlignedBoundingBox boundingBox;
@property (nonatomic, readonly) NSUInteger vertexCount;
@property (nonatomic, copy) MDLVertexDescriptor *vertexDescriptor;
@property (nonatomic, retain) NSArray<id<MDLMeshBuffer>> *vertexBuffers;
@property (nonatomic, retain) NSMutableArray<MDLSubmesh *> *submeshes;

- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                     normalAttributeNamed:(NSString *)normalAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName;
- (void)addTangentBasisForTextureCoordinateAttributeNamed:(NSString *)textureCoordinateAttributeName
                                    tangentAttributeNamed:(NSString *)tangentAttributeName
                                  bitangentAttributeNamed:(NSString *)bitangentAttributeName;

@end
