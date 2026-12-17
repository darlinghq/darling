/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _MODELIO_MDLTYPES_H_
#define _MODELIO_MDLTYPES_H_

#import <Foundation/Foundation.h>
#import <simd/simd.h>
#import <ModelIO/ModelIOExports.h>
#import <ModelIO/MDLNamed.h>
#import <ModelIO/MDLComponent.h>

typedef NS_ENUM(NSUInteger, MDLIndexBitDepth) {
    MDLIndexBitDepthInvalid = 0,
    MDLIndexBitDepthUInt8 = 8,
    MDLIndexBitDepthUint8 = 8,
    MDLIndexBitDepthUInt16 = 16,
    MDLIndexBitDepthUint16 = 16,
    MDLIndexBitDepthUInt32 = 32,
    MDLIndexBitDepthUint32 = 32,
};

typedef NS_ENUM(NSInteger, MDLGeometryType) {
    MDLGeometryTypePoints = 0,
    MDLGeometryTypeLines = 1,
    MDLGeometryTypeTriangles = 2,
    MDLGeometryTypeTriangleStrips = 3,
    MDLGeometryTypeQuads = 4,
    MDLGeometryTypeVariableTopology = 5,
};

typedef NS_ENUM(NSInteger, MDLProbePlacement) {
    MDLProbePlacementUniformGrid = 0,
    MDLProbePlacementIrradianceDistribution = 1,
};

typedef NS_ENUM(NSInteger, MDLDataPrecision) {
    MDLDataPrecisionUndefined = 0,
    MDLDataPrecisionFloat = 1,
    MDLDataPrecisionDouble = 2,
};

typedef struct {
    vector_float3 maxBounds;
    vector_float3 minBounds;
} MDLAxisAlignedBoundingBox;

#endif /* _MODELIO_MDLTYPES_H_ */
