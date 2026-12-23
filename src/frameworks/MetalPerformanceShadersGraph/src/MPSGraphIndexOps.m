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

// Gather, scatter, sort, topK, nonZero, oneHot, bandPart, cumulative and matrix inverse.
//
// Gather and the other ops moving elements copy their bit patterns; indices that are out of range
// read 0 in gathers and are skipped in scatters. Sorts are stable merge sorts on the GPU with NaN
// above every number. Variants taking an axis or k as a tensor need its value before the run (a
// constant or a fed tensor), as do nonZero's operand: its output shape is the number of non-zeros.

#import "MPSGraphKernel.h"
#import "MPSGraphIndexMSL.h"
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>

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

#define FAIL(...) return fail(error, MPSGraphMakeError(__VA_ARGS__))

static NSDictionary *attributes(MPSGraphOperation *op)
{
    return MPSGraphOperationAttributes(op);
}

static BOOL isInteger(MPSDataType type)
{
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(type);
    return cls == MPSGraphTypeClassSigned || cls == MPSGraphTypeClassUnsigned;
}

static void appendType(MPSGraphTypeList *outputs, MPSDataType dataType, int32_t rank, const int64_t *shape)
{
    MPSGraphTypeInfo type = MPSGraphTypeMake(dataType, rank, shape);
    MPSGraphTypeListAppend(outputs, &type);
}

static void appendUnknown(MPSGraphTypeList *outputs, MPSDataType dataType)
{
    appendType(outputs, dataType, -1, NULL);
}

static uint64_t product(const int64_t *shape, int32_t from, int32_t to)
{
    uint64_t count = 1;
    for (int32_t d = from; d < to; d++)
        count *= (uint64_t)shape[d];
    return count;
}

static BOOL sameShape(const MPSGraphTypeInfo *a, const MPSGraphTypeInfo *b, int32_t skip)
{
    if (a->rank != b->rank)
        return NO;
    for (int32_t d = 0; d < a->rank; d++) {
        if (d != skip && a->shape[d] >= 0 && b->shape[d] >= 0 && a->shape[d] != b->shape[d])
            return NO;
    }
    return YES;
}

// A shape attribute as a type; unknown when a dimension is.
static BOOL attributeShape(MPSGraphOperation *op, int32_t *rank, int64_t *dims, NSError **error)
{
    NSArray<NSNumber *> *shape = attributes(op)[@"shape"];
    if (shape.count > MPSGRAPH_MAX_RANK)
        FAIL(@"shape of rank %lu is too large", (unsigned long)shape.count);
    for (NSUInteger i = 0; i < shape.count; i++)
        dims[i] = shape[i].longLongValue;
    *rank = (int32_t)shape.count;
    return YES;
}

// A single integer from the attribute key, or else from the operand at index. *known is NO while
// the operand has no value yet.
static BOOL scalarValue(MPSGraphOperation *op, NSString *key, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        NSUInteger index, int64_t *value, BOOL *known, NSError **error)
{
    NSNumber *number = attributes(op)[key];
    *known = YES;
    if (number != nil) {
        *value = number.longLongValue;
        return YES;
    }
    if (index >= inputCount)
        FAIL(@"missing %@", key);
    if (inputs[index].hostData == NULL) {
        *known = NO;
        return YES;
    }
    int64_t values[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    if (!MPSGraphReadHostIntegers(&inputs[index], values, MPSGRAPH_MAX_RANK, &count, error))
        return NO;
    if (count != 1)
        FAIL(@"%@ must be one value", key);
    *value = values[0];
    return YES;
}

static BOOL dispatch(MPSGraphEncoder *encoder, char *source, const char *function, const MPSGraphValue *values,
                     NSUInteger valueCount, const void *params, size_t size, uint64_t threads, NSError **error)
{
    MPSGraphBinding bindings[6];
    for (NSUInteger i = 0; i < valueCount; i++) {
        bindings[i].buffer = values[i].buffer;
        bindings[i].offset = values[i].offset;
    }
    if (threads > UINT32_MAX) {
        free(source);
        FAIL(@"tensor too large");
    }
    return MPSGraphEncoderDispatch(encoder, source, function, bindings, valueCount, params, size, (NSUInteger)threads, error);
}

// A scratch buffer usable where an operand or result is.
static BOOL scratch(MPSGraphEncoder *encoder, NSUInteger length, MPSGraphValue *value, NSError **error)
{
    memset(value, 0, sizeof(*value));
    value->buffer = [encoder bufferWithLength:length];
    if (value->buffer == nil)
        FAIL(@"cannot allocate %lu bytes", (unsigned long)length);
    return YES;
}

// ---- gather ----

static BOOL gatherParts(MPSGraphOperation *op, const MPSGraphTypeInfo *src, const MPSGraphTypeInfo *idx,
                        int64_t axisValue, int32_t *outAxis, int32_t *outBatch, NSError **error)
{
    NSInteger batch = [attributes(op)[@"batchDimensions"] integerValue];
    int32_t axis;
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, src->rank, &axis, error))
        return NO;
    if (batch < 0 || batch > axis || batch > idx->rank)
        FAIL(@"gather: %ld batch dimensions do not fit the axis or the indices", (long)batch);
    for (NSInteger d = 0; d < batch; d++) {
        if (src->shape[d] >= 0 && idx->shape[d] >= 0 && src->shape[d] != idx->shape[d])
            FAIL(@"gather: batch dimensions differ");
    }
    *outAxis = axis;
    *outBatch = (int32_t)batch;
    return YES;
}

static BOOL inferGather(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0], *idx = &inputs[1];
    if (idx->dataType != MPSDataTypeInvalid && !isInteger(idx->dataType))
        FAIL(@"gather: indices must be integers");
    if (src->rank < 0 || idx->rank < 0) {
        appendUnknown(outputs, src->dataType);
        return YES;
    }
    int32_t axis, batch;
    if (!gatherParts(op, src, idx, [attributes(op)[@"axis"] longLongValue], &axis, &batch, error))
        return NO;
    int64_t dims[2 * MPSGRAPH_MAX_RANK];
    int32_t rank = 0;
    for (int32_t d = 0; d < axis; d++)
        dims[rank++] = src->shape[d];
    for (int32_t d = batch; d < idx->rank; d++)
        dims[rank++] = idx->shape[d];
    for (int32_t d = axis + 1; d < src->rank; d++)
        dims[rank++] = src->shape[d];
    if (rank > MPSGRAPH_MAX_RANK)
        FAIL(@"gather: result rank too large");
    appendType(outputs, src->dataType, rank, dims);
    return YES;
}

