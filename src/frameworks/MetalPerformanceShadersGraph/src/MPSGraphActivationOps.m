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

// MPSGraphActivationOps. reLU, leaky ReLU, sigmoid and their gradients are elementwise kernels
// (MPSGraphActivationMSL.c). softMax is composed of reductions and arithmetic, so that it is
// differentiated like them.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphActivationOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphArithmeticOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphReductionOps.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

__attribute__((constructor)) static void MPSGraphRegisterActivationOps(void)
{
    MPSGraphRegisterElementwiseOps(MPSGraphActivationElementwiseOps);
}

@implementation MPSGraph (ActivationOps)

- (MPSGraphTensor *)reLUWithTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    return [self _tensorWithKernel:"reLU" inputs:@[ tensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)reLUGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                        sourceTensor:(MPSGraphTensor *)source
                                                name:(NSString *)name
{
    return [self _tensorWithKernel:"reLUGradient" inputs:@[ gradient, source ] attributes:nil name:name];
}

- (MPSGraphTensor *)leakyReLUWithTensor:(MPSGraphTensor *)tensor alpha:(double)alpha name:(NSString *)name
{
    MPSGraphTensor *alphaTensor = [self constantWithScalar:alpha shape:@[] dataType:tensor.dataType];
    return [self leakyReLUWithTensor:tensor alphaTensor:alphaTensor name:name];
}

- (MPSGraphTensor *)leakyReLUWithTensor:(MPSGraphTensor *)tensor
                            alphaTensor:(MPSGraphTensor *)alphaTensor
                                   name:(NSString *)name
{
    return [self _tensorWithKernel:"leakyReLU" inputs:@[ tensor, alphaTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)leakyReLUGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                             sourceTensor:(MPSGraphTensor *)source
                                              alphaTensor:(MPSGraphTensor *)alphaTensor
                                                     name:(NSString *)name
{
    return [self _tensorWithKernel:"leakyReLUGradient" inputs:@[ gradient, source, alphaTensor ] attributes:nil
                              name:name];
}

- (MPSGraphTensor *)sigmoidWithTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    return [self _tensorWithKernel:"sigmoid" inputs:@[ tensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)sigmoidGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                           sourceTensor:(MPSGraphTensor *)source
                                                   name:(NSString *)name
{
    return [self _tensorWithKernel:"sigmoidGradient" inputs:@[ gradient, source ] attributes:nil name:name];
}

- (MPSGraphTensor *)softMaxWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    // the largest element is subtracted first so that exp cannot overflow
    MPSGraphTensor *largest = [self reductionMaximumWithTensor:tensor axis:axis name:nil];
    MPSGraphTensor *shifted = [self subtractionWithPrimaryTensor:tensor secondaryTensor:largest name:nil];
    MPSGraphTensor *powers = [self exponentWithTensor:shifted name:nil];
    MPSGraphTensor *total = [self reductionSumWithTensor:powers axis:axis name:nil];
    return [self divisionWithPrimaryTensor:powers secondaryTensor:total name:name];
}

- (MPSGraphTensor *)softMaxGradientWithIncomingGradient:(MPSGraphTensor *)gradient
                                           sourceTensor:(MPSGraphTensor *)source
                                                   axis:(NSInteger)axis
                                                   name:(NSString *)name
{
    // with y = softMax(source): y * (gradient - sum(gradient * y))
    MPSGraphTensor *y = [self softMaxWithTensor:source axis:axis name:nil];
    MPSGraphTensor *weighted = [self multiplicationWithPrimaryTensor:gradient secondaryTensor:y name:nil];
    MPSGraphTensor *total = [self reductionSumWithTensor:weighted axis:axis name:nil];
    MPSGraphTensor *difference = [self subtractionWithPrimaryTensor:gradient secondaryTensor:total name:nil];
    return [self multiplicationWithPrimaryTensor:y secondaryTensor:difference name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
