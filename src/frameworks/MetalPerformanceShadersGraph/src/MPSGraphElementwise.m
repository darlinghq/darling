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

// The shared elementwise kernel: inference broadcasts the operands (NumPy rules) and encoding runs
// the MSL generated for the operation's expression and the operands' data types.

#import "MPSGraphKernel.h"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

#include <stdlib.h>
#include <string.h>

static BOOL fail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

static BOOL inferElementwise(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                             MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphElementwiseOp *ew = MPSGraphOperationKernel(op)->data;
    if (inputCount != ew->arity)
        return fail(error, MPSGraphMakeError(@"%s takes %u operands, got %lu", ew->name, (unsigned)ew->arity,
                                             (unsigned long)inputCount));
    MPSDataType sourceType = inputs[ew->typeSource].dataType;
    if (MPSGraphElementwiseExpression(ew, sourceType) == NULL)
        return fail(error, MPSGraphMakeError(@"%s is not defined for data type 0x%x", ew->name, (unsigned)sourceType));
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (MPSGraphMSLStorageType(inputs[i].dataType) == NULL)
            return fail(error, MPSGraphMakeError(@"%s: operand %lu has unsupported data type 0x%x", ew->name,
                                                 (unsigned long)i, (unsigned)inputs[i].dataType));
    }

    MPSGraphTypeInfo result = inputs[0];
    result.hostData = NULL;
    for (NSUInteger i = 1; i < inputCount; i++) {
        MPSGraphTypeInfo next = result;
        if (!MPSGraphBroadcastShapes(&result, &inputs[i], &next, error))
            return NO;
        result = next;
    }
    result.dataType = ew->result == MPSGraphResultBool ? MPSDataTypeBool : sourceType;
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

// Strides of an operand read at the coordinates of the output: its packed strides, aligned to the
// output's trailing dimensions, and 0 along dimensions it is broadcast in.
static void broadcastStrides(const MPSGraphTypeInfo *operand, const MPSGraphTypeInfo *output, uint32_t *strides)
{
    int64_t packed[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(operand, packed);
    int32_t lead = output->rank - operand->rank;
    for (int32_t d = 0; d < output->rank; d++) {
        int32_t od = d - lead;
        strides[d] = (od < 0 || operand->shape[od] == 1) ? 0 : (uint32_t)packed[od];
    }
}

static BOOL encodeElementwise(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                              NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                              NSError **error)
{
    const MPSGraphElementwiseOp *ew = MPSGraphOperationKernel(op)->data;
    const MPSGraphTypeInfo *out = &outputs[0].type;
    int64_t count = MPSGraphTypeElementCount(out);
    if (count < 0 || count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"%s: output of %lld elements is not supported", ew->name, (long long)count));

    MPSGraphElementwiseParams params;
    memset(&params, 0, sizeof(params));
    params.count = (uint32_t)count;
    params.rank = (uint32_t)out->rank;
    for (int32_t d = 0; d < out->rank; d++)
        params.shape[d] = (uint32_t)out->shape[d];
    uint32_t *strides[3] = { params.stride0, params.stride1, params.stride2 };
    uint32_t types[3] = { 0, 0, 0 };
    MPSGraphBinding bindings[4];
    for (NSUInteger i = 0; i < inputCount; i++) {
        broadcastStrides(&inputs[i].type, out, strides[i]);
        types[i] = inputs[i].type.dataType;
        bindings[i].buffer = inputs[i].buffer;
        bindings[i].offset = inputs[i].offset;
    }
    bindings[inputCount].buffer = outputs[0].buffer;
    bindings[inputCount].offset = outputs[0].offset;
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLElementwise(ew, types, out->dataType), "mpsgraph_elementwise",
                                   bindings, inputCount + 1, &params, sizeof(params), (NSUInteger)count, error);
}

void MPSGraphRegisterElementwiseOps(const MPSGraphElementwiseOp *ops)
{
    NSUInteger count = 0;
    while (ops[count].name != NULL)
        count++;
    // kept for the life of the process, as the registry requires
    MPSGraphKernel *kernels = calloc(count ? count : 1, sizeof(MPSGraphKernel));
    if (kernels == NULL)
        return;
    for (NSUInteger i = 0; i < count; i++) {
        kernels[i].name = ops[i].name;
        kernels[i].infer = inferElementwise;
        kernels[i].encode = encodeElementwise;
        kernels[i].data = &ops[i];
    }
    MPSGraphRegisterKernels(kernels, count);
}