static BOOL encodeGather(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0].type, *idx = &inputs[1].type;
    int32_t axis, batch;
    if (!gatherParts(op, src, idx, [attributes(op)[@"axis"] longLongValue], &axis, &batch, error))
        return NO;
    MPSGraphGatherParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)MPSGraphTypeElementCount(&outputs[0].type);
    p.inner = (uint32_t)product(src->shape, axis + 1, src->rank);
    p.indexCount = (uint32_t)product(idx->shape, batch, idx->rank);
    p.length = (uint32_t)src->shape[axis];
    p.outerPerBatch = (uint32_t)product(src->shape, batch, axis);
    if (p.count == 0)
        return YES;
    MPSGraphValue values[3] = { inputs[0], inputs[1], outputs[0] };
    return dispatch(encoder, MPSGraphMSLGather(MPSGraphGatherAxis, MPSGraphElementSize(src->dataType), idx->dataType),
                    "mpsgraph_gather", values, 3, &p, sizeof(p), p.count, error);
}

// A lookup table of 256 entries indexed by unsigned bytes: gather with the table as the source.
static BOOL inferLUT(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                     MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *table = &inputs[0], *idx = &inputs[1];
    if (idx->dataType != MPSDataTypeInvalid && idx->dataType != MPSDataTypeUInt8)
        FAIL(@"dequantize: lookup table indices must be uint8");
    if (table->rank >= 0 && (table->rank != 1 || (table->shape[0] >= 0 && table->shape[0] != 256)))
        FAIL(@"dequantize: only a one-dimensional lookup table of 256 entries is implemented");
    return inferGather(op, inputs, inputCount, outputs, error);
}

static BOOL inferGatherND(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0], *idx = &inputs[1];
    int32_t batch = (int32_t)[attributes(op)[@"batchDimensions"] integerValue];
    if (idx->dataType != MPSDataTypeInvalid && !isInteger(idx->dataType))
        FAIL(@"gatherND: indices must be integers");
    if (src->rank < 0 || idx->rank < 0 || idx->shape[idx->rank - 1] < 0) {
        appendUnknown(outputs, src->dataType);
        return YES;
    }
    int64_t depth = idx->rank > 0 ? idx->shape[idx->rank - 1] : 0;
    if (idx->rank < 1 || batch < 0 || batch >= idx->rank || depth < 1 || batch + depth > src->rank)
        FAIL(@"gatherND: indices do not fit the source");
    for (int32_t d = 0; d < batch; d++) {
        if (src->shape[d] >= 0 && idx->shape[d] >= 0 && src->shape[d] != idx->shape[d])
            FAIL(@"gatherND: batch dimensions differ");
    }
    int64_t dims[2 * MPSGRAPH_MAX_RANK];
    int32_t rank = 0;
    for (int32_t d = 0; d < idx->rank - 1; d++)
        dims[rank++] = idx->shape[d];
    for (int32_t d = batch + (int32_t)depth; d < src->rank; d++)
        dims[rank++] = src->shape[d];
    if (rank > MPSGRAPH_MAX_RANK)
        FAIL(@"gatherND: result rank too large");
    appendType(outputs, src->dataType, rank, dims);
    return YES;
}

static BOOL encodeGatherND(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                           NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0].type, *idx = &inputs[1].type;
    int32_t batch = (int32_t)[attributes(op)[@"batchDimensions"] integerValue];
    MPSGraphGatherParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)MPSGraphTypeElementCount(&outputs[0].type);
    p.depth = (uint32_t)idx->shape[idx->rank - 1];
    p.inner = (uint32_t)product(src->shape, batch + (int32_t)p.depth, src->rank);
    p.indexCount = (uint32_t)product(idx->shape, batch, idx->rank - 1);
    p.length = (uint32_t)product(src->shape, batch, batch + (int32_t)p.depth);
    for (uint32_t k = 0; k < p.depth; k++)
        p.dims[k] = (uint32_t)src->shape[batch + (int32_t)k];
    if (p.count == 0)
        return YES;
    MPSGraphValue values[3] = { inputs[0], inputs[1], outputs[0] };
    return dispatch(encoder, MPSGraphMSLGather(MPSGraphGatherND, MPSGraphElementSize(src->dataType), idx->dataType),
                    "mpsgraph_gather", values, 3, &p, sizeof(p), p.count, error);
}

static BOOL inferGatherAlongAxis(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                                 MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0], *idx = &inputs[1];
    if (idx->dataType != MPSDataTypeInvalid && !isInteger(idx->dataType))
        FAIL(@"gatherAlongAxis: indices must be integers");
    int64_t axisValue = 0;
    BOOL known;
    if (!scalarValue(op, @"axis", inputs, inputCount, 2, &axisValue, &known, error))
        return NO;
    if (known && src->rank >= 0 && idx->rank >= 0) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axisValue, src->rank, &axis, error))
            return NO;
        if (!sameShape(src, idx, axis))
            FAIL(@"gatherAlongAxis: the shapes must match except along the axis");
    }
    appendType(outputs, src->dataType, idx->rank, idx->shape);
    return YES;
}

static BOOL encodeGatherAlongAxis(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                                  NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                                  NSError **error)
{
    const MPSGraphTypeInfo *src = &inputs[0].type, *idx = &inputs[1].type;
    MPSGraphTypeInfo types[3] = { *src, *idx, inputCount > 2 ? inputs[2].type : *src };
    int64_t axisValue = 0;
    BOOL known;
    int32_t axis;
    if (!scalarValue(op, @"axis", types, inputCount, 2, &axisValue, &known, error))
        return NO;
    if (!known)
        FAIL(@"gatherAlongAxis: the axis must be a constant or fed");
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, src->rank, &axis, error))
        return NO;
    MPSGraphGatherParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)MPSGraphTypeElementCount(&outputs[0].type);
    p.inner = (uint32_t)product(src->shape, axis + 1, src->rank);
    p.indexCount = (uint32_t)idx->shape[axis];
    p.length = (uint32_t)src->shape[axis];
    if (p.count == 0)
        return YES;
    MPSGraphValue values[3] = { inputs[0], inputs[1], outputs[0] };
    return dispatch(encoder, MPSGraphMSLGather(MPSGraphGatherAlongAxis, MPSGraphElementSize(src->dataType), idx->dataType),
                    "mpsgraph_gather", values, 3, &p, sizeof(p), p.count, error);
}

// ---- scatter ----

// The operands are [data,] updates, indices [, axis].
typedef struct ScatterLayout {
    NSUInteger updates;
    NSUInteger indices;
    BOOL hasData;
} ScatterLayout;

static ScatterLayout scatterLayout(MPSGraphOperation *op)
{
    ScatterLayout layout;
    layout.hasData = [attributes(op)[@"data"] boolValue];
    layout.updates = layout.hasData ? 1 : 0;
    layout.indices = layout.updates + 1;
    return layout;
}

