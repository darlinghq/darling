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

#ifndef MPSGraphTensorShapeOps_h
#define MPSGraphTensorShapeOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (TensorShapeOps)

- (MPSGraphTensor *)reshapeTensor:(MPSGraphTensor *)tensor
                        withShape:(MPSShape *)shape
                             name:(NSString * _Nullable)name;

- (MPSGraphTensor *)reshapeTensor:(MPSGraphTensor *)tensor
                  withShapeTensor:(MPSGraphTensor *)shapeTensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)transposeTensor:(MPSGraphTensor *)tensor
                          dimension:(NSUInteger)dimensionIndex
                      withDimension:(NSUInteger)dimensionIndex2
                               name:(NSString * _Nullable)name;

- (MPSGraphTensor *)transposeTensor:(MPSGraphTensor *)tensor
                        permutation:(NSArray<NSNumber *> *)permutation
                               name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                      dimension:(NSUInteger)dimensionIndex
                          start:(NSInteger)start
                         length:(NSInteger)length
                           name:(NSString * _Nullable)name;

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                         starts:(NSArray<NSNumber *> *)starts
                           ends:(NSArray<NSNumber *> *)ends
                        strides:(NSArray<NSNumber *> *)strides
                           name:(NSString * _Nullable)name;

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                         starts:(NSArray<NSNumber *> *)starts
                           ends:(NSArray<NSNumber *> *)ends
                        strides:(NSArray<NSNumber *> *)strides
                      startMask:(uint32_t)startMask
                        endMask:(uint32_t)endMask
                    squeezeMask:(uint32_t)squeezeMask
                           name:(NSString * _Nullable)name;

- (MPSGraphTensor *)concatTensor:(MPSGraphTensor *)tensor
                      withTensor:(MPSGraphTensor *)tensor2
                       dimension:(NSInteger)dimensionIndex
                            name:(NSString * _Nullable)name;

- (MPSGraphTensor *)concatTensors:(NSArray<MPSGraphTensor *> *)tensors
                        dimension:(NSInteger)dimensionIndex
                             name:(NSString * _Nullable)name;

- (MPSGraphTensor *)concatTensors:(NSArray<MPSGraphTensor *> *)tensors
                        dimension:(NSInteger)dimensionIndex
                       interleave:(BOOL)interleave
                             name:(NSString * _Nullable)name;

- (MPSGraphTensor *)tileTensor:(MPSGraphTensor *)tensor
                withMultiplier:(MPSShape *)multiplier
                          name:(NSString * _Nullable)name;

- (MPSGraphTensor *)broadcastTensor:(MPSGraphTensor *)tensor
                            toShape:(MPSShape *)shape
                               name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)broadcastTensor:(MPSGraphTensor *)tensor
                      toShapeTensor:(MPSGraphTensor *)shapeTensor
                               name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)shapeOfTensor:(MPSGraphTensor *)tensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)castTensor:(MPSGraphTensor *)tensor
                        toType:(MPSDataType)type
                          name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)reinterpretCastTensor:(MPSGraphTensor *)tensor
                                   toType:(MPSDataType)type
                                     name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(13.2), ios(16.3), tvos(16.3));

- (MPSGraphTensor *)stackTensors:(NSArray<MPSGraphTensor *> *)inputTensors
                            axis:(NSInteger)axis
                            name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                                splitSizes:(NSArray<NSNumber *> *)splitSizes
                                      axis:(NSInteger)axis
                                      name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                          splitSizesTensor:(MPSGraphTensor *)splitSizesTensor
                                      axis:(NSInteger)axis
                                      name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                                 numSplits:(NSUInteger)numSplits
                                      axis:(NSInteger)axis
                                      name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor
                             axis:(NSInteger)axis
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor
                             axes:(NSArray<NSNumber *> *)axes
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor
                       axesTensor:(MPSGraphTensor *)axesTensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor
                                  axis:(NSInteger)axis
                                  name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor
                                  axes:(NSArray<NSNumber *> *)axes
                                  name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor
                            axesTensor:(MPSGraphTensor *)axesTensor
                                  name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)flatten2DTensor:(MPSGraphTensor *)tensor
                               axis:(NSInteger)axis
                               name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)flatten2DTensor:(MPSGraphTensor *)tensor
                         axisTensor:(MPSGraphTensor *)axisTensor
                               name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor
                             axes:(NSArray<NSNumber *> *)axes
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor
                       axesTensor:(MPSGraphTensor *)axesTensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor
                             name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)coordinateAlongAxis:(NSInteger)axis
                              withShape:(MPSShape *)shape
                                   name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (MPSGraphTensor *)coordinateAlongAxis:(NSInteger)axis
                        withShapeTensor:(MPSGraphTensor *)shapeTensor
                                   name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphTensorShapeOps_h */
