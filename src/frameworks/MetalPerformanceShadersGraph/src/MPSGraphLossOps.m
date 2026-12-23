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

// MPSGraphLossOps. The loss of each slice along the axis is -sum(labels * ln(softMax(source))),
// keeping the axis with length 1; the reduction type then keeps that (Axis), sums it, or averages
// it over the slices. Everything is composed of other operations, so it is differentiated like them.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphActivationOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphArithmeticOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphLossOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphReductionOps.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@implementation MPSGraph (LossOps)

// The number of slices, from a tensor with one element per slice (their shape may only be known
// when the graph runs).
- (MPSGraphTensor *)_lossSliceCount:(MPSGraphTensor *)perSlice
{
    MPSGraphTensor *zero = [self constantWithScalar:0 shape:@[] dataType:perSlice.dataType];
    MPSGraphTensor *one = [self constantWithScalar:1 shape:@[] dataType:perSlice.dataType];
    MPSGraphTensor *zeros = [self multiplicationWithPrimaryTensor:perSlice secondaryTensor:zero name:nil];
    MPSGraphTensor *ones = [self additionWithPrimaryTensor:zeros secondaryTensor:one name:nil];
    return [self reductionSumWithTensor:ones axes:nil name:nil];
}

- (MPSGraphTensor *)softMaxCrossEntropyWithSourceTensor:(MPSGraphTensor *)sourceTensor
                                           labelsTensor:(MPSGraphTensor *)labelsTensor
                                                   axis:(NSInteger)axis
                                          reductionType:(MPSGraphLossReductionType)reductionType
                                                   name:(NSString *)name
{
    // ln(softMax(x)) = x - m - ln(sum(exp(x - m))), with m the largest element
    MPSGraphTensor *largest = [self reductionMaximumWithTensor:sourceTensor axis:axis name:nil];
    MPSGraphTensor *shifted = [self subtractionWithPrimaryTensor:sourceTensor secondaryTensor:largest name:nil];
    MPSGraphTensor *total = [self reductionSumWithTensor:[self exponentWithTensor:shifted name:nil] axis:axis name:nil];
    MPSGraphTensor *logarithms = [self subtractionWithPrimaryTensor:shifted
                                                    secondaryTensor:[self logarithmWithTensor:total name:nil]
                                                               name:nil];
    MPSGraphTensor *products = [self multiplicationWithPrimaryTensor:labelsTensor secondaryTensor:logarithms name:nil];
    MPSGraphTensor *sums = [self reductionSumWithTensor:products axis:axis name:nil];
    MPSGraphTensor *loss = [self negativeWithTensor:sums name:reductionType == MPSGraphLossReductionTypeAxis ? name : nil];
    if (reductionType == MPSGraphLossReductionTypeAxis)
        return loss;
    MPSGraphTensor *summed = [self reductionSumWithTensor:loss axes:nil
                                                     name:reductionType == MPSGraphLossReductionTypeSum ? name : nil];
    if (reductionType == MPSGraphLossReductionTypeSum)
        return summed;
    return [self divisionWithPrimaryTensor:summed secondaryTensor:[self _lossSliceCount:loss] name:name];
}

- (MPSGraphTensor *)softMaxCrossEntropyGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradientTensor
                                                             sourceTensor:(MPSGraphTensor *)sourceTensor
                                                             labelsTensor:(MPSGraphTensor *)labelsTensor
                                                                     axis:(NSInteger)axis
                                                            reductionType:(MPSGraphLossReductionType)reductionType
                                                                     name:(NSString *)name
{
    // d loss / d source = softMax(source) * sum(labels) - labels, times the incoming gradient
    MPSGraphTensor *probabilities = [self softMaxWithTensor:sourceTensor axis:axis name:nil];
    MPSGraphTensor *weights = [self reductionSumWithTensor:labelsTensor axis:axis name:nil];
    MPSGraphTensor *scaled = [self multiplicationWithPrimaryTensor:probabilities secondaryTensor:weights name:nil];
    MPSGraphTensor *difference = [self subtractionWithPrimaryTensor:scaled secondaryTensor:labelsTensor name:nil];
    // QUIRK: a mean reduction does not divide this gradient by the number of slices (the loss
    // itself and gradientForPrimaryTensor: do). Evidence: black-box observation on macOS 27.3 arm64
    // (tier 2), all three reduction types. Test: test_quirk_cross_entropy_gradient_mean_is_not_divided.
    return [self multiplicationWithPrimaryTensor:gradientTensor secondaryTensor:difference name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