// The result's shape: that of the data operand, or the shape attribute.
static BOOL resultShape(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, ScatterLayout layout,
                        int32_t *rank, int64_t *dims, NSError **error)
{
    if (!layout.hasData)
        return attributeShape(op, rank, dims, error);
    *rank = inputs[0].rank;
    for (int32_t d = 0; d < *rank; d++)
        dims[d] = inputs[0].shape[d];
    return YES;
}

static BOOL inferScatter(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    ScatterLayout layout = scatterLayout(op);
    const MPSGraphTypeInfo *up = &inputs[layout.updates], *idx = &inputs[layout.indices];
    if (idx->dataType != MPSDataTypeInvalid && !isInteger(idx->dataType))
        FAIL(@"scatter: indices must be integers");
    if (layout.hasData && inputs[0].dataType != up->dataType)
        FAIL(@"scatter: data and updates must have the same data type");
    NSInteger mode = [attributes(op)[@"mode"] integerValue];
    if (mode < 0 || mode >= MPSGraphScatterModeCount)
        FAIL(@"scatter: unknown mode %ld", (long)mode);
    int32_t rank;
    int64_t dims[MPSGRAPH_MAX_RANK];
    if (!resultShape(op, inputs, layout, &rank, dims, error))
        return NO;
    appendType(outputs, up->dataType, rank, dims);
    return YES;
}

// Initializes the result and leaves in *touched the flags the scatter kernel writes into, when the
// untouched elements have to become 0 afterwards.
static BOOL prepareScatter(MPSGraphEncoder *encoder, const MPSGraphValue *data, const MPSGraphValue *out,
                           unsigned mode, BOOL zeroUntouched, MPSGraphValue *touched, BOOL *mark,
                           NSError **error)
{
    uint32_t count = (uint32_t)MPSGraphTypeElementCount(&out->type);
    BOOL identityIsZero = mode == MPSGraphScatterAdd || mode == MPSGraphScatterSub || mode == MPSGraphScatterSet;
    *mark = zeroUntouched && data == NULL && !identityIsZero;
    if (!scratch(encoder, *mark ? count : 1, touched, error))
        return NO;
    if (*mark)
        memset([touched->buffer contents], 0, count);
    if (data != NULL)
        return MPSGraphEncodeContiguousCopy(encoder, data, out, error);
    if (count == 0)
        return YES;
    return dispatch(encoder, MPSGraphMSLScatterFill(out->type.dataType, mode), "mpsgraph_fill", out, 1,
                    &count, sizeof(count), count, error);
}

static BOOL finishScatter(MPSGraphEncoder *encoder, const MPSGraphValue *out, const MPSGraphValue *touched,
                          NSError **error)
{
    uint32_t count = (uint32_t)MPSGraphTypeElementCount(&out->type);
    MPSGraphValue values[2] = { *out, *touched };
    return dispatch(encoder, MPSGraphMSLScatterUntouched(MPSGraphElementSize(out->type.dataType)),
                    "mpsgraph_untouched", values, 2, &count, sizeof(count), count, error);
}

static BOOL encodeScatterWith(MPSGraphEncoder *encoder, int nd, const MPSGraphValue *inputs, ScatterLayout layout,
                              const MPSGraphValue *out, unsigned mode, BOOL zeroUntouched,
                              const MPSGraphScatterParams *params, NSError **error)
{
    MPSGraphScatterParams p = *params;
    MPSGraphValue touched;
    BOOL mark = NO;
    if (!prepareScatter(encoder, layout.hasData ? &inputs[0] : NULL, out, mode, zeroUntouched, &touched, &mark, error))
        return NO;
    p.mark = mark;
    const MPSGraphValue *up = &inputs[layout.updates], *idx = &inputs[layout.indices];
    if (p.count > 0 && p.updateCount > 0) {
        MPSGraphValue values[4] = { *out, *up, *idx, touched };
        if (!dispatch(encoder, MPSGraphMSLScatter(nd, out->type.dataType, mode, idx->type.dataType),
                      nd ? "mpsgraph_scatter_nd" : "mpsgraph_scatter_axis", values, 4, &p, sizeof(p), p.count, error))
            return NO;
    }
    return mark ? finishScatter(encoder, out, &touched, error) : YES;
}

static BOOL encodeScatterND(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                            NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    ScatterLayout layout = scatterLayout(op);
    const MPSGraphTypeInfo *up = &inputs[layout.updates].type, *idx = &inputs[layout.indices].type;
    const MPSGraphTypeInfo *out = &outputs[0].type;
    int32_t batch = (int32_t)[attributes(op)[@"batchDimensions"] integerValue];
    if (idx->rank < 1 || batch < 0 || batch >= idx->rank || batch > out->rank)
        FAIL(@"scatterND: invalid batch dimensions");
    int64_t depth = idx->shape[idx->rank - 1];
    if (depth < 1 || batch + depth > out->rank)
        FAIL(@"scatterND: indices do not fit the result");
    uint64_t tuples = product(idx->shape, 0, idx->rank - 1);
    uint64_t slice = product(out->shape, batch + (int32_t)depth, out->rank);
    if ((uint64_t)MPSGraphTypeElementCount(up) != tuples * slice)
        FAIL(@"scatterND: updates do not fit the indices and the result");
    for (int32_t d = 0; d < batch; d++) {
        if (idx->shape[d] != out->shape[d])
            FAIL(@"scatterND: batch dimensions differ");
    }
    MPSGraphScatterParams p;
    memset(&p, 0, sizeof(p));
    p.count = p.inner = (uint32_t)slice;
    p.updateCount = (uint32_t)tuples;
    p.tuplesPerBatch = (uint32_t)product(idx->shape, batch, idx->rank - 1);
    p.regionCount = (uint32_t)product(out->shape, batch, batch + (int32_t)depth);
    p.depth = (uint32_t)depth;
    for (uint32_t k = 0; k < p.depth; k++)
        p.dims[k] = (uint32_t)out->shape[batch + (int32_t)k];
    unsigned mode = (unsigned)[attributes(op)[@"mode"] integerValue];
    return encodeScatterWith(encoder, 1, inputs, layout, &outputs[0], mode, YES, &p, error);
}

