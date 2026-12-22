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

@interface SCNGeometrySource : NSObject
{
    NSData *_data;
    NSString *_semantic;
    NSInteger _vectorCount;
    BOOL _floatComponents;
    NSInteger _componentsPerVector;
    NSInteger _bytesPerComponent;
    NSInteger _dataOffset;
    NSInteger _dataStride;
}

// The data is kept as given; nothing is validated against the layout and nothing is uploaded anywhere.
+ (instancetype)geometrySourceWithData:(NSData *)data
                              semantic:(NSString *)semantic
                           vectorCount:(NSInteger)vectorCount
                       floatComponents:(BOOL)floatComponents
                   componentsPerVector:(NSInteger)componentsPerVector
                     bytesPerComponent:(NSInteger)bytesPerComponent
                            dataOffset:(NSInteger)offset
                            dataStride:(NSInteger)stride
    NS_SWIFT_NAME(init(data:semantic:vectorCount:usesFloatComponents:componentsPerVector:bytesPerComponent:dataOffset:dataStride:));

// https://developer.apple.com/documentation/scenekit/scngeometrysource/init(vertices:)
// The CGFloat components are converted to tightly packed 32-bit floats: 3 (vertex, normal) or 2 (texcoord) per vector.
+ (instancetype)geometrySourceWithVertices:(const SCNVector3 *)vertices count:(NSInteger)count
    NS_SWIFT_NAME(init(__vertices:count:));
+ (instancetype)geometrySourceWithNormals:(const SCNVector3 *)normals count:(NSInteger)count
    NS_SWIFT_NAME(init(__normals:count:));
+ (instancetype)geometrySourceWithTextureCoordinates:(const CGPoint *)texcoord count:(NSInteger)count
    NS_SWIFT_NAME(init(__textureCoordinates:count:));

@property (nonatomic, readonly, retain) NSData *data;
@property (nonatomic, readonly, copy) NSString *semantic;
@property (nonatomic, readonly) NSInteger vectorCount;
@property (nonatomic, readonly) BOOL floatComponents NS_SWIFT_NAME(usesFloatComponents);
@property (nonatomic, readonly) NSInteger componentsPerVector;
@property (nonatomic, readonly) NSInteger bytesPerComponent;
@property (nonatomic, readonly) NSInteger dataOffset;
@property (nonatomic, readonly) NSInteger dataStride;

@end
