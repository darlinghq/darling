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

// MPSGraphMatrixMultiplicationOps: matrices are the two innermost dimensions and the outer (batch)
// dimensions broadcast against each other (NumPy matmul rules). A rank-1 primary operand is a row
// vector and a rank-1 secondary operand a column vector; that dimension is dropped from the result.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphMatrixMultiplicationOps.h>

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

// The operands as matrices of rank 2 or more (vectors widened), and the result's type.
static BOOL matmulShapes(const MPSGraphTypeInfo *a, const MPSGraphTypeInfo *b, MPSGraphTypeInfo *am,
                         MPSGraphTypeInfo *bm, MPSGraphTypeInfo *result, NSError **error)
{
    if (a->rank == 0 || b->rank == 0)
        return fail(error, MPSGraphMakeError(@"matrix multiplication needs operands of rank 1 or more"));
    *am = *a;
    *bm = *b;
    if (a->rank == 1) {
        am->rank = 2;
        am->shape[0] = 1;
        am->shape[1] = a->shape[0];
    }
    if (b->rank == 1) {
        bm->rank = 2;
        bm->shape[0] = b->shape[0];
        bm->shape[1] = 1;
    }
    int64_t k1 = am->shape[am->rank - 1], k2 = bm->shape[bm->rank - 2];
    if (k1 >= 0 && k2 >= 0 && k1 != k2)
        return fail(error, MPSGraphMakeError(@"matrix multiplication: inner dimensions %lld and %lld differ",
                                             (long long)k1, (long long)k2));

    MPSGraphTypeInfo aBatch = MPSGraphTypeMake(a->dataType, am->rank - 2, am->shape);
    MPSGraphTypeInfo bBatch = MPSGraphTypeMake(a->dataType, bm->rank - 2, bm->shape);
    MPSGraphTypeInfo batch = aBatch;
    if (!MPSGraphBroadcastShapes(&aBatch, &bBatch, &batch, error))
        return NO;
    if (batch.rank + 2 > MPSGRAPH_MAX_RANK)
        return fail(error, MPSGraphMakeError(@"matrix multiplication: rank too large"));

    *result = batch;
    result->dataType = a->dataType;
    if (a->rank != 1)
        result->shape[result->rank++] = am->shape[am->rank - 2];
    if (b->rank != 1)
        result->shape[result->rank++] = bm->shape[bm->rank - 1];
    return YES;
}

static BOOL inferMatMul(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    if (inputCount != 2)
        return fail(error, MPSGraphMakeError(@"matrix multiplication takes two operands"));
    char *probe = MPSGraphMSLMatMul(inputs[0].dataType, inputs[1].dataType, inputs[0].dataType);
    if (probe == NULL)
        return fail(error, MPSGraphMakeError(@"matrix multiplication is not defined for data type 0x%x",
                                             (unsigned)inputs[0].dataType));
    free(probe);
    MPSGraphTypeInfo result;
    if (inputs[0].rank < 0 || inputs[1].rank < 0) {
        result = MPSGraphTypeMake(inputs[0].dataType, -1, NULL);
    } else {
        MPSGraphTypeInfo am, bm;
        if (!matmulShapes(&inputs[0], &inputs[1], &am, &bm, &result, error))
            return NO;
    }
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

static BOOL encodeMatMul(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphTypeInfo am, bm, result;
    if (!matmulShapes(&inputs[0].type, &inputs[1].type, &am, &bm, &result, error))
        return NO;
    int64_t count = MPSGraphTypeElementCount(&outputs[0].type);
    if (count < 0 || count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"matrix multiplication result too large"));

    MPSGraphMatMulParams params;
    memset(&params, 0, sizeof(params));
    params.count = (uint32_t)count;
    params.M = (uint32_t)am.shape[am.rank - 2];
    params.K = (uint32_t)am.shape[am.rank - 1];
    params.N = (uint32_t)bm.shape[bm.rank - 1];

    // batch dimensions of the result, and each operand's batch strides aligned to them
    int32_t batchRank = (am.rank > bm.rank ? am.rank : bm.rank) - 2;
    params.batchRank = (uint32_t)batchRank;
    uint64_t aStride = (uint64_t)params.M * params.K, bStride = (uint64_t)params.K * params.N;
    for (int32_t d = batchRank - 1, da = am.rank - 3, db = bm.rank - 3; d >= 0; d--, da--, db--) {
        int64_t la = da >= 0 ? am.shape[da] : 1;
        int64_t lb = db >= 0 ? bm.shape[db] : 1;
        params.batchShape[d] = (uint32_t)(la > lb ? la : lb);
        params.aBatchStride[d] = la == 1 ? 0 : (uint32_t)aStride;
        params.bBatchStride[d] = lb == 1 ? 0 : (uint32_t)bStride;
        aStride *= (uint64_t)la;
        bStride *= (uint64_t)lb;
    }
    if (aStride > UINT32_MAX || bStride > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"matrix multiplication operands too large"));

    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder,
                                   MPSGraphMSLMatMul(inputs[0].type.dataType, inputs[1].type.dataType,
                                                     outputs[0].type.dataType),
                                   "mpsgraph_matmul", bindings, 3, &params, sizeof(params), params.count, error);
}

static const MPSGraphKernel kMatMulKernels[] = {
    { "matrixMultiplication", 0, inferMatMul, encodeMatMul, NULL, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kMatMulKernels)

@implementation MPSGraph (MatrixMultiplicationOps)

- (MPSGraphTensor *)matrixMultiplicationWithPrimaryTensor:(MPSGraphTensor *)primaryTensor
                                          secondaryTensor:(MPSGraphTensor *)secondaryTensor
                                                     name:(NSString *)name
{
    return [self _tensorWithKernel:"matrixMultiplication" inputs:@[ primaryTensor, secondaryTensor ]
                        attributes:nil name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