// Scatter along an axis. With perElement (the alongAxis forms) the indices have the shape of the
// updates; otherwise they are a list of positions for the slices of the updates.
static BOOL encodeScatterAxis(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                              NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                              NSError **error)
{
    ScatterLayout layout = scatterLayout(op);
    BOOL perElement = [attributes(op)[@"perElement"] boolValue];
    const MPSGraphTypeInfo *up = &inputs[layout.updates].type, *idx = &inputs[layout.indices].type;
    const MPSGraphTypeInfo *out = &outputs[0].type;
    MPSGraphTypeInfo types[4];
    for (NSUInteger i = 0; i < inputCount && i < 4; i++)
        types[i] = inputs[i].type;
    int64_t axisValue = 0;
    BOOL known;
    int32_t axis;
    if (!scalarValue(op, @"axis", types, inputCount, layout.indices + 1, &axisValue, &known, error))
        return NO;
    if (!known)
        FAIL(@"scatter: the axis must be a constant or fed");
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, out->rank, &axis, error))
        return NO;
    if (up->rank != out->rank || !sameShape(up, out, axis))
        FAIL(@"scatter: the updates must match the result except along the axis");
    if (perElement ? !sameShape(idx, up, -1) : (idx->rank != 1 || idx->shape[0] != up->shape[axis]))
        FAIL(@"scatter: the indices do not fit the updates");
    MPSGraphScatterParams p;
    memset(&p, 0, sizeof(p));
    p.inner = (uint32_t)product(out->shape, axis + 1, out->rank);
    p.count = (uint32_t)(product(out->shape, 0, axis) * p.inner);
    p.updateCount = (uint32_t)up->shape[axis];
    p.length = (uint32_t)out->shape[axis];
    p.perElement = perElement;
    unsigned mode = (unsigned)[attributes(op)[@"mode"] integerValue];
    // alongAxis without data starts from the mode's identity; scatter leaves unset slices 0
    return encodeScatterWith(encoder, 0, inputs, layout, &outputs[0], mode, !perElement, &p, error);
}

// ---- sort, argSort, topK ----

// Sorts every line along the axis of values: *order gets, for each line position, the position in
// the line of the element that belongs there.
static BOOL encodeSortOrder(MPSGraphEncoder *encoder, const MPSGraphValue *values, int32_t axis, BOOL descending,
                            MPSGraphValue *order, NSError **error)
{
    const MPSGraphTypeInfo *type = &values->type;
    uint64_t count = (uint64_t)MPSGraphTypeElementCount(type);
    MPSGraphSortParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)count;
    p.length = (uint32_t)type->shape[axis];
    p.inner = (uint32_t)product(type->shape, axis + 1, type->rank);
    p.descending = descending;
    MPSGraphValue from, to;
    if (!scratch(encoder, (NSUInteger)count * 4, &from, error) || !scratch(encoder, (NSUInteger)count * 4, &to, error))
        return NO;
    uint32_t width = 0;
    for (;;) {
        p.width = width;
        MPSGraphValue bound[3] = { *values, from, to };
        if (count > 0 && !dispatch(encoder, MPSGraphMSLSort(type->dataType), "mpsgraph_sort", bound, 3, &p, sizeof(p),
                                   count, error))
            return NO;
        MPSGraphValue swap = from;
        from = to;
        to = swap;
        width = width == 0 ? 1 : width * 2;
        if (width >= p.length)
            break;
    }
    *order = from;
    return YES;
}

// Takes the first outLength elements of each sorted line, or their positions (int32).
static BOOL encodeSortTake(MPSGraphEncoder *encoder, const MPSGraphValue *values, const MPSGraphValue *order,
                           int32_t axis, BOOL indices, const MPSGraphValue *out, NSError **error)
{
    const MPSGraphTypeInfo *type = &values->type;
    MPSGraphSortParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)MPSGraphTypeElementCount(&out->type);
    p.length = (uint32_t)type->shape[axis];
    p.inner = (uint32_t)product(type->shape, axis + 1, type->rank);
    p.outLength = (uint32_t)out->type.shape[axis];
    p.indices = indices;
    if (p.count == 0)
        return YES;
    MPSGraphValue bound[3] = { *values, *order, *out };
    return dispatch(encoder, MPSGraphMSLSortTake(MPSGraphElementSize(type->dataType)), "mpsgraph_sort_take", bound, 3,
                    &p, sizeof(p), p.count, error);
}

static BOOL inferSort(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    BOOL indices = [attributes(op)[@"indices"] boolValue];
    int64_t axisValue = 0;
    BOOL known;
    if (!scalarValue(op, @"axis", inputs, inputCount, 1, &axisValue, &known, error))
        return NO;
    if (known && in->rank >= 0) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axisValue, in->rank, &axis, error))
            return NO;
    }
    appendType(outputs, indices ? MPSDataTypeInt32 : in->dataType, in->rank, in->shape);
    return YES;
}

static BOOL encodeSort(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphTypeInfo types[2] = { inputs[0].type, inputCount > 1 ? inputs[1].type : inputs[0].type };
    int64_t axisValue = 0;
    BOOL known;
    int32_t axis;
    if (!scalarValue(op, @"axis", types, inputCount, 1, &axisValue, &known, error))
        return NO;
    if (!known)
        FAIL(@"sort: the axis must be a constant or fed");
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, inputs[0].type.rank, &axis, error))
        return NO;
    MPSGraphValue order;
    if (!encodeSortOrder(encoder, &inputs[0], axis, [attributes(op)[@"descending"] boolValue], &order, error))
        return NO;
    return encodeSortTake(encoder, &inputs[0], &order, axis, [attributes(op)[@"indices"] boolValue], &outputs[0], error);
}

// The axis (default the last) and k of a topK operation whose source is inputs[0]; axisIndex and
// kIndex are the operands holding them when the attributes do not.
static BOOL topKParameters(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           const MPSGraphTypeInfo *source, NSUInteger axisIndex, NSUInteger kIndex,
                           int32_t *axis, int64_t *k, BOOL *known, NSError **error)
{
    int64_t axisValue = -1;
    BOOL axisKnown = YES, kKnown = YES;
    if ([attributes(op)[@"axisTensor"] boolValue] &&
        !scalarValue(op, @"axis", inputs, inputCount, axisIndex, &axisValue, &axisKnown, error))
        return NO;
    if (attributes(op)[@"axis"] != nil)
        axisValue = [attributes(op)[@"axis"] longLongValue];
    if (!scalarValue(op, @"k", inputs, inputCount, kIndex, k, &kKnown, error))
        return NO;
    *known = axisKnown && kKnown && source->rank >= 0;
    if (!*known)
        return YES;
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, source->rank, axis, error))
        return NO;
    if (*k < 0 || (source->shape[*axis] >= 0 && *k > source->shape[*axis]))
        FAIL(@"topK: k = %lld does not fit a dimension of %lld", (long long)*k, (long long)source->shape[*axis]);
    return YES;
}

