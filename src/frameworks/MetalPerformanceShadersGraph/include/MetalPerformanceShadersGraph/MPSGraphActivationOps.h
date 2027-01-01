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

#ifndef MPSGraphActivationOps_h
#define MPSGraphActivationOps_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (ActivationOps)

- (MPSGraphTensor *)reLUWithTensor:(MPSGraphTensor *)tensor
                              name:(NSString * _Nullable)name;

- (MPSGraphTensor *)reLUGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                        sourceTensor:(MPSGraphTensor *)source
                                                name:(NSString * _Nullable)name;

- (MPSGraphTensor *)leakyReLUWithTensor:(MPSGraphTensor *)tensor
                                  alpha:(double)alpha
                                   name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)leakyReLUWithTensor:(MPSGraphTensor *)tensor
                            alphaTensor:(MPSGraphTensor *)alphaTensor
                                   name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)leakyReLUGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                             sourceTensor:(MPSGraphTensor *)source
                                              alphaTensor:(MPSGraphTensor *)alphaTensor
                                                     name:(NSString * _Nullable)name
    MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

- (MPSGraphTensor *)sigmoidWithTensor:(MPSGraphTensor *)tensor
                                 name:(NSString * _Nullable)name;

- (MPSGraphTensor *)sigmoidGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                           sourceTensor:(MPSGraphTensor *)source
                                                   name:(NSString * _Nullable)name;

- (MPSGraphTensor *)softMaxWithTensor:(MPSGraphTensor *)tensor
                                 axis:(NSInteger)axis
                                 name:(NSString * _Nullable)name;

- (MPSGraphTensor *)softMaxGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                           sourceTensor:(MPSGraphTensor *)source
                                                   axis:(NSInteger)axis
                                                   name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphActivationOps_h */
