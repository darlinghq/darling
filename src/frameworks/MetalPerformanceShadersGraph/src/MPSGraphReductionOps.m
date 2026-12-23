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

// MPSGraphReductionOps: the result keeps the input's rank, with every reduced dimension of length
// 1. Argument reductions give int32 indices along their one axis (the first index of an extreme
// value), and/or give bool.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphReductionOps.h>

#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

static BOOL fail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

// The reduced axes as a mask over the input's dimensions; nil axes reduce every dimension.
static BOOL reducedMask(MPSGraphOperation *op, int32_t rank, BOOL *mask, NSError **error)
{
    NSArray<NSNumber *> *axes = MPSGraphOperationAttributes(op)[@"axes"];
    for (int32_t d = 0; d < rank; d++)
        mask[d] = axes == nil;
    for (NSNumber *axis in axes) {
        int32_t normalized;
        if (!MPSGraphNormalizeAxis(axis.integerValue, rank, &normalized, error))
            return NO;
        mask[normalized] = YES;
    }
    return YES;
}

static BOOL inferReduction(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphReduceOp reduce = (MPSGraphReduceOp)(uintptr_t)MPSGraphOperationKernel(op)->data;
    if (inputCount != 1)
        return fail(error, MPSGraphMakeError(@"a reduction takes one operand"));
    MPSGraphTypeInfo type = inputs[0];
    type.hostData = NULL;
    MPSDataType outType = type.dataType;
    if (reduce == MPSGraphReduceArgMax || reduce == MPSGraphReduceArgMin) {
        outType = MPSDataTypeInt32;
        if ([MPSGraphOperationAttributes(op)[@"axes"] count] != 1)
            return fail(error, MPSGraphMakeError(@"an argument reduction takes exactly one axis"));
    } else if (reduce == MPSGraphReduceAnd || reduce == MPSGraphReduceOr) {
        outType = MPSDataTypeBool;
    }
    char *probe = MPSGraphMSLReduce(reduce, type.dataType, outType);
    if (probe == NULL)
        return fail(error, MPSGraphMakeError(@"this reduction is not defined for data type 0x%x", (unsigned)type.dataType));
    free(probe);

    if (type.rank >= 0) {
        BOOL mask[MPSGRAPH_MAX_RANK];
        if (!reducedMask(op, type.rank, mask, error))
            return NO;
        for (int32_t d = 0; d < type.rank; d++) {
            if (mask[d])
                type.shape[d] = 1;
        }
    }
    type.dataType = outType;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeReduction(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                            NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                            NSError **error)
{
    MPSGraphReduceOp reduce = (MPSGraphReduceOp)(uintptr_t)MPSGraphOperationKernel(op)->data;
    const MPSGraphTypeInfo *in = &inputs[0].type;
    BOOL mask[MPSGRAPH_MAX_RANK];
    if (!reducedMask(op, in->rank, mask, error))
        return NO;

    int64_t strides[MPSGRAPH_MAX_RANK];
    uint64_t total = MPSGraphPackedStrides(in, strides);
    if (total > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"tensor of %llu elements is too large", (unsigned long long)total));

    MPSGraphReduceParams params;
    memset(&params, 0, sizeof(params));
    params.rank = (uint32_t)in->rank;
    params.outCount = 1;
    params.redCount = 1;
    for (int32_t d = 0; d < in->rank; d++) {
        params.inStride[d] = (uint32_t)strides[d];
        if (mask[d]) {
            params.outShape[d] = 1;
            params.redShape[params.redRank] = (uint32_t)in->shape[d];
            params.redStride[params.redRank] = (uint32_t)strides[d];
            params.redRank++;
            params.redCount *= (uint32_t)in->shape[d];
        } else {
            params.outShape[d] = (uint32_t)in->shape[d];
            params.outCount *= (uint32_t)in->shape[d];
        }
    }
    MPSGraphBinding bindings[2] = {
        { inputs[0].buffer, inputs[0].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLReduce(reduce, in->dataType, outputs[0].type.dataType),
                                   "mpsgraph_reduce", bindings, 2, &params, sizeof(params), params.outCount, error);
}

#define REDUCTION(name, op) { name, 0, inferReduction, encodeReduction, NULL, (const void *)(uintptr_t)(op), NULL }

static const MPSGraphKernel kReductionKernels[] = {
    REDUCTION("reductionSum", MPSGraphReduceSum),
    REDUCTION("reductionProduct", MPSGraphReduceProduct),
    REDUCTION("reductionMaximum", MPSGraphReduceMax),
    REDUCTION("reductionMinimum", MPSGraphReduceMin),
    REDUCTION("reductionMaximumPropagateNaN", MPSGraphReduceMaxPropagateNaN),
    REDUCTION("reductionMinimumPropagateNaN", MPSGraphReduceMinPropagateNaN),
    REDUCTION("reductionArgMaximum", MPSGraphReduceArgMax),
    REDUCTION("reductionArgMinimum", MPSGraphReduceArgMin),
    REDUCTION("reductionAnd", MPSGraphReduceAnd),
    REDUCTION("reductionOr", MPSGraphReduceOr),
};
MPSGRAPH_REGISTER_KERNELS(kReductionKernels)

#define REDUCTION_METHODS(selectorName, kernel) \
    - (MPSGraphTensor *)selectorName##WithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name \
    { \
        return [self _tensorWithKernel:kernel inputs:@[ tensor ] attributes:@{ @"axes": @[ @(axis) ] } name:name]; \
    } \
    - (MPSGraphTensor *)selectorName##WithTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name \
    { \
        NSDictionary *attributes = axes != nil ? @{ @"axes": [[axes copy] autorelease] } : nil; \
        return [self _tensorWithKernel:kernel inputs:@[ tensor ] attributes:attributes name:name]; \
    }

@implementation MPSGraph (ReductionOps)

REDUCTION_METHODS(reductionSum, "reductionSum")
REDUCTION_METHODS(reductionProduct, "reductionProduct")
REDUCTION_METHODS(reductionMaximum, "reductionMaximum")
REDUCTION_METHODS(reductionMinimum, "reductionMinimum")
REDUCTION_METHODS(reductionMaximumPropagateNaN, "reductionMaximumPropagateNaN")
REDUCTION_METHODS(reductionMinimumPropagateNaN, "reductionMinimumPropagateNaN")
REDUCTION_METHODS(reductionAnd, "reductionAnd")
REDUCTION_METHODS(reductionOr, "reductionOr")

- (MPSGraphTensor *)reductionArgMaximumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"reductionArgMaximum" inputs:@[ tensor ] attributes:@{ @"axes": @[ @(axis) ] } name:name];
}

- (MPSGraphTensor *)reductionArgMinimumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"reductionArgMinimum" inputs:@[ tensor ] attributes:@{ @"axes": @[ @(axis) ] } name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