// Operands: source [, axis] [, k].
static BOOL inferTopK(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    BOOL axisTensor = [attributes(op)[@"axisTensor"] boolValue];
    int32_t axis = 0;
    int64_t k = 0;
    BOOL known;
    if (!topKParameters(op, inputs, inputCount, &inputs[0], 1, axisTensor ? 2 : 1, &axis, &k, &known, error))
        return NO;
    if (!known) {
        appendUnknown(outputs, inputs[0].dataType);
        appendUnknown(outputs, MPSDataTypeInt32);
        return YES;
    }
    MPSGraphTypeInfo type = inputs[0];
    type.shape[axis] = k;
    appendType(outputs, type.dataType, type.rank, type.shape);
    appendType(outputs, MPSDataTypeInt32, type.rank, type.shape);
    return YES;
}

static BOOL encodeTopK(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    BOOL axisTensor = [attributes(op)[@"axisTensor"] boolValue];
    MPSGraphTypeInfo types[3];
    for (NSUInteger i = 0; i < inputCount && i < 3; i++)
        types[i] = inputs[i].type;
    int32_t axis = 0;
    int64_t k = 0;
    BOOL known;
    if (!topKParameters(op, types, inputCount, &types[0], 1, axisTensor ? 2 : 1, &axis, &k, &known, error))
        return NO;
    if (!known)
        FAIL(@"topK: k and the axis must be constants or fed");
    MPSGraphValue order;
    if (!encodeSortOrder(encoder, &inputs[0], axis, ![attributes(op)[@"bottom"] boolValue], &order, error))
        return NO;
    return encodeSortTake(encoder, &inputs[0], &order, axis, NO, &outputs[0], error) &&
           encodeSortTake(encoder, &inputs[0], &order, axis, YES, &outputs[1], error);
}

// Operands: gradient, source [, axis] [, k].
static BOOL inferTopKGradient(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                              MPSGraphTypeList *outputs, NSError **error)
{
    BOOL axisTensor = [attributes(op)[@"axisTensor"] boolValue];
    int32_t axis = 0;
    int64_t k = 0;
    BOOL known;
    if (!topKParameters(op, inputs, inputCount, &inputs[1], 2, axisTensor ? 3 : 2, &axis, &k, &known, error))
        return NO;
    appendType(outputs, inputs[0].dataType, inputs[1].rank, inputs[1].shape);
    return YES;
}

static BOOL encodeTopKGradient(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                               NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                               NSError **error)
{
    BOOL axisTensor = [attributes(op)[@"axisTensor"] boolValue];
    MPSGraphTypeInfo types[4];
    for (NSUInteger i = 0; i < inputCount && i < 4; i++)
        types[i] = inputs[i].type;
    int32_t axis = 0;
    int64_t k = 0;
    BOOL known;
    if (!topKParameters(op, types, inputCount, &types[1], 2, axisTensor ? 3 : 2, &axis, &k, &known, error))
        return NO;
    if (!known)
        FAIL(@"topK gradient: k and the axis must be constants or fed");
    MPSGraphTypeInfo expected = types[1];
    expected.shape[axis] = k;
    if (!sameShape(&types[0], &expected, -1))
        FAIL(@"topK gradient: the gradient must have the shape of the top k values");
    MPSGraphValue order;
    if (!encodeSortOrder(encoder, &inputs[1], axis, ![attributes(op)[@"bottom"] boolValue], &order, error))
        return NO;
    MPSGraphSortParams p;
    memset(&p, 0, sizeof(p));
    p.inner = (uint32_t)product(types[1].shape, axis + 1, types[1].rank);
    p.length = (uint32_t)types[1].shape[axis];
    p.count = (uint32_t)(product(types[1].shape, 0, axis) * p.inner);
    p.outLength = (uint32_t)k;
    if (p.count == 0 || p.length == 0)
        return YES;
    MPSGraphValue bound[3] = { inputs[0], order, outputs[0] };
    return dispatch(encoder, MPSGraphMSLTopKGradient(MPSGraphElementSize(outputs[0].type.dataType)),
                    "mpsgraph_topk_gradient", bound, 3, &p, sizeof(p), p.count, error);
}

// ---- nonZero ----

static BOOL isNonZero(const uint8_t *element, MPSDataType type)
{
    switch (type) {
        case MPSDataTypeFloat32: { float v; memcpy(&v, element, 4); return v != 0.0f; }
        case MPSDataTypeFloat16:
        case MPSDataTypeBFloat16: { uint16_t v; memcpy(&v, element, 2); return (v & 0x7fff) != 0; }
        default:
            for (size_t i = 0; i < MPSGraphElementSize(type); i++) {
                if (element[i] != 0)
                    return YES;
            }
            return NO;
    }
}

static BOOL inferNonZero(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    int64_t dims[2] = { -1, in->rank };
    int64_t count = MPSGraphTypeElementCount(in);
    if (in->hostData != NULL && count >= 0) {
        size_t size = MPSGraphElementSize(in->dataType);
        dims[0] = 0;
        for (int64_t i = 0; i < count; i++)
            dims[0] += isNonZero((const uint8_t *)in->hostData + i * size, in->dataType);
    }
    appendType(outputs, MPSDataTypeInt32, 2, dims);
    return YES;
}

static BOOL encodeNonZero(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type;
    int64_t count = MPSGraphTypeElementCount(in);
    size_t size = MPSGraphElementSize(in->dataType);
    if (in->hostData == NULL)
        FAIL(@"nonZero: the operand must be a constant or fed");
    int32_t *out = (int32_t *)((uint8_t *)[outputs[0].buffer contents] + outputs[0].offset);
    for (int64_t i = 0; i < count; i++) {
        if (!isNonZero((const uint8_t *)in->hostData + i * size, in->dataType))
            continue;
        int64_t rest = i;
        for (int32_t d = in->rank; d > 0; d--) {
            out[d - 1] = (int32_t)(rest % in->shape[d - 1]);
            rest /= in->shape[d - 1];
        }
        out += in->rank;
    }
    return YES;
}

// ---- oneHot ----

static BOOL oneHotAxis(MPSGraphOperation *op, int32_t rank, int32_t *axis, NSError **error)
{
    return MPSGraphNormalizeAxis([attributes(op)[@"axis"] integerValue], rank + 1, axis, error);
}

// Operands: indices, on value, off value.
static BOOL inferOneHot(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *idx = &inputs[0];
    MPSDataType dataType = inputs[1].dataType;
    if (idx->dataType != MPSDataTypeInvalid && !isInteger(idx->dataType))
        FAIL(@"oneHot: indices must be integers");
    if (idx->rank < 0) {
        appendUnknown(outputs, dataType);
        return YES;
    }
    int32_t axis;
    if (idx->rank >= MPSGRAPH_MAX_RANK)
        FAIL(@"oneHot: rank too large");
    if (!oneHotAxis(op, idx->rank, &axis, error))
        return NO;
    int64_t dims[MPSGRAPH_MAX_RANK];
    for (int32_t d = 0; d < axis; d++)
        dims[d] = idx->shape[d];
    dims[axis] = [attributes(op)[@"depth"] longLongValue];
    for (int32_t d = axis; d < idx->rank; d++)
        dims[d + 1] = idx->shape[d];
    appendType(outputs, dataType, idx->rank + 1, dims);
    return YES;
}

static BOOL encodeOneHot(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *idx = &inputs[0].type;
    int32_t axis;
    if (!oneHotAxis(op, idx->rank, &axis, error))
        return NO;
    MPSGraphOneHotParams p;
    p.count = (uint32_t)MPSGraphTypeElementCount(&outputs[0].type);
    p.depth = (uint32_t)outputs[0].type.shape[axis];
    p.inner = (uint32_t)product(idx->shape, axis, idx->rank);
    if (p.count == 0)
        return YES;
    MPSGraphValue bound[4] = { inputs[0], inputs[1], inputs[2], outputs[0] };
    return dispatch(encoder, MPSGraphMSLOneHot(MPSGraphElementSize(outputs[0].type.dataType), idx->dataType),
                    "mpsgraph_onehot", bound, 4, &p, sizeof(p), p.count, error);
}

// ---- bandPart ----

// Operands: input, numLower, numUpper.
static BOOL inferBand(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (in->rank >= 0 && in->rank < 2)
        FAIL(@"bandPart: the input must have at least two dimensions");
    for (int i = 1; i <= 2; i++) {
        if (inputs[i].dataType != MPSDataTypeInt32 && inputs[i].dataType != MPSDataTypeInt64)
            FAIL(@"bandPart: the bounds must be int32 or int64");
    }
    if (inputs[1].dataType != inputs[2].dataType)
        FAIL(@"bandPart: the bounds must have the same data type");
    appendType(outputs, in->dataType, in->rank, in->shape);
    return YES;
}

static BOOL encodeBand(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type;
    MPSGraphBandParams p;
    p.count = (uint32_t)MPSGraphTypeElementCount(in);
    p.rows = (uint32_t)in->shape[in->rank - 2];
    p.columns = (uint32_t)in->shape[in->rank - 1];
    if (p.count == 0)
        return YES;
    MPSGraphValue bound[4] = { inputs[0], inputs[1], inputs[2], outputs[0] };
    return dispatch(encoder, MPSGraphMSLBand(MPSGraphElementSize(in->dataType), inputs[1].type.dataType),
                    "mpsgraph_band", bound, 4, &p, sizeof(p), p.count, error);
}

// ---- cumulative ----

// Operands: input [, axis]. The kernel data is the MPSGraphCumulative* operation.
static BOOL inferCumulative(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                            MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (MPSGraphTypeClassOf(in->dataType) == MPSGraphTypeClassBool)
        FAIL(@"cumulative operations need a numeric operand");
    int64_t axisValue = 0;
    BOOL known;
    if (!scalarValue(op, @"axis", inputs, inputCount, 1, &axisValue, &known, error))
        return NO;
    if (known && in->rank >= 0) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axisValue, in->rank, &axis, error))
            return NO;
    }
    appendType(outputs, in->dataType, in->rank, in->shape);
    return YES;
}

static BOOL encodeCumulative(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                             NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                             NSError **error)
{
    unsigned which = (unsigned)(uintptr_t)MPSGraphOperationKernel(op)->data;
    const MPSGraphTypeInfo *in = &inputs[0].type;
    MPSGraphTypeInfo types[2] = { *in, inputCount > 1 ? inputs[1].type : *in };
    int64_t axisValue = 0;
    BOOL known;
    int32_t axis;
    if (!scalarValue(op, @"axis", types, inputCount, 1, &axisValue, &known, error))
        return NO;
    if (!known)
        FAIL(@"cumulative: the axis must be a constant or fed");
    if (!MPSGraphNormalizeAxis((NSInteger)axisValue, in->rank, &axis, error))
        return NO;
    MPSGraphCumulativeParams p;
    memset(&p, 0, sizeof(p));
    p.inner = (uint32_t)product(in->shape, axis + 1, in->rank);
    p.length = (uint32_t)in->shape[axis];
    p.count = (uint32_t)(product(in->shape, 0, axis) * p.inner);
    p.exclusive = [attributes(op)[@"exclusive"] boolValue];
    p.reverse = [attributes(op)[@"reverse"] boolValue];
    if (p.count == 0 || p.length == 0)
        return YES;
    MPSGraphValue bound[2] = { inputs[0], outputs[0] };
    return dispatch(encoder, MPSGraphMSLCumulative(which, in->dataType), "mpsgraph_cumulative", bound, 2, &p,
                    sizeof(p), p.count, error);
}

// ---- matrix inverse ----

static BOOL inferInverse(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (MPSGraphTypeClassOf(in->dataType) != MPSGraphTypeClassFloat)
        FAIL(@"inverse needs a floating-point operand");
    if (in->rank >= 0 && (in->rank < 2 || (in->shape[in->rank - 1] >= 0 && in->shape[in->rank - 2] >= 0 &&
                                           in->shape[in->rank - 1] != in->shape[in->rank - 2])))
        FAIL(@"inverse needs square matrices");
    appendType(outputs, in->dataType, in->rank, in->shape);
    return YES;
}

static BOOL encodeInverse(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type;
    MPSGraphInverseParams p;
    p.n = (uint32_t)in->shape[in->rank - 1];
    p.count = (uint32_t)product(in->shape, 0, in->rank - 2);
    if (p.count == 0 || p.n == 0)
        return YES;
    MPSGraphValue augmented;
    if (!scratch(encoder, (NSUInteger)p.count * p.n * p.n * 2 * sizeof(float), &augmented, error))
        return NO;
    MPSGraphValue bound[3] = { inputs[0], outputs[0], augmented };
    return dispatch(encoder, MPSGraphMSLInverse(in->dataType), "mpsgraph_inverse", bound, 3, &p, sizeof(p),
                    p.count, error);
}

#define CUMULATIVE(name, op) { name, 0, inferCumulative, encodeCumulative, NULL, (const void *)(uintptr_t)(op) }

