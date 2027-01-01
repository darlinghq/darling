/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef MPSGraphPoolingOps_h
#define MPSGraphPoolingOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef NS_ENUM(NSUInteger, MPSGraphPoolingReturnIndicesMode) {
    MPSGraphPoolingReturnIndicesNone = 0L,
    MPSGraphPoolingReturnIndicesGlobalFlatten1D = 1L,
    MPSGraphPoolingReturnIndicesGlobalFlatten2D = 2L,
    MPSGraphPoolingReturnIndicesGlobalFlatten3D = 3L,
    MPSGraphPoolingReturnIndicesGlobalFlatten4D = 4L,
    MPSGraphPoolingReturnIndicesLocalFlatten1D = 5L,
    MPSGraphPoolingReturnIndicesLocalFlatten2D = 6L,
    MPSGraphPoolingReturnIndicesLocalFlatten3D = 7L,
    MPSGraphPoolingReturnIndicesLocalFlatten4D = 8L,
};

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphPooling2DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSUInteger _kernelWidth;
    NSUInteger _kernelHeight;
    NSUInteger _strideInX;
    NSUInteger _strideInY;
    NSUInteger _dilationRateInX;
    NSUInteger _dilationRateInY;
    NSUInteger _paddingLeft;
    NSUInteger _paddingRight;
    NSUInteger _paddingTop;
    NSUInteger _paddingBottom;
    MPSGraphPaddingStyle _paddingStyle;
    MPSGraphTensorNamedDataLayout _dataLayout;
    MPSGraphPoolingReturnIndicesMode _returnIndicesMode;
    MPSDataType _returnIndicesDataType;
    BOOL _ceilMode;
    BOOL _includeZeroPadToAverage;
}

@property (nonatomic, readwrite) NSUInteger kernelWidth;
@property (nonatomic, readwrite) NSUInteger kernelHeight;
@property (nonatomic, readwrite) NSUInteger strideInX;
@property (nonatomic, readwrite) NSUInteger strideInY;
@property (nonatomic, readwrite) NSUInteger dilationRateInX;
@property (nonatomic, readwrite) NSUInteger dilationRateInY;
@property (nonatomic, readwrite) NSUInteger paddingLeft;
@property (nonatomic, readwrite) NSUInteger paddingRight;
@property (nonatomic, readwrite) NSUInteger paddingTop;
@property (nonatomic, readwrite) NSUInteger paddingBottom;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout dataLayout;
@property (nonatomic, readwrite) MPSGraphPoolingReturnIndicesMode returnIndicesMode;
@property (nonatomic, readwrite) MPSDataType returnIndicesDataType;
@property (nonatomic, readwrite) BOOL ceilMode;
@property (nonatomic, readwrite) BOOL includeZeroPadToAverage;

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth
                             kernelHeight:(NSUInteger)kernelHeight
                                strideInX:(NSUInteger)strideInX
                                strideInY:(NSUInteger)strideInY
                          dilationRateInX:(NSUInteger)dilationRateInX
                          dilationRateInY:(NSUInteger)dilationRateInY
                              paddingLeft:(NSUInteger)paddingLeft
                             paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop
                            paddingBottom:(NSUInteger)paddingBottom
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                               dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout;

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth
                             kernelHeight:(NSUInteger)kernelHeight
                                strideInX:(NSUInteger)strideInX
                                strideInY:(NSUInteger)strideInY
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                               dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout;

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft
                             paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop
                            paddingBottom:(NSUInteger)paddingBottom;

@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphPooling4DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSArray<NSNumber *> *_kernelSizes;
    NSArray<NSNumber *> *_strides;
    NSArray<NSNumber *> *_dilationRates;
    NSArray<NSNumber *> *_paddingValues;
    MPSGraphPaddingStyle _paddingStyle;
    MPSGraphPoolingReturnIndicesMode _returnIndicesMode;
    MPSDataType _returnIndicesDataType;
    BOOL _ceilMode;
    BOOL _includeZeroPadToAverage;
}

@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * kernelSizes;
@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * strides;
@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * dilationRates;
@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * paddingValues;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) MPSGraphPoolingReturnIndicesMode returnIndicesMode;
@property (nonatomic, readwrite) MPSDataType returnIndicesDataType;
@property (nonatomic, readwrite) BOOL ceilMode;
@property (nonatomic, readwrite) BOOL includeZeroPadToAverage;

+ (instancetype)descriptorWithKernelSizes:(NSArray<NSNumber *> *)kernelSizes
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle;

+ (instancetype)descriptorWithKernelSizes:(NSArray<NSNumber *> *)kernelSizes
                                  strides:(NSArray<NSNumber *> *)strides
                            dilationRates:(NSArray<NSNumber *> *)dilationRates
                            paddingValues:(NSArray<NSNumber *> *)paddingValues
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle;

@end

@interface MPSGraph (PoolingOps)

- (MPSGraphTensor *)L2NormPooling4DWithSourceTensor:(MPSGraphTensor *)source
                                         descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                               name:(NSString * _Nullable)name;

- (MPSGraphTensor *)L2NormPooling4DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                                 sourceTensor:(MPSGraphTensor *)source
                                                   descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                         name:(NSString * _Nullable)name;

- (MPSGraphTensor *)avgPooling2DWithSourceTensor:(MPSGraphTensor *)source
                                      descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)avgPooling2DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                              sourceTensor:(MPSGraphTensor *)source
                                                descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)avgPooling4DWithSourceTensor:(MPSGraphTensor *)source
                                      descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)avgPooling4DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                              sourceTensor:(MPSGraphTensor *)source
                                                descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling2DWithSourceTensor:(MPSGraphTensor *)source
                                      descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling2DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                             indicesTensor:(MPSGraphTensor *)indices
                                               outputShape:(MPSShape *)outputShape
                                                descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling2DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                             indicesTensor:(MPSGraphTensor *)indices
                                         outputShapeTensor:(MPSGraphTensor *)outputShape
                                                descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling2DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                              sourceTensor:(MPSGraphTensor *)source
                                                descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (NSArray<MPSGraphTensor *> *)maxPooling2DReturnIndicesWithSourceTensor:(MPSGraphTensor *)source
                                                              descriptor:(MPSGraphPooling2DOpDescriptor *)descriptor
                                                                    name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling4DWithSourceTensor:(MPSGraphTensor *)source
                                      descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling4DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                              sourceTensor:(MPSGraphTensor *)source
                                                descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling4DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                             indicesTensor:(MPSGraphTensor *)indices
                                               outputShape:(MPSShape *)outputShape
                                                descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)maxPooling4DGradientWithGradientTensor:(MPSGraphTensor *)gradient
                                             indicesTensor:(MPSGraphTensor *)indices
                                         outputShapeTensor:(MPSGraphTensor *)outputShape
                                                descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (NSArray<MPSGraphTensor *> *)maxPooling4DReturnIndicesWithSourceTensor:(MPSGraphTensor *)source
                                                              descriptor:(MPSGraphPooling4DOpDescriptor *)descriptor
                                                                    name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphPoolingOps_h */
