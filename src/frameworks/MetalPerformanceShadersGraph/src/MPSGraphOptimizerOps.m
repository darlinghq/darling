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

// MPSGraphOptimizerOps, composed of arithmetic operations (and an assignment for the form that
// updates a variable).

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphArithmeticOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphOptimizerOps.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@implementation MPSGraph (OptimizerOps)

- (MPSGraphTensor *)stochasticGradientDescentWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                                       valuesTensor:(MPSGraphTensor *)valuesTensor
                                                     gradientTensor:(MPSGraphTensor *)gradientTensor
                                                               name:(NSString *)name
{
    MPSGraphTensor *step = [self multiplicationWithPrimaryTensor:learningRateTensor secondaryTensor:gradientTensor name:nil];
    return [self subtractionWithPrimaryTensor:valuesTensor secondaryTensor:step name:name];
}

- (MPSGraphOperation *)applyStochasticGradientDescentWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                                                   variable:(MPSGraphVariableOp *)variable
                                                             gradientTensor:(MPSGraphTensor *)gradientTensor
                                                                       name:(NSString *)name
{
    MPSGraphTensor *values = variable.outputTensors.firstObject;
    MPSGraphTensor *updated = [self stochasticGradientDescentWithLearningRateTensor:learningRateTensor
                                                                       valuesTensor:values
                                                                     gradientTensor:gradientTensor
                                                                               name:nil];
    return [self assignVariable:values withValueOfTensor:updated name:name];
}

// beta * state + (1 - beta) * value
- (MPSGraphTensor *)_adamAverage:(MPSGraphTensor *)state value:(MPSGraphTensor *)value beta:(MPSGraphTensor *)beta
{
    MPSGraphTensor *one = [self constantWithScalar:1 shape:@[] dataType:beta.dataType];
    MPSGraphTensor *rest = [self subtractionWithPrimaryTensor:one secondaryTensor:beta name:nil];
    MPSGraphTensor *old = [self multiplicationWithPrimaryTensor:beta secondaryTensor:state name:nil];
    MPSGraphTensor *added = [self multiplicationWithPrimaryTensor:rest secondaryTensor:value name:nil];
    return [self additionWithPrimaryTensor:old secondaryTensor:added name:nil];
}

- (NSArray<MPSGraphTensor *> *)adamWithCurrentLearningRateTensor:(MPSGraphTensor *)currentLearningRateTensor
                                                     beta1Tensor:(MPSGraphTensor *)beta1Tensor
                                                     beta2Tensor:(MPSGraphTensor *)beta2Tensor
                                                   epsilonTensor:(MPSGraphTensor *)epsilonTensor
                                                    valuesTensor:(MPSGraphTensor *)valuesTensor
                                                  momentumTensor:(MPSGraphTensor *)momentumTensor
                                                  velocityTensor:(MPSGraphTensor *)velocityTensor
                                           maximumVelocityTensor:(MPSGraphTensor *)maximumVelocityTensor
                                                  gradientTensor:(MPSGraphTensor *)gradientTensor
                                                            name:(NSString *)name
{
    MPSGraphTensor *momentum = [self _adamAverage:momentumTensor value:gradientTensor beta:beta1Tensor];
    MPSGraphTensor *squares = [self squareWithTensor:gradientTensor name:nil];
    MPSGraphTensor *velocity = [self _adamAverage:velocityTensor value:squares beta:beta2Tensor];
    MPSGraphTensor *maximum = maximumVelocityTensor != nil
        ? [self maximumWithPrimaryTensor:maximumVelocityTensor secondaryTensor:velocity name:nil]
        : nil;
    MPSGraphTensor *root = [self squareRootWithTensor:maximum != nil ? maximum : velocity name:nil];
    MPSGraphTensor *denominator = [self additionWithPrimaryTensor:root secondaryTensor:epsilonTensor name:nil];
    MPSGraphTensor *scaled = [self multiplicationWithPrimaryTensor:currentLearningRateTensor secondaryTensor:momentum name:nil];
    MPSGraphTensor *step = [self divisionWithPrimaryTensor:scaled secondaryTensor:denominator name:nil];
    MPSGraphTensor *values = [self subtractionWithPrimaryTensor:valuesTensor secondaryTensor:step name:name];
    if (maximum != nil)
        return @[ values, momentum, velocity, maximum ];
    return @[ values, momentum, velocity ];
}

- (NSArray<MPSGraphTensor *> *)adamWithLearningRateTensor:(MPSGraphTensor *)learningRateTensor
                                              beta1Tensor:(MPSGraphTensor *)beta1Tensor
                                              beta2Tensor:(MPSGraphTensor *)beta2Tensor
                                            epsilonTensor:(MPSGraphTensor *)epsilonTensor
                                         beta1PowerTensor:(MPSGraphTensor *)beta1PowerTensor
                                         beta2PowerTensor:(MPSGraphTensor *)beta2PowerTensor
                                             valuesTensor:(MPSGraphTensor *)valuesTensor
                                           momentumTensor:(MPSGraphTensor *)momentumTensor
                                           velocityTensor:(MPSGraphTensor *)velocityTensor
                                    maximumVelocityTensor:(MPSGraphTensor *)maximumVelocityTensor
                                           gradientTensor:(MPSGraphTensor *)gradientTensor
                                                     name:(NSString *)name
{
    // the current rate: learningRate * sqrt(1 - beta2^t) / (1 - beta1^t)
    MPSGraphTensor *one = [self constantWithScalar:1 shape:@[] dataType:learningRateTensor.dataType];
    MPSGraphTensor *rest1 = [self subtractionWithPrimaryTensor:one secondaryTensor:beta1PowerTensor name:nil];
    MPSGraphTensor *rest2 = [self subtractionWithPrimaryTensor:one secondaryTensor:beta2PowerTensor name:nil];
    MPSGraphTensor *root = [self squareRootWithTensor:rest2 name:nil];
    MPSGraphTensor *scaled = [self multiplicationWithPrimaryTensor:learningRateTensor secondaryTensor:root name:nil];
    MPSGraphTensor *rate = [self divisionWithPrimaryTensor:scaled secondaryTensor:rest1 name:nil];
    return [self adamWithCurrentLearningRateTensor:rate
                                       beta1Tensor:beta1Tensor
                                       beta2Tensor:beta2Tensor
                                     epsilonTensor:epsilonTensor
                                      valuesTensor:valuesTensor
                                    momentumTensor:momentumTensor
                                    velocityTensor:velocityTensor
                             maximumVelocityTensor:maximumVelocityTensor
                                    gradientTensor:gradientTensor
                                              name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
