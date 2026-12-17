/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef MPSGraphCore_h
#define MPSGraphCore_h

#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>

#ifndef __has_feature
#define __has_feature(f) 0
#endif

#ifndef MPS_ENUM_AVAILABLE_STARTING
#define MPS_ENUM_AVAILABLE_STARTING(...) API_AVAILABLE(__VA_ARGS__)
#define MPS_ENUM_AVAILABLE_STARTING_BUT_DEPRECATED(...) API_DEPRECATED_WITH_REPLACEMENT(__VA_ARGS__)
#define MPS_CLASS_AVAILABLE_STARTING(...) API_AVAILABLE(__VA_ARGS__)
#define MPS_AVAILABLE_STARTING(...) API_AVAILABLE(__VA_ARGS__)
#define MPS_AVAILABLE_STARTING_BUT_DEPRECATED(...) API_DEPRECATED_WITH_REPLACEMENT(__VA_ARGS__)
#define MPS_UNAVAILABLE(...) API_UNAVAILABLE(__VA_ARGS__)
#endif

#ifndef MPS_SWIFT_NAME
#if __has_feature(objc_class_property)
#define MPS_SWIFT_NAME(_name) CF_SWIFT_NAME(_name)
#else
#define MPS_SWIFT_NAME(_name)
#endif
#endif

@protocol MTLDevice;
@protocol MTLBuffer;
@protocol MTLCommandQueue;
@protocol MTLSharedEvent;
@protocol MTLTensor;

@class MPSCommandBuffer;
@class MPSImage;
@class MPSMatrix;
@class MPSNDArray;
@class MPSVector;

#if defined(__has_include)
#if __has_include(<MetalPerformanceShaders/MPSCoreTypes.h>)
#import <MetalPerformanceShaders/MPSCoreTypes.h>
#endif
#endif

#ifndef MPSCoreTypes_h
#define MPSCoreTypes_h
#ifndef _MPSGRAPH_CORE_MPS_TYPES_
#define _MPSGRAPH_CORE_MPS_TYPES_

typedef NSArray<MPSImage *> MPSImageBatch;
typedef NSArray<NSNumber *> MPSShape;

typedef NS_ENUM(uint32_t, MPSDataType) {
    MPSDataTypeInvalid = 0,

    MPSDataTypeFloatBit = 0x10000000,
    MPSDataTypeFloat32 = MPSDataTypeFloatBit | 32,
    MPSDataTypeFloat16 = MPSDataTypeFloatBit | 16,

    MPSDataTypeComplexBit = 0x01000000,
    MPSDataTypeComplexFloat32 = MPSDataTypeFloatBit | MPSDataTypeComplexBit | 64,
    MPSDataTypeComplexFloat16 = MPSDataTypeFloatBit | MPSDataTypeComplexBit | 32,

    MPSDataTypeSignedBit = 0x20000000,
    MPSDataTypeIntBit = MPSDataTypeSignedBit,
    MPSDataTypeInt2 = MPSDataTypeSignedBit | 2,
    MPSDataTypeInt4 = MPSDataTypeSignedBit | 4,
    MPSDataTypeInt8 = MPSDataTypeSignedBit | 8,
    MPSDataTypeInt16 = MPSDataTypeSignedBit | 16,
    MPSDataTypeInt32 = MPSDataTypeSignedBit | 32,
    MPSDataTypeInt64 = MPSDataTypeSignedBit | 64,

    MPSDataTypeUInt2 = 2,
    MPSDataTypeUInt4 = 4,
    MPSDataTypeUInt8 = 8,
    MPSDataTypeUInt16 = 16,
    MPSDataTypeUInt32 = 32,
    MPSDataTypeUInt64 = 64,

    MPSDataTypeAlternateEncodingBit = 0x80000000,
    MPSDataTypeBool = MPSDataTypeAlternateEncodingBit | 8,
    MPSDataTypeBFloat16 = MPSDataTypeAlternateEncodingBit | MPSDataTypeFloat16,

    MPSDataTypeNormalizedBit = 0x40000000,
    MPSDataTypeUnorm1 = MPSDataTypeNormalizedBit | 1,
    MPSDataTypeUnorm8 = MPSDataTypeNormalizedBit | 8,
};

#endif /* _MPSGRAPH_CORE_MPS_TYPES_ */
#endif /* MPSCoreTypes_h */

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0))
@interface MPSGraphObject : NSObject
@end

MPS_CLASS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphType : MPSGraphObject <NSCopying>
@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphShapedType : MPSGraphType
{
@private
    MPSShape *_shape;
    MPSDataType _dataType;
}

@property (readwrite, nullable, copy, atomic) MPSShape *shape;
@property (readwrite, atomic) MPSDataType dataType;

- (instancetype)initWithShape:(MPSShape * _Nullable)shape
                     dataType:(MPSDataType)dataType;

- (BOOL)isEqualTo:(MPSGraphShapedType * _Nullable)object;

@end

typedef NS_ENUM(NSUInteger, MPSGraphTensorNamedDataLayout) {
    MPSGraphTensorNamedDataLayoutNCHW = 0L,
    MPSGraphTensorNamedDataLayoutNHWC = 1L,
    MPSGraphTensorNamedDataLayoutOIHW = 2L,
    MPSGraphTensorNamedDataLayoutHWIO = 3L,
    MPSGraphTensorNamedDataLayoutCHW = 4L,
    MPSGraphTensorNamedDataLayoutHWC = 5L,
    MPSGraphTensorNamedDataLayoutHW = 6L,
    MPSGraphTensorNamedDataLayoutNCDHW = 7L,
    MPSGraphTensorNamedDataLayoutNDHWC = 8L,
    MPSGraphTensorNamedDataLayoutOIDHW = 9L,
    MPSGraphTensorNamedDataLayoutDHWIO = 10L,
};

typedef NS_ENUM(NSUInteger, MPSGraphPaddingStyle) {
    MPSGraphPaddingStyleExplicit = 0L,
    MPSGraphPaddingStyleTF_VALID = 1L,
    MPSGraphPaddingStyleTF_SAME = 2L,
    MPSGraphPaddingStyleExplicitOffset = 3L,
    MPSGraphPaddingStyleONNX_SAME_LOWER = 4L,
};

typedef NS_ENUM(NSInteger, MPSGraphPaddingMode) {
    MPSGraphPaddingModeConstant = 0L,
    MPSGraphPaddingModeReflect = 1L,
    MPSGraphPaddingModeSymmetric = 2L,
    MPSGraphPaddingModeClampToEdge = 3L,
    MPSGraphPaddingModeZero = 4L,
    MPSGraphPaddingModePeriodic = 5L,
    MPSGraphPaddingModeAntiPeriodic = 6L,
};

typedef NS_ENUM(NSUInteger, MPSGraphReductionMode) {
    MPSGraphReductionModeMin = 0L,
    MPSGraphReductionModeMax = 1L,
    MPSGraphReductionModeSum = 2L,
    MPSGraphReductionModeProduct = 3L,
    MPSGraphReductionModeArgumentMin = 4L,
    MPSGraphReductionModeArgumentMax = 5L,
};

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphCore_h */
