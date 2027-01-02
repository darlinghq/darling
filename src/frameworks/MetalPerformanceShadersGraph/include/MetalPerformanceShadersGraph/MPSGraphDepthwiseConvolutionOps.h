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

#ifndef MPSGraphDepthwiseConvolutionOps_h
#define MPSGraphDepthwiseConvolutionOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphDepthwiseConvolution2DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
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
    MPSGraphTensorNamedDataLayout _weightsLayout;
}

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
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout weightsLayout;

+ (instancetype)descriptorWithDataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                           weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX
                              strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY
                            paddingLeft:(NSUInteger)paddingLeft
                           paddingRight:(NSUInteger)paddingRight
                             paddingTop:(NSUInteger)paddingTop
                          paddingBottom:(NSUInteger)paddingBottom
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft
                             paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop
                            paddingBottom:(NSUInteger)paddingBottom;

@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphDepthwiseConvolution3DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSArray<NSNumber *> *_strides;
    NSArray<NSNumber *> *_dilationRates;
    NSArray<NSNumber *> *_paddingValues;
    MPSGraphPaddingStyle _paddingStyle;
    NSInteger _channelDimensionIndex;
}

@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * strides;
@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * dilationRates;
@property (nonatomic, copy, readwrite) NSArray<NSNumber *> * paddingValues;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) NSInteger channelDimensionIndex;

+ (instancetype)descriptorWithPaddingStyle:(MPSGraphPaddingStyle)paddingStyle;

+ (instancetype)descriptorWithStrides:(NSArray<NSNumber *> *)strides
                        dilationRates:(NSArray<NSNumber *> *)dilationRates
                        paddingValues:(NSArray<NSNumber *> *)paddingValues
                         paddingStyle:(MPSGraphPaddingStyle)paddingStyle;

@end

@interface MPSGraph (DepthwiseConvolutionOps)

- (MPSGraphTensor *)depthwiseConvolution2DWithSourceTensor:(MPSGraphTensor *)source
                                             weightsTensor:(MPSGraphTensor *)weights
                                                descriptor:(MPSGraphDepthwiseConvolution2DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthwiseConvolution2DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                                   weightsTensor:(MPSGraphTensor *)weights
                                                                     outputShape:(MPSShape *)outputShape
                                                                      descriptor:(MPSGraphDepthwiseConvolution2DOpDescriptor *)descriptor
                                                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthwiseConvolution2DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                                       sourceTensor:(MPSGraphTensor *)source
                                                                        outputShape:(MPSShape *)outputShape
                                                                         descriptor:(MPSGraphDepthwiseConvolution2DOpDescriptor *)descriptor
                                                                               name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthwiseConvolution3DWithSourceTensor:(MPSGraphTensor *)source
                                             weightsTensor:(MPSGraphTensor *)weights
                                                descriptor:(MPSGraphDepthwiseConvolution3DOpDescriptor *)descriptor
                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthwiseConvolution3DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                                   weightsTensor:(MPSGraphTensor *)weights
                                                                     outputShape:(MPSShape *)outputShape
                                                                      descriptor:(MPSGraphDepthwiseConvolution3DOpDescriptor *)descriptor
                                                                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)depthwiseConvolution3DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                                       sourceTensor:(MPSGraphTensor *)source
                                                                        outputShape:(MPSShape *)outputShape
                                                                         descriptor:(MPSGraphDepthwiseConvolution3DOpDescriptor *)descriptor
                                                                               name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphDepthwiseConvolutionOps_h */
