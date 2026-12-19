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
#import <ModelIO/MDLNamed.h>
#import <ModelIO/MDLObject.h>

@class MDLMaterial;

typedef NS_ENUM(NSInteger, MDLGeometryType) {
    MDLGeometryTypePoints = 0,
    MDLGeometryTypeLines = 1,
    MDLGeometryTypeTriangles = 2,
    MDLGeometryTypeTriangleStrips = 3,
    MDLGeometryTypeQuads = 4,
    MDLGeometryTypeVariableTopology = 5,
};

typedef NS_ENUM(NSUInteger, MDLIndexBitDepth) {
    MDLIndexBitDepthInvalid = 0,
    MDLIndexBitDepthUInt8 = 8,
    MDLIndexBitDepthUint8 = 8,
    MDLIndexBitDepthUInt16 = 16,
    MDLIndexBitDepthUint16 = 16,
    MDLIndexBitDepthUInt32 = 32,
    MDLIndexBitDepthUint32 = 32,
};

// The indices of one draw of a mesh.
@interface MDLSubmesh : NSObject <MDLNamed>

- (instancetype)initWithName:(NSString *)name
                 indexBuffer:(id<MDLMeshBuffer>)indexBuffer
                  indexCount:(NSUInteger)indexCount
                   indexType:(MDLIndexBitDepth)indexType
                geometryType:(MDLGeometryType)geometryType
                    material:(MDLMaterial *)material;

- (instancetype)initWithIndexBuffer:(id<MDLMeshBuffer>)indexBuffer
                         indexCount:(NSUInteger)indexCount
                          indexType:(MDLIndexBitDepth)indexType
                       geometryType:(MDLGeometryType)geometryType
                           material:(MDLMaterial *)material;

// A copy of the submesh with its indices stored at another bit depth. Returns nil when the geometry type differs
// or an index does not fit.
- (instancetype)initWithMDLSubmesh:(MDLSubmesh *)submesh
                         indexType:(MDLIndexBitDepth)indexType
                      geometryType:(MDLGeometryType)geometryType;

// The indices at another bit depth, as a buffer from the allocator of the index buffer, or nil when an index does
// not fit. The buffer of the submesh itself when the depth is the same.
- (id<MDLMeshBuffer>)indexBufferAsIndexType:(MDLIndexBitDepth)indexType;

@property (nonatomic, readonly, retain) id<MDLMeshBuffer> indexBuffer;
@property (nonatomic, readonly) NSUInteger indexCount;
@property (nonatomic, readonly) MDLIndexBitDepth indexType;
@property (nonatomic, readonly) MDLGeometryType geometryType;
@property (nonatomic, retain) MDLMaterial *material;
@property (nonatomic, copy) NSString *name;

@end
