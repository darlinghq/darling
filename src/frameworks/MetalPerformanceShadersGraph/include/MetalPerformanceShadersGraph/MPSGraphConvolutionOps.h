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

#ifndef MPSGraphConvolutionOps_h
#define MPSGraphConvolutionOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphConvolution2DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSUInteger _strideInX;
    NSUInteger _strideInY;
    NSUInteger _dilationRateInX;
    NSUInteger _dilationRateInY;
    NSUInteger _groups;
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
@property (nonatomic, readwrite) NSUInteger groups;
@property (nonatomic, readwrite) NSUInteger paddingLeft;
@property (nonatomic, readwrite) NSUInteger paddingRight;
@property (nonatomic, readwrite) NSUInteger paddingTop;
@property (nonatomic, readwrite) NSUInteger paddingBottom;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout dataLayout;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout weightsLayout;

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX
                              strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY
                                 groups:(NSUInteger)groups
                            paddingLeft:(NSUInteger)paddingLeft
                           paddingRight:(NSUInteger)paddingRight
                             paddingTop:(NSUInteger)paddingTop
                          paddingBottom:(NSUInteger)paddingBottom
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX
                              strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY
                                 groups:(NSUInteger)groups
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft
                             paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop
                            paddingBottom:(NSUInteger)paddingBottom;

@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphConvolution3DOpDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSUInteger _strideInX;
    NSUInteger _strideInY;
    NSUInteger _strideInZ;
    NSUInteger _dilationRateInX;
    NSUInteger _dilationRateInY;
    NSUInteger _dilationRateInZ;
    NSUInteger _groups;
    NSUInteger _paddingLeft;
    NSUInteger _paddingRight;
    NSUInteger _paddingTop;
    NSUInteger _paddingBottom;
    NSUInteger _paddingFront;
    NSUInteger _paddingBack;
    MPSGraphPaddingStyle _paddingStyle;
    MPSGraphTensorNamedDataLayout _dataLayout;
    MPSGraphTensorNamedDataLayout _weightsLayout;
}

@property (nonatomic, readwrite) NSUInteger strideInX;
@property (nonatomic, readwrite) NSUInteger strideInY;
@property (nonatomic, readwrite) NSUInteger strideInZ;
@property (nonatomic, readwrite) NSUInteger dilationRateInX;
@property (nonatomic, readwrite) NSUInteger dilationRateInY;
@property (nonatomic, readwrite) NSUInteger dilationRateInZ;
@property (nonatomic, readwrite) NSUInteger groups;
@property (nonatomic, readwrite) NSUInteger paddingLeft;
@property (nonatomic, readwrite) NSUInteger paddingRight;
@property (nonatomic, readwrite) NSUInteger paddingTop;
@property (nonatomic, readwrite) NSUInteger paddingBottom;
@property (nonatomic, readwrite) NSUInteger paddingFront;
@property (nonatomic, readwrite) NSUInteger paddingBack;
@property (nonatomic, readwrite) MPSGraphPaddingStyle paddingStyle;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout dataLayout;
@property (nonatomic, readwrite) MPSGraphTensorNamedDataLayout weightsLayout;

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX
                              strideInY:(NSUInteger)strideInY
                              strideInZ:(NSUInteger)strideInZ
                        dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY
                        dilationRateInZ:(NSUInteger)dilationRateInZ
                                 groups:(NSUInteger)groups
                            paddingLeft:(NSUInteger)paddingLeft
                           paddingRight:(NSUInteger)paddingRight
                             paddingTop:(NSUInteger)paddingTop
                          paddingBottom:(NSUInteger)paddingBottom
                           paddingFront:(NSUInteger)paddingFront
                            paddingBack:(NSUInteger)paddingBack
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX
                              strideInY:(NSUInteger)strideInY
                              strideInZ:(NSUInteger)strideInZ
                        dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY
                        dilationRateInZ:(NSUInteger)dilationRateInZ
                                 groups:(NSUInteger)groups
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout;

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft
                             paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop
                            paddingBottom:(NSUInteger)paddingBottom
                             paddingFront:(NSUInteger)paddingFront
                              paddingBack:(NSUInteger)paddingBack;

@end

@interface MPSGraph (ConvolutionOps)

- (MPSGraphTensor *)convolution2DWithSourceTensor:(MPSGraphTensor *)source
                                    weightsTensor:(MPSGraphTensor *)weights
                                       descriptor:(MPSGraphConvolution2DOpDescriptor *)descriptor
                                             name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution2DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                          weightsTensor:(MPSGraphTensor *)weights
                                                            outputShape:(MPSShape *)outputShape
                                           forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor
                                                                   name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution2DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient
                                                          weightsTensor:(MPSGraphTensor *)weights
                                                      outputShapeTensor:(MPSGraphTensor *)outputShapeTensor
                                           forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor
                                                                   name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution2DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                              sourceTensor:(MPSGraphTensor *)source
                                                               outputShape:(MPSShape *)outputShape
                                              forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor
                                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution2DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient
                                                              sourceTensor:(MPSGraphTensor *)source
                                                         outputShapeTensor:(MPSGraphTensor *)outputShapeTensor
                                              forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor
                                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution3DWithSourceTensor:(MPSGraphTensor *)source
                                    weightsTensor:(MPSGraphTensor *)weights
                                       descriptor:(MPSGraphConvolution3DOpDescriptor *)descriptor
                                             name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution3DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                          weightsTensor:(MPSGraphTensor *)weights
                                                            outputShape:(MPSShape *)outputShape
                                           forwardConvolutionDescriptor:(MPSGraphConvolution3DOpDescriptor *)forwardConvolutionDescriptor
                                                                   name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution3DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient
                                                          weightsTensor:(MPSGraphTensor *)weights
                                                      outputShapeTensor:(MPSGraphTensor *)outputShapeTensor
                                           forwardConvolutionDescriptor:(MPSGraphConvolution3DOpDescriptor *)forwardConvolutionDescriptor
                                                                   name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution3DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
                                                              sourceTensor:(MPSGraphTensor *)source
                                                               outputShape:(MPSShape *)outputShape
                                              forwardConvolutionDescriptor:(MPSGraphConvolution3DOpDescriptor *)forwardConvolutionDescriptor
                                                                      name:(NSString * _Nullable)name;

- (MPSGraphTensor *)convolution3DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient
                                                              sourceTensor:(MPSGraphTensor *)source
                                                         outputShapeTensor:(MPSGraphTensor *)outputShapeTensor
                                              forwardConvolutionDescriptor:(MPSGraphConvolution3DOpDescriptor *)forwardConvolutionDescriptor
                                                                      name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphConvolutionOps_h */
