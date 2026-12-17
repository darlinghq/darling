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
#import <ModelIO/MDLObject.h>

@class MDLMaterial;
@class MDLSubmeshTopology;

MDL_EXPORT
@interface MDLSubmesh : NSObject <MDLNamed> {
@private
    id<MDLMeshBuffer> _indexBuffer;
    NSUInteger _indexCount;
    MDLIndexBitDepth _indexType;
    MDLGeometryType _geometryType;
    MDLMaterial *_material;
    MDLSubmeshTopology *_topology;
    NSString *_name;
}

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(nullable MDLMaterial *)material;

- (instancetype)initWithIndexBuffer:(id<MDLMeshBuffer>)indexBuffer
                         indexCount:(NSUInteger)indexCount
                          indexType:(MDLIndexBitDepth)indexType
                       geometryType:(MDLGeometryType)geometryType
                           material:(nullable MDLMaterial *)material;

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(nullable MDLMaterial *)material
                    topology:(nullable MDLSubmeshTopology *)topology;

- (nullable instancetype)initWithMDLSubmesh:(MDLSubmesh *)submesh
                                  indexType:(MDLIndexBitDepth)indexType
                               geometryType:(MDLGeometryType)geometryType;

- (id<MDLMeshBuffer>)indexBufferAsIndexType:(MDLIndexBitDepth)indexType;

@property (nonatomic, readonly, retain) id<MDLMeshBuffer> indexBuffer;
@property (nonatomic, readonly) NSUInteger indexCount;
@property (nonatomic, readonly) MDLIndexBitDepth indexType;
@property (nonatomic, readonly) MDLGeometryType geometryType;
@property (nonatomic, retain, nullable) MDLMaterial *material;
@property (nonatomic, retain, nullable) MDLSubmeshTopology *topology;
@property (nonatomic, copy) NSString *name;

@end
