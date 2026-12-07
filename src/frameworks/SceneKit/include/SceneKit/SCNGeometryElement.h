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

// https://developer.apple.com/documentation/scenekit/scngeometryprimitivetype
typedef NS_ENUM(NSInteger, SCNGeometryPrimitiveType) {
    SCNGeometryPrimitiveTypeTriangles = 0,
    SCNGeometryPrimitiveTypeTriangleStrip = 1,
    SCNGeometryPrimitiveTypeLine = 2,
    SCNGeometryPrimitiveTypePoint = 3,
    SCNGeometryPrimitiveTypePolygon = 4,
};

@interface SCNGeometryElement : NSObject
{
    NSData *_data;
    SCNGeometryPrimitiveType _primitiveType;
    NSInteger _primitiveCount;
    NSInteger _bytesPerIndex;
}

// The data is kept as given; nothing is validated against the layout and nothing is uploaded anywhere.
+ (instancetype)geometryElementWithData:(NSData *)data
                          primitiveType:(SCNGeometryPrimitiveType)primitiveType
                         primitiveCount:(NSInteger)primitiveCount
                          bytesPerIndex:(NSInteger)bytesPerIndex;

@property (nonatomic, readonly, retain) NSData *data;
@property (nonatomic, readonly) SCNGeometryPrimitiveType primitiveType;
@property (nonatomic, readonly) NSInteger primitiveCount;
@property (nonatomic, readonly) NSInteger bytesPerIndex;

@end
