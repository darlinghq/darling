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
    // QUIRK: only the diagonal term of the Jacobian, gradient * y * (1 - y) with y = softMax(source),
    // not the full product y * (gradient - sum(gradient * y)). gradientForPrimaryTensor: through
    // softMax does give the full product. Evidence: black-box observation on macOS 27.3 arm64
    // (tier 2), axes 0 and 1. Test: test_quirk_softmax_gradient_is_diagonal.
    MPSGraphTensor *y = [self softMaxWithTensor:source axis:axis name:nil];
    MPSGraphTensor *one = [self constantWithScalar:1 dataType:y.dataType];
    MPSGraphTensor *slope = [self multiplicationWithPrimaryTensor:y
                                                  secondaryTensor:[self subtractionWithPrimaryTensor:one
                                                                                     secondaryTensor:y name:nil]
                                                             name:nil];
    return [self multiplicationWithPrimaryTensor:gradient secondaryTensor:slope name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
