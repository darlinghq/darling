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

#ifndef MPSGraphOptimizerOps_h
#define MPSGraphOptimizerOps_h

#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraph (OptimizerOps)

- (MPSGraphTensor *)stochasticGradientDescentWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                                       valuesTensor:(MPSGraphTensor *)valuesTensor
                                                     gradientTensor:(MPSGraphTensor *)gradientTensor
                                                               name:(NSString * _Nullable)name;

- (MPSGraphOperation *)applyStochasticGradientDescentWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                                                   variable:(MPSGraphVariableOp *)variable
                                                             gradientTensor:(MPSGraphTensor *)gradientTensor
                                                                       name:(NSString * _Nullable)name;

- (NSArray<MPSGraphTensor *> *)adamWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                              beta1Tensor:(MPSGraphTensor *)beta1Tensor
                                              beta2Tensor:(MPSGraphTensor *)beta2Tensor
                                            epsilonTensor:(MPSGraphTensor *)epsilonTensor
                                         beta1PowerTensor:(MPSGraphTensor *)beta1PowerTensor
                                         beta2PowerTensor:(MPSGraphTensor *)beta2PowerTensor
                                             valuesTensor:(MPSGraphTensor *)valuesTensor
                                           momentumTensor:(MPSGraphTensor *)momentumTensor
                                           velocityTensor:(MPSGraphTensor *)velocityTensor
                                    maximumVelocityTensor:(MPSGraphTensor * _Nullable)maximumVelocityTensor
                                           gradientTensor:(MPSGraphTensor *)gradientTensor
                                                     name:(NSString * _Nullable)name;

- (NSArray<MPSGraphTensor *> *)adamWithCurrentLearningRateTensor:(MPSGraphTensor *)currentLearningRateTensor
                                                     beta1Tensor:(MPSGraphTensor *)beta1Tensor
                                                     beta2Tensor:(MPSGraphTensor *)beta2Tensor
                                                   epsilonTensor:(MPSGraphTensor *)epsilonTensor
                                                    valuesTensor:(MPSGraphTensor *)valuesTensor
                                                  momentumTensor:(MPSGraphTensor *)momentumTensor
                                                  velocityTensor:(MPSGraphTensor *)velocityTensor
                                           maximumVelocityTensor:(MPSGraphTensor * _Nullable)maximumVelocityTensor
                                                  gradientTensor:(MPSGraphTensor *)gradientTensor
                                                            name:(NSString * _Nullable)name;

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphOptimizerOps_h */
