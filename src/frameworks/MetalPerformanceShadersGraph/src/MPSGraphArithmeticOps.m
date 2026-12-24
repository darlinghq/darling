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

// MPSGraphArithmeticOps: every operation is an elementwise kernel from the expression table in
// MPSGraphArithmeticMSL.c.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphArithmeticOps.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

__attribute__((constructor)) static void MPSGraphRegisterArithmeticOps(void)
{
    MPSGraphRegisterElementwiseOps(MPSGraphArithmeticElementwiseOps);
}

#define UNARY_METHOD(selectorName, kernel) \
    - (MPSGraphTensor *)selectorName##WithTensor:(MPSGraphTensor *)tensor name:(NSString *)name \
    { \
        return [self _tensorWithKernel:kernel inputs:@[ tensor ] attributes:nil name:name]; \
    }

#define BINARY_METHOD(selectorName, kernel) \
    - (MPSGraphTensor *)selectorName##WithPrimaryTensor:(MPSGraphTensor *)primaryTensor \
                                        secondaryTensor:(MPSGraphTensor *)secondaryTensor \
                                                   name:(NSString *)name \
    { \
        return [self _tensorWithKernel:kernel inputs:@[ primaryTensor, secondaryTensor ] attributes:nil name:name]; \
    }

@implementation MPSGraph (ArithmeticOps)

UNARY_METHOD(identity, "identity")
UNARY_METHOD(exponent, "exponent")
UNARY_METHOD(exponentBase2, "exponentBase2")
UNARY_METHOD(exponentBase10, "exponentBase10")
UNARY_METHOD(logarithm, "logarithm")
UNARY_METHOD(logarithmBase2, "logarithmBase2")
UNARY_METHOD(logarithmBase10, "logarithmBase10")
UNARY_METHOD(square, "square")
UNARY_METHOD(squareRoot, "squareRoot")
UNARY_METHOD(reciprocalSquareRoot, "reciprocalSquareRoot")
UNARY_METHOD(reverseSquareRoot, "reciprocalSquareRoot")
UNARY_METHOD(reciprocal, "reciprocal")
UNARY_METHOD(absolute, "absolute")
UNARY_METHOD(absoluteSquare, "absoluteSquare")
UNARY_METHOD(negative, "negative")
UNARY_METHOD(sign, "sign")
UNARY_METHOD(signbit, "signbit")
UNARY_METHOD(ceil, "ceil")
UNARY_METHOD(floor, "floor")
UNARY_METHOD(round, "round")
UNARY_METHOD(rint, "rint")
UNARY_METHOD(truncate, "truncate")
UNARY_METHOD(sin, "sin")
UNARY_METHOD(cos, "cos")
UNARY_METHOD(tan, "tan")
UNARY_METHOD(sinh, "sinh")
UNARY_METHOD(cosh, "cosh")
UNARY_METHOD(tanh, "tanh")
UNARY_METHOD(asin, "asin")
UNARY_METHOD(acos, "acos")
UNARY_METHOD(atan, "atan")
UNARY_METHOD(asinh, "asinh")
UNARY_METHOD(acosh, "acosh")
UNARY_METHOD(atanh, "atanh")
UNARY_METHOD(not, "not")
UNARY_METHOD(isInfinite, "isInfinite")
UNARY_METHOD(isFinite, "isFinite")
UNARY_METHOD(isNaN, "isNaN")
UNARY_METHOD(erf, "erf")
UNARY_METHOD(bitwiseNOT, "bitwiseNOT")
UNARY_METHOD(bitwisePopulationCount, "bitwisePopulationCount")

BINARY_METHOD(addition, "addition")
BINARY_METHOD(subtraction, "subtraction")
BINARY_METHOD(multiplication, "multiplication")
BINARY_METHOD(division, "division")
BINARY_METHOD(divisionNoNaN, "divisionNoNaN")
BINARY_METHOD(modulo, "modulo")
BINARY_METHOD(floorModulo, "floorModulo")
BINARY_METHOD(power, "power")
BINARY_METHOD(minimum, "minimum")
BINARY_METHOD(maximum, "maximum")
BINARY_METHOD(minimumWithNaNPropagation, "minimumWithNaNPropagation")
BINARY_METHOD(maximumWithNaNPropagation, "maximumWithNaNPropagation")
BINARY_METHOD(equal, "equal")
BINARY_METHOD(notEqual, "notEqual")
BINARY_METHOD(lessThan, "lessThan")
BINARY_METHOD(lessThanOrEqualTo, "lessThanOrEqualTo")
BINARY_METHOD(greaterThan, "greaterThan")
BINARY_METHOD(greaterThanOrEqualTo, "greaterThanOrEqualTo")
BINARY_METHOD(logicalAND, "logicalAND")
BINARY_METHOD(logicalOR, "logicalOR")
BINARY_METHOD(logicalNAND, "logicalNAND")
BINARY_METHOD(logicalNOR, "logicalNOR")
BINARY_METHOD(logicalXOR, "logicalXOR")
BINARY_METHOD(logicalXNOR, "logicalXNOR")
BINARY_METHOD(atan2, "atan2")
BINARY_METHOD(bitwiseAND, "bitwiseAND")
BINARY_METHOD(bitwiseOR, "bitwiseOR")
BINARY_METHOD(bitwiseXOR, "bitwiseXOR")
BINARY_METHOD(bitwiseLeftShift, "bitwiseLeftShift")
BINARY_METHOD(bitwiseRightShift, "bitwiseRightShift")

- (MPSGraphTensor *)selectWithPredicateTensor:(MPSGraphTensor *)predicateTensor
                          truePredicateTensor:(MPSGraphTensor *)truePredicateTensor
                         falsePredicateTensor:(MPSGraphTensor *)falseSelectTensor
                                         name:(NSString *)name
{
    return [self _tensorWithKernel:"select"
                            inputs:@[ predicateTensor, truePredicateTensor, falseSelectTensor ]
                        attributes:nil
                              name:name];
}

- (MPSGraphTensor *)clampWithTensor:(MPSGraphTensor *)tensor
                     minValueTensor:(MPSGraphTensor *)minValueTensor
                     maxValueTensor:(MPSGraphTensor *)maxValueTensor
                               name:(NSString *)name
{
    return [self _tensorWithKernel:"clamp"
                            inputs:@[ tensor, minValueTensor, maxValueTensor ]
                        attributes:nil
                              name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