static const MPSGraphKernel kIndexKernels[] = {
    { "gather", 0, inferGather, encodeGather, NULL, NULL },
    { "gatherND", 0, inferGatherND, encodeGatherND, NULL, NULL },
    { "gatherAlongAxis", 0, inferGatherAlongAxis, encodeGatherAlongAxis, NULL, NULL },
    { "dequantizeLUT", 0, inferLUT, encodeGather, NULL, NULL },
    { "scatterND", 0, inferScatter, encodeScatterND, NULL, NULL },
    { "scatterAxis", 0, inferScatter, encodeScatterAxis, NULL, NULL },
    { "sort", 0, inferSort, encodeSort, NULL, NULL },
    { "topK", 0, inferTopK, encodeTopK, NULL, NULL },
    { "topKGradient", 0, inferTopKGradient, encodeTopKGradient, NULL, NULL },
    { "nonZero", MPSGraphKernelHostOutputs, inferNonZero, encodeNonZero, NULL, NULL },
    { "oneHot", 0, inferOneHot, encodeOneHot, NULL, NULL },
    { "bandPart", 0, inferBand, encodeBand, NULL, NULL },
    CUMULATIVE("cumulativeSum", MPSGraphCumulativeSum),
    CUMULATIVE("cumulativeProduct", MPSGraphCumulativeProduct),
    CUMULATIVE("cumulativeMinimum", MPSGraphCumulativeMin),
    CUMULATIVE("cumulativeMaximum", MPSGraphCumulativeMax),
    { "inverse", 0, inferInverse, encodeInverse, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kIndexKernels)

@implementation MPSGraph (GatherOps)

- (MPSGraphTensor *)gatherNDWithUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor batchDimensions:(NSUInteger)batchDimensions name:(NSString *)name
{
    return [self _tensorWithKernel:"gatherND" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"batchDimensions": @(batchDimensions) } name:name];
}

- (MPSGraphTensor *)gatherWithUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor axis:(NSUInteger)axis batchDimensions:(NSUInteger)batchDimensions name:(NSString *)name
{
    return [self _tensorWithKernel:"gather" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"axis": @(axis), @"batchDimensions": @(batchDimensions) } name:name];
}

- (MPSGraphTensor *)gatherAlongAxis:(NSInteger)axis withUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"gatherAlongAxis" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"axis": @(axis) } name:name];
}

- (MPSGraphTensor *)gatherAlongAxisTensor:(MPSGraphTensor *)axisTensor withUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"gatherAlongAxis" inputs:@[ updatesTensor, indicesTensor, axisTensor ] attributes:nil name:name];
}

@end

@implementation MPSGraph (ScatterNDOps)

- (MPSGraphTensor *)scatterNDWithUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor shape:(MPSShape *)shape batchDimensions:(NSUInteger)batchDimensions name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterND" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"shape": shape, @"batchDimensions": @(batchDimensions), @"mode": @(MPSGraphScatterModeAdd) } name:name];
}

- (MPSGraphTensor *)scatterNDWithUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor shape:(MPSShape *)shape batchDimensions:(NSUInteger)batchDimensions mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterND" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"shape": shape, @"batchDimensions": @(batchDimensions), @"mode": @(mode) } name:name];
}

- (MPSGraphTensor *)scatterNDWithDataTensor:(MPSGraphTensor *)dataTensor updatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor batchDimensions:(NSUInteger)batchDimensions mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterND" inputs:@[ dataTensor, updatesTensor, indicesTensor ] attributes:@{ @"data": @YES, @"batchDimensions": @(batchDimensions), @"mode": @(mode) } name:name];
}

- (MPSGraphTensor *)scatterWithUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor shape:(MPSShape *)shape axis:(NSInteger)axis mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"shape": shape, @"axis": @(axis), @"mode": @(mode) } name:name];
}

- (MPSGraphTensor *)scatterWithDataTensor:(MPSGraphTensor *)dataTensor updatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor axis:(NSInteger)axis mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ dataTensor, updatesTensor, indicesTensor ] attributes:@{ @"data": @YES, @"axis": @(axis), @"mode": @(mode) } name:name];
}

- (MPSGraphTensor *)scatterAlongAxis:(NSInteger)axis withUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor shape:(MPSShape *)shape mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ updatesTensor, indicesTensor ] attributes:@{ @"shape": shape, @"axis": @(axis), @"mode": @(mode), @"perElement": @YES } name:name];
}

- (MPSGraphTensor *)scatterAlongAxisTensor:(MPSGraphTensor *)axisTensor withUpdatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor shape:(MPSShape *)shape mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ updatesTensor, indicesTensor, axisTensor ] attributes:@{ @"shape": shape, @"mode": @(mode), @"perElement": @YES } name:name];
}

- (MPSGraphTensor *)scatterAlongAxis:(NSInteger)axis withDataTensor:(MPSGraphTensor *)dataTensor updatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ dataTensor, updatesTensor, indicesTensor ] attributes:@{ @"data": @YES, @"axis": @(axis), @"mode": @(mode), @"perElement": @YES } name:name];
}

- (MPSGraphTensor *)scatterAlongAxisTensor:(MPSGraphTensor *)axisTensor withDataTensor:(MPSGraphTensor *)dataTensor updatesTensor:(MPSGraphTensor *)updatesTensor indicesTensor:(MPSGraphTensor *)indicesTensor mode:(MPSGraphScatterMode)mode name:(NSString *)name
{
    return [self _tensorWithKernel:"scatterAxis" inputs:@[ dataTensor, updatesTensor, indicesTensor, axisTensor ] attributes:@{ @"data": @YES, @"mode": @(mode), @"perElement": @YES } name:name];
}

@end

@implementation MPSGraph (SortOps)

- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis descending:(BOOL)descending name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"descending": @(descending), @"indices": @NO } name:name];
}

- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor descending:(BOOL)descending name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor, axisTensor ] attributes:@{ @"descending": @(descending), @"indices": @NO } name:name];
}

- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"descending": @NO, @"indices": @NO } name:name];
}

- (MPSGraphTensor *)sortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor, axisTensor ] attributes:@{ @"descending": @NO, @"indices": @NO } name:name];
}

- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis descending:(BOOL)descending name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"descending": @(descending), @"indices": @YES } name:name];
}

- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor descending:(BOOL)descending name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor, axisTensor ] attributes:@{ @"descending": @(descending), @"indices": @YES } name:name];
}

- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"descending": @NO, @"indices": @YES } name:name];
}

- (MPSGraphTensor *)argSortWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"sort" inputs:@[ tensor, axisTensor ] attributes:@{ @"descending": @NO, @"indices": @YES } name:name];
}

@end

@implementation MPSGraph (TopKOps)

- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source k:(NSUInteger)k name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source ] attributes:@{ @"k": @(k) } name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source, kTensor ] attributes:nil name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source ] attributes:@{ @"axis": @(axis), @"k": @(k), @"bottom": @NO } name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)topKWithSourceTensor:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source, axisTensor, kTensor ] attributes:@{ @"axisTensor": @YES, @"bottom": @NO } name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)bottomKWithSourceTensor:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source ] attributes:@{ @"axis": @(axis), @"k": @(k), @"bottom": @YES } name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)bottomKWithSourceTensor:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _addOperationWithKernel:"topK" inputs:@[ source, axisTensor, kTensor ] attributes:@{ @"axisTensor": @YES, @"bottom": @YES } name:name].outputTensors;
}

- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source k:(NSUInteger)k name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source ] attributes:@{ @"k": @(k) } name:name];
}

- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source, kTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source ] attributes:@{ @"axis": @(axis), @"k": @(k), @"bottom": @NO } name:name];
}

- (MPSGraphTensor *)topKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source, axisTensor, kTensor ] attributes:@{ @"axisTensor": @YES, @"bottom": @NO } name:name];
}

- (MPSGraphTensor *)bottomKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axis:(NSInteger)axis k:(NSUInteger)k name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source ] attributes:@{ @"axis": @(axis), @"k": @(k), @"bottom": @YES } name:name];
}

- (MPSGraphTensor *)bottomKWithGradientTensor:(MPSGraphTensor *)gradient source:(MPSGraphTensor *)source axisTensor:(MPSGraphTensor *)axisTensor kTensor:(MPSGraphTensor *)kTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"topKGradient" inputs:@[ gradient, source, axisTensor, kTensor ] attributes:@{ @"axisTensor": @YES, @"bottom": @YES } name:name];
}

@end

@implementation MPSGraph (NonZeroOps)

- (MPSGraphTensor *)nonZeroIndicesOfTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    return [self _tensorWithKernel:"nonZero" inputs:@[ tensor ] attributes:nil name:name];
}

@end

@implementation MPSGraph (OneHotOps)

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth axis:(NSUInteger)axis dataType:(MPSDataType)dataType onValue:(double)onValue offValue:(double)offValue name:(NSString *)name
{
    MPSGraphTensor *on = [self constantWithScalar:onValue dataType:dataType];
    MPSGraphTensor *off = [self constantWithScalar:offValue dataType:dataType];
    // NSUInteger has no negative values; callers pass -1 for the last axis
    return [self _tensorWithKernel:"oneHot" inputs:@[ indicesTensor, on, off ] attributes:@{ @"depth": @(depth), @"axis": @((NSInteger)axis) } name:name];
}

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth dataType:(MPSDataType)dataType onValue:(double)onValue offValue:(double)offValue name:(NSString *)name
{
    return [self oneHotWithIndicesTensor:indicesTensor depth:depth axis:(NSUInteger)-1 dataType:dataType onValue:onValue offValue:offValue name:name];
}

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth axis:(NSUInteger)axis dataType:(MPSDataType)dataType name:(NSString *)name
{
    return [self oneHotWithIndicesTensor:indicesTensor depth:depth axis:axis dataType:dataType onValue:1.0 offValue:0.0 name:name];
}

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth axis:(NSUInteger)axis name:(NSString *)name
{
    return [self oneHotWithIndicesTensor:indicesTensor depth:depth axis:axis dataType:MPSDataTypeFloat32 onValue:1.0 offValue:0.0 name:name];
}

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth dataType:(MPSDataType)dataType name:(NSString *)name
{
    return [self oneHotWithIndicesTensor:indicesTensor depth:depth axis:(NSUInteger)-1 dataType:dataType onValue:1.0 offValue:0.0 name:name];
}

- (MPSGraphTensor *)oneHotWithIndicesTensor:(MPSGraphTensor *)indicesTensor depth:(NSUInteger)depth name:(NSString *)name
{
    return [self oneHotWithIndicesTensor:indicesTensor depth:depth axis:(NSUInteger)-1 dataType:MPSDataTypeFloat32 onValue:1.0 offValue:0.0 name:name];
}

@end

@implementation MPSGraph (CumulativeOps)

- (MPSGraphTensor *)cumulativeSumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeSum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeSumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeSum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis) } name:name];
}

- (MPSGraphTensor *)cumulativeSumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeSum" inputs:@[ tensor, axisTensor ] attributes:@{ @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeSumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeSum" inputs:@[ tensor, axisTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)cumulativeProductWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeProduct" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeProductWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeProduct" inputs:@[ tensor ] attributes:@{ @"axis": @(axis) } name:name];
}

- (MPSGraphTensor *)cumulativeProductWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeProduct" inputs:@[ tensor, axisTensor ] attributes:@{ @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeProductWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeProduct" inputs:@[ tensor, axisTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)cumulativeMinimumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMinimum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeMinimumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMinimum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis) } name:name];
}

- (MPSGraphTensor *)cumulativeMinimumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMinimum" inputs:@[ tensor, axisTensor ] attributes:@{ @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeMinimumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMinimum" inputs:@[ tensor, axisTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)cumulativeMaximumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMaximum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis), @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeMaximumWithTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMaximum" inputs:@[ tensor ] attributes:@{ @"axis": @(axis) } name:name];
}

- (MPSGraphTensor *)cumulativeMaximumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor exclusive:(BOOL)exclusive reverse:(BOOL)reverse name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMaximum" inputs:@[ tensor, axisTensor ] attributes:@{ @"exclusive": @(exclusive), @"reverse": @(reverse) } name:name];
}

- (MPSGraphTensor *)cumulativeMaximumWithTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"cumulativeMaximum" inputs:@[ tensor, axisTensor ] attributes:nil name:name];
}

@end

@implementation MPSGraph (LinearAlgebraOps)

- (MPSGraphTensor *)bandPartWithTensor:(MPSGraphTensor *)inputTensor numLower:(NSInteger)numLower numUpper:(NSInteger)numUpper name:(NSString *)name
{
    MPSGraphTensor *lower = [self constantWithScalar:(double)numLower dataType:MPSDataTypeInt32];
    MPSGraphTensor *upper = [self constantWithScalar:(double)numUpper dataType:MPSDataTypeInt32];
    return [self bandPartWithTensor:inputTensor numLowerTensor:lower numUpperTensor:upper name:name];
}

- (MPSGraphTensor *)bandPartWithTensor:(MPSGraphTensor *)inputTensor numLowerTensor:(MPSGraphTensor *)numLowerTensor numUpperTensor:(MPSGraphTensor *)numUpperTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"bandPart" inputs:@[ inputTensor, numLowerTensor, numUpperTensor ] attributes:nil name:name];
}

@end

@implementation MPSGraph (MatrixInverseOps)

- (MPSGraphTensor *)inverseOfTensor:(MPSGraphTensor *)inputTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"inverse" inputs:@[ inputTensor ] attributes:nil name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
