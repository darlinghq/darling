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

// MPSGraphTensorShapeOps. Operations that only change how the same elements are seen (reshape,
// squeeze, expandDims, flatten2D, reinterpretCast) share their input's storage; the others move
// elements with the strided copy kernel (transpose, slice, concat, stack, split, tile, broadcast,
// reverse, cast) or write them on the CPU (shapeOf of a tensor whose shape is only known when the
// graph runs). Variants taking the shape, axes or sizes as a tensor need its values before the run:
// a constant or a fed tensor.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphTensorShapeOps.h>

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

static NSArray<NSNumber *> *attributeArray(MPSGraphOperation *op, NSString *key)
{
    return MPSGraphOperationAttributes(op)[key];
}

static NSInteger attributeInteger(MPSGraphOperation *op, NSString *key)
{
    return [MPSGraphOperationAttributes(op)[key] integerValue];
}

// Integers given either as the attribute key or, when absent, as the values of operand index
// (which must be known before the run). *known is NO when they are not known yet (building).
static BOOL integerList(MPSGraphOperation *op, NSString *key, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        NSUInteger index, int64_t *values, NSUInteger *count, BOOL *known, NSError **error)
{
    NSArray<NSNumber *> *list = attributeArray(op, key);
    *known = YES;
    if (list != nil) {
        if (list.count > MPSGRAPH_MAX_RANK)
            return fail(error, MPSGraphMakeError(@"too many values for %@", key));
        for (NSUInteger i = 0; i < list.count; i++)
            values[i] = list[i].longLongValue;
        *count = list.count;
        return YES;
    }
    if (index >= inputCount)
        return fail(error, MPSGraphMakeError(@"missing %@", key));
    if (inputs[index].hostData == NULL) {
        *known = NO;
        return YES;
    }
    return MPSGraphReadHostIntegers(&inputs[index], values, MPSGRAPH_MAX_RANK, count, error);
}

static void appendUnknown(MPSGraphTypeList *outputs, MPSDataType dataType)
{
    MPSGraphTypeInfo type = MPSGraphTypeMake(dataType, -1, NULL);
    MPSGraphTypeListAppend(outputs, &type);
}

static MPSGraphTypeInfo plainType(const MPSGraphTypeInfo *type)
{
    MPSGraphTypeInfo copy = *type;
    copy.hostData = NULL;
    return copy;
}

// Copies the elements of src seen with shape/srcStrides/srcMod from srcOffset into dst at
// dstOffset with dstStrides (all in elements), converting the element type.
static BOOL copyRegion(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst, int32_t rank,
                       const int64_t *shape, const int64_t *srcStrides, const int64_t *srcMod, int64_t srcOffset,
                       const int64_t *dstStrides, int64_t dstOffset, NSError **error)
{
    MPSGraphCopyParams params;
    memset(&params, 0, sizeof(params));
    uint64_t count = 1;
    for (int32_t d = 0; d < rank; d++) {
        if (shape[d] < 0 || shape[d] > INT32_MAX || srcStrides[d] < INT32_MIN || srcStrides[d] > INT32_MAX ||
            dstStrides[d] < INT32_MIN || dstStrides[d] > INT32_MAX)
            return fail(error, MPSGraphMakeError(@"tensor too large to copy"));
        params.shape[d] = (uint32_t)shape[d];
        params.srcStride[d] = (int32_t)srcStrides[d];
        params.srcMod[d] = srcMod != NULL ? (uint32_t)srcMod[d] : 0;
        params.dstStride[d] = (int32_t)dstStrides[d];
        count *= (uint64_t)shape[d];
    }
    if (count > INT32_MAX || srcOffset < 0 || srcOffset > INT32_MAX || dstOffset < 0 || dstOffset > INT32_MAX)
        return fail(error, MPSGraphMakeError(@"tensor too large to copy"));
    params.count = (uint32_t)count;
    params.rank = (uint32_t)rank;
    params.srcOffset = (int32_t)srcOffset;
    params.dstOffset = (int32_t)dstOffset;
    return MPSGraphEncodeStridedCopy(encoder, src, dst, &params, error);
}

// ---- reshape, squeeze, expandDims, flatten2D, reinterpretCast: same storage ----

static BOOL inferReshape(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    int64_t dims[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known;
    if (!integerList(op, @"shape", inputs, inputCount, 1, dims, &count, &known, error))
        return NO;
    if (!known) {
        appendUnknown(outputs, inputs[0].dataType);
        return YES;
    }
    int64_t total = MPSGraphTypeElementCount(&inputs[0]);
    int64_t product = 1;
    int wildcard = -1;
    for (NSUInteger i = 0; i < count; i++) {
        if (dims[i] < 0) {
            if (wildcard >= 0)
                return fail(error, MPSGraphMakeError(@"reshape: more than one dimension is -1"));
            wildcard = (int)i;
        } else {
            product *= dims[i];
        }
    }
    if (wildcard >= 0 && total >= 0) {
        if (product == 0 || total % product != 0)
            return fail(error, MPSGraphMakeError(@"reshape: %lld elements do not fit the shape", (long long)total));
        dims[wildcard] = total / product;
    } else if (wildcard < 0 && total >= 0 && total != product) {
        return fail(error, MPSGraphMakeError(@"reshape: %lld elements cannot take a shape of %lld",
                                             (long long)total, (long long)product));
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(inputs[0].dataType, (int32_t)count, dims);
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// Axes for squeeze; with none given, every dimension of length 1.
static BOOL inferSqueeze(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    BOOL all = attributeArray(op, @"axes") == nil && inputCount < 2;
    int64_t axes[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known = YES;
    if (!all && !integerList(op, @"axes", inputs, inputCount, 1, axes, &count, &known, error))
        return NO;
    if (in->rank < 0 || !known) {
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    BOOL drop[MPSGRAPH_MAX_RANK] = { NO };
    for (int32_t d = 0; d < in->rank; d++)
        drop[d] = all && in->shape[d] == 1;
    for (NSUInteger i = 0; i < count; i++) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axes[i], in->rank, &axis, error))
            return NO;
        if (in->shape[axis] >= 0 && in->shape[axis] != 1)
            return fail(error, MPSGraphMakeError(@"squeeze: dimension %d has length %lld, not 1", (int)axis,
                                                 (long long)in->shape[axis]));
        drop[axis] = YES;
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(in->dataType, 0, NULL);
    for (int32_t d = 0; d < in->rank; d++) {
        if (!drop[d])
            type.shape[type.rank++] = in->shape[d];
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// Axes for expandDims are positions in the result.
static BOOL inferExpandDims(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                            MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    int64_t axes[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known;
    if (!integerList(op, @"axes", inputs, inputCount, 1, axes, &count, &known, error))
        return NO;
    if (in->rank < 0 || !known) {
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    int32_t rank = in->rank + (int32_t)count;
    if (rank > MPSGRAPH_MAX_RANK)
        return fail(error, MPSGraphMakeError(@"expandDims: rank too large"));
    BOOL inserted[MPSGRAPH_MAX_RANK] = { NO };
    for (NSUInteger i = 0; i < count; i++) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axes[i], rank, &axis, error))
            return NO;
        if (inserted[axis])
            return fail(error, MPSGraphMakeError(@"expandDims: axis %d given twice", (int)axis));
        inserted[axis] = YES;
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(in->dataType, rank, NULL);
    for (int32_t d = 0, s = 0; d < rank; d++)
        type.shape[d] = inserted[d] ? 1 : in->shape[s++];
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL inferFlatten2D(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    int64_t axisValue[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known;
    if (!integerList(op, @"axis", inputs, inputCount, 1, axisValue, &count, &known, error))
        return NO;
    if (in->rank < 0 || !known || count != 1) {
        if (known && count != 1)
            return fail(error, MPSGraphMakeError(@"flatten2D takes one axis"));
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    int64_t axis = axisValue[0] < 0 ? axisValue[0] + in->rank : axisValue[0];
    if (axis < 0 || axis > in->rank)
        return fail(error, MPSGraphMakeError(@"flatten2D: axis %lld out of range", (long long)axisValue[0]));
    int64_t dims[2] = { 1, 1 };
    for (int32_t d = 0; d < in->rank; d++) {
        int64_t *target = &dims[d < axis ? 0 : 1];
        *target = (*target < 0 || in->shape[d] < 0) ? -1 : *target * in->shape[d];
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(in->dataType, 2, dims);
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL inferReinterpretCast(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                                 MPSGraphTypeList *outputs, NSError **error)
{
    MPSDataType to = (MPSDataType)attributeInteger(op, @"dataType");
    size_t inSize = MPSGraphElementSize(inputs[0].dataType), outSize = MPSGraphElementSize(to);
    if (inSize == 0 || outSize == 0)
        return fail(error, MPSGraphMakeError(@"reinterpretCast: unsupported data type"));
    MPSGraphTypeInfo type = plainType(&inputs[0]);
    type.dataType = to;
    if (inSize != outSize && type.rank >= 0) {
        if (type.rank == 0)
            return fail(error, MPSGraphMakeError(@"reinterpretCast: a scalar cannot change its element size"));
        int64_t *last = &type.shape[type.rank - 1];
        if (*last >= 0) {
            if ((*last * (int64_t)inSize) % (int64_t)outSize != 0)
                return fail(error, MPSGraphMakeError(@"reinterpretCast: the innermost dimension does not fit"));
            *last = *last * (int64_t)inSize / (int64_t)outSize;
        }
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// ---- cast ----

static BOOL inferCast(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    MPSDataType to = (MPSDataType)attributeInteger(op, @"dataType");
    if (MPSGraphMSLStorageType(to) == NULL || MPSGraphMSLStorageType(inputs[0].dataType) == NULL)
        return fail(error, MPSGraphMakeError(@"cast between data types 0x%x and 0x%x is not supported",
                                             (unsigned)inputs[0].dataType, (unsigned)to));
    MPSGraphTypeInfo type = plainType(&inputs[0]);
    type.dataType = to;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeCast(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    return MPSGraphEncodeContiguousCopy(encoder, &inputs[0], &outputs[0], error);
}

// ---- transpose ----

static BOOL permutation(MPSGraphOperation *op, int32_t rank, int32_t *perm, NSError **error)
{
    NSArray<NSNumber *> *list = attributeArray(op, @"permutation");
    if ((int32_t)list.count != rank)
        return fail(error, MPSGraphMakeError(@"transpose: permutation of %lu axes for rank %d",
                                             (unsigned long)list.count, (int)rank));
    BOOL seen[MPSGRAPH_MAX_RANK] = { NO };
    for (int32_t d = 0; d < rank; d++) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis(list[d].integerValue, rank, &axis, error))
            return NO;
        if (seen[axis])
            return fail(error, MPSGraphMakeError(@"transpose: axis %d appears twice", (int)axis));
        seen[axis] = YES;
        perm[d] = axis;
    }
    return YES;
}

static BOOL inferTranspose(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (in->rank < 0) {
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    int32_t perm[MPSGRAPH_MAX_RANK];
    if (!permutation(op, in->rank, perm, error))
        return NO;
    MPSGraphTypeInfo type = plainType(in);
    for (int32_t d = 0; d < in->rank; d++)
        type.shape[d] = in->shape[perm[d]];
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeTranspose(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                            NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type, *out = &outputs[0].type;
    int32_t perm[MPSGRAPH_MAX_RANK];
    if (!permutation(op, in->rank, perm, error))
        return NO;
    int64_t inStrides[MPSGRAPH_MAX_RANK], outStrides[MPSGRAPH_MAX_RANK], srcStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStrides);
    MPSGraphPackedStrides(out, outStrides);
    for (int32_t d = 0; d < out->rank; d++)
        srcStrides[d] = inStrides[perm[d]];
    return copyRegion(encoder, &inputs[0], &outputs[0], out->rank, out->shape, srcStrides, NULL, 0, outStrides, 0, error);
}

// ---- slice ----

typedef struct SliceGeometry {
    int32_t rank;              // rank before squeezing
    int64_t start[MPSGRAPH_MAX_RANK];
    int64_t step[MPSGRAPH_MAX_RANK];
    int64_t length[MPSGRAPH_MAX_RANK];
    BOOL squeeze[MPSGRAPH_MAX_RANK];
} SliceGeometry;

// Strided-slice semantics: starts/ends/strides per dimension (negative indices count from the
// end and are clamped), masks ignore a start or end, squeezed dimensions are dropped.
static BOOL sliceGeometry(MPSGraphOperation *op, const MPSGraphTypeInfo *in, SliceGeometry *g, NSError **error)
{
    NSArray<NSNumber *> *starts = attributeArray(op, @"starts");
    NSArray<NSNumber *> *ends = attributeArray(op, @"ends");
    NSArray<NSNumber *> *strides = attributeArray(op, @"strides");
    uint32_t startMask = (uint32_t)attributeInteger(op, @"startMask");
    uint32_t endMask = (uint32_t)attributeInteger(op, @"endMask");
    uint32_t squeezeMask = (uint32_t)attributeInteger(op, @"squeezeMask");
    g->rank = in->rank;
    for (int32_t d = 0; d < in->rank; d++) {
        int64_t dim = in->shape[d];
        int64_t step = d < (int32_t)strides.count ? strides[d].longLongValue : 1;
        if (step == 0)
            return fail(error, MPSGraphMakeError(@"slice: stride 0 in dimension %d", (int)d));
        BOOL hasStart = d < (int32_t)starts.count && !(startMask & (1u << d));
        BOOL hasEnd = d < (int32_t)ends.count && !(endMask & (1u << d));
        g->squeeze[d] = (squeezeMask & (1u << d)) != 0;
        g->step[d] = step;
        if (dim < 0) {
            g->start[d] = 0;
            g->length[d] = g->squeeze[d] ? 1 : -1;
            continue;
        }
        int64_t start, end;
        if (step > 0) {
            start = hasStart ? starts[d].longLongValue : 0;
            if (start < 0)
                start += dim;
            start = start < 0 ? 0 : (start > dim ? dim : start);
            end = hasEnd ? ends[d].longLongValue : dim;
            if (hasEnd && end < 0)
                end += dim;
            end = end < 0 ? 0 : (end > dim ? dim : end);
            g->length[d] = end > start ? (end - start + step - 1) / step : 0;
        } else {
            start = hasStart ? starts[d].longLongValue : dim - 1;
            if (start < 0)
                start += dim;
            start = start < -1 ? -1 : (start > dim - 1 ? dim - 1 : start);
            end = hasEnd ? ends[d].longLongValue : -1;
            if (hasEnd && end < 0)
                end += dim;
            if (!hasEnd)
                end = -1;
            end = end < -1 ? -1 : (end > dim - 1 ? dim - 1 : end);
            g->length[d] = start > end ? (start - end + (-step) - 1) / (-step) : 0;
        }
        if (g->squeeze[d]) {
            if (start < 0 || start >= dim)
                return fail(error, MPSGraphMakeError(@"slice: squeezed dimension %d has no element", (int)d));
            g->length[d] = 1;
        }
        g->start[d] = start;
    }
    return YES;
}

static BOOL inferSlice(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                       MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (in->rank < 0) {
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    SliceGeometry g;
    if (!sliceGeometry(op, in, &g, error))
        return NO;
    MPSGraphTypeInfo type = MPSGraphTypeMake(in->dataType, 0, NULL);
    for (int32_t d = 0; d < in->rank; d++) {
        if (!g.squeeze[d])
            type.shape[type.rank++] = g.length[d];
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeSlice(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type;
    SliceGeometry g;
    if (!sliceGeometry(op, in, &g, error))
        return NO;
    int64_t inStrides[MPSGRAPH_MAX_RANK], srcStrides[MPSGRAPH_MAX_RANK], dstStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStrides);
    MPSGraphTypeInfo region = MPSGraphTypeMake(in->dataType, in->rank, g.length);
    MPSGraphPackedStrides(&region, dstStrides);
    int64_t offset = 0;
    for (int32_t d = 0; d < in->rank; d++) {
        srcStrides[d] = inStrides[d] * g.step[d];
        offset += g.start[d] * inStrides[d];
    }
    return copyRegion(encoder, &inputs[0], &outputs[0], in->rank, g.length, srcStrides, NULL, offset, dstStrides, 0, error);
}

// ---- concat and stack ----

// The operands of a concatenation along axis, as rank-`rank` shapes (for stack, each operand gets a
// dimension of length 1 inserted at axis). The other dimensions broadcast against each other.
static BOOL concatShapes(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount, BOOL stack,
                         MPSGraphTypeInfo *shapes, MPSGraphTypeInfo *result, int32_t *outAxis, NSError **error)
{
    if (inputCount == 0)
        return fail(error, MPSGraphMakeError(@"concatenation of no tensors"));
    BOOL interleave = [MPSGraphOperationAttributes(op)[@"interleave"] boolValue];
    int32_t rank = -1;
    for (NSUInteger i = 0; i < inputCount; i++) {
        int32_t r = inputs[i].rank + (stack ? 1 : 0);
        if (inputs[i].rank < 0)
            return fail(error, MPSGraphMakeError(@"unranked operand"));
        if (r > rank)
            rank = r;
    }
    if (rank == 0 || rank > MPSGRAPH_MAX_RANK)
        return fail(error, MPSGraphMakeError(@"cannot concatenate tensors of rank %d", (int)rank));
    int32_t axis;
    if (!MPSGraphNormalizeAxis(attributeInteger(op, @"axis"), rank, &axis, error))
        return NO;
    for (NSUInteger i = 0; i < inputCount; i++) {
        MPSGraphTypeInfo s = plainType(&inputs[i]);
        if (stack) {
            // insert the stacked dimension at the same position counted from the end
            int32_t at = axis - (rank - s.rank - 1);
            if (at < 0)
                at = 0;
            for (int32_t d = s.rank; d > at; d--)
                s.shape[d] = s.shape[d - 1];
            s.shape[at] = 1;
            s.rank++;
        }
        // align ranks: prepend dimensions of length 1
        int32_t lead = rank - s.rank;
        if (lead > 0) {
            for (int32_t d = rank - 1; d >= lead; d--)
                s.shape[d] = s.shape[d - lead];
            for (int32_t d = 0; d < lead; d++)
                s.shape[d] = 1;
            s.rank = rank;
        }
        shapes[i] = s;
    }
    *result = shapes[0];
    result->shape[axis] = 0;
    for (NSUInteger i = 0; i < inputCount; i++) {
        for (int32_t d = 0; d < rank; d++) {
            if (d == axis)
                continue;
            int64_t a = result->shape[d], b = shapes[i].shape[d];
            if (a == 1 || a < 0)
                result->shape[d] = b == 1 && a < 0 ? a : b;
            else if (b != 1 && b >= 0 && a != b)
                return fail(error, MPSGraphMakeError(@"concatenation: dimension %d is %lld and %lld", (int)d,
                                                     (long long)a, (long long)b));
        }
        int64_t len = shapes[i].shape[axis];
        if (interleave && len != shapes[0].shape[axis])
            return fail(error, MPSGraphMakeError(@"interleaved concatenation needs equal lengths along the axis"));
        result->shape[axis] = (result->shape[axis] < 0 || len < 0) ? -1 : result->shape[axis] + len;
    }
    *outAxis = axis;
    return YES;
}

static BOOL inferConcatCommon(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                              MPSGraphTypeList *outputs, BOOL stack, NSError **error)
{
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (inputs[i].rank < 0) {
            appendUnknown(outputs, inputs[0].dataType);
            return YES;
        }
    }
    MPSGraphTypeInfo *shapes = calloc(inputCount ? inputCount : 1, sizeof(MPSGraphTypeInfo));
    MPSGraphTypeInfo result;
    int32_t axis;
    BOOL ok = concatShapes(op, inputs, inputCount, stack, shapes, &result, &axis, error);
    free(shapes);
    if (!ok)
        return NO;
    result.dataType = inputs[0].dataType;
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

static BOOL inferConcat(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    return inferConcatCommon(op, inputs, inputCount, outputs, NO, error);
}

static BOOL inferStack(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                       MPSGraphTypeList *outputs, NSError **error)
{
    return inferConcatCommon(op, inputs, inputCount, outputs, YES, error);
}

static BOOL encodeConcatCommon(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                               NSUInteger inputCount, const MPSGraphValue *outputs, BOOL stack, NSError **error)
{
    MPSGraphTypeInfo *types = calloc(inputCount, sizeof(MPSGraphTypeInfo));
    MPSGraphTypeInfo *shapes = calloc(inputCount, sizeof(MPSGraphTypeInfo));
    for (NSUInteger i = 0; i < inputCount; i++)
        types[i] = inputs[i].type;
    MPSGraphTypeInfo result;
    int32_t axis;
    BOOL ok = concatShapes(op, types, inputCount, stack, shapes, &result, &axis, error);
    BOOL interleave = [MPSGraphOperationAttributes(op)[@"interleave"] boolValue];
    const MPSGraphTypeInfo *out = &outputs[0].type;
    int64_t outStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(out, outStrides);
    int64_t position = 0;
    for (NSUInteger i = 0; ok && i < inputCount; i++) {
        int64_t inStrides[MPSGRAPH_MAX_RANK], srcStrides[MPSGRAPH_MAX_RANK], dstStrides[MPSGRAPH_MAX_RANK];
        int64_t region[MPSGRAPH_MAX_RANK];
        MPSGraphPackedStrides(&shapes[i], inStrides);
        for (int32_t d = 0; d < out->rank; d++) {
            region[d] = d == axis ? shapes[i].shape[d] : out->shape[d];
            srcStrides[d] = shapes[i].shape[d] == 1 && region[d] != 1 ? 0 : inStrides[d];
            dstStrides[d] = outStrides[d];
        }
        int64_t dstOffset;
        if (interleave) {
            dstStrides[axis] = outStrides[axis] * (int64_t)inputCount;
            dstOffset = (int64_t)i * outStrides[axis];
        } else {
            dstOffset = position * outStrides[axis];
            position += shapes[i].shape[axis];
        }
        ok = copyRegion(encoder, &inputs[i], &outputs[0], out->rank, region, srcStrides, NULL, 0, dstStrides,
                        dstOffset, error);
    }
    free(types);
    free(shapes);
    return ok;
}

static BOOL encodeConcat(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    return encodeConcatCommon(encoder, op, inputs, inputCount, outputs, NO, error);
}

static BOOL encodeStack(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    return encodeConcatCommon(encoder, op, inputs, inputCount, outputs, YES, error);
}

// ---- split ----

static BOOL splitSizes(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount, int32_t axis,
                       int64_t *sizes, NSUInteger *count, BOOL *known, NSError **error)
{
    NSNumber *numSplits = MPSGraphOperationAttributes(op)[@"numSplits"];
    *known = YES;
    if (numSplits != nil) {
        NSUInteger n = numSplits.unsignedIntegerValue;
        int64_t dim = inputs[0].shape[axis];
        if (n == 0 || n > MPSGRAPH_MAX_RANK * 64)
            return fail(error, MPSGraphMakeError(@"split: %lu splits", (unsigned long)n));
        if (dim >= 0 && dim % (int64_t)n != 0)
            return fail(error, MPSGraphMakeError(@"split: length %lld is not divisible by %lu", (long long)dim,
                                                 (unsigned long)n));
        for (NSUInteger i = 0; i < n; i++)
            sizes[i] = dim < 0 ? -1 : dim / (int64_t)n;
        *count = n;
        return YES;
    }
    NSArray<NSNumber *> *list = attributeArray(op, @"splitSizes");
    if (list != nil) {
        if (list.count == 0 || list.count > MPSGRAPH_MAX_RANK * 64)
            return fail(error, MPSGraphMakeError(@"split: %lu sizes", (unsigned long)list.count));
        for (NSUInteger i = 0; i < list.count; i++)
            sizes[i] = list[i].longLongValue;
        *count = list.count;
        return YES;
    }
    if (inputCount < 2)
        return fail(error, MPSGraphMakeError(@"split: no sizes"));
    if (inputs[1].hostData == NULL) {
        *known = NO;
        return YES;
    }
    return MPSGraphReadHostIntegers(&inputs[1], sizes, MPSGRAPH_MAX_RANK * 64, count, error);
}

static BOOL inferSplit(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                       MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    if (in->rank < 0)
        return fail(error, MPSGraphMakeError(@"split needs a ranked tensor"));
    int32_t axis;
    if (!MPSGraphNormalizeAxis(attributeInteger(op, @"axis"), in->rank, &axis, error))
        return NO;
    int64_t sizes[MPSGRAPH_MAX_RANK * 64];
    NSUInteger count = 0;
    BOOL known;
    if (!splitSizes(op, inputs, inputCount, axis, sizes, &count, &known, error))
        return NO;
    if (!known)
        return fail(error, MPSGraphMakeError(@"split: the sizes must be known when the graph is built"));
    int64_t total = 0;
    for (NSUInteger i = 0; i < count; i++) {
        MPSGraphTypeInfo type = plainType(in);
        type.shape[axis] = sizes[i];
        total += sizes[i];
        MPSGraphTypeListAppend(outputs, &type);
    }
    if (in->shape[axis] >= 0 && total != in->shape[axis])
        return fail(error, MPSGraphMakeError(@"split: sizes add up to %lld, not %lld", (long long)total,
                                             (long long)in->shape[axis]));
    return YES;
}

static BOOL encodeSplit(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type;
    int32_t axis;
    if (!MPSGraphNormalizeAxis(attributeInteger(op, @"axis"), in->rank, &axis, error))
        return NO;
    int64_t inStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStrides);
    int64_t position = 0;
    for (NSUInteger i = 0; i < outputCount; i++) {
        const MPSGraphTypeInfo *out = &outputs[i].type;
        int64_t outStrides[MPSGRAPH_MAX_RANK];
        MPSGraphPackedStrides(out, outStrides);
        if (!copyRegion(encoder, &inputs[0], &outputs[i], out->rank, out->shape, inStrides, NULL,
                        position * inStrides[axis], outStrides, 0, error))
            return NO;
        position += out->shape[axis];
    }
    return YES;
}

// ---- tile, broadcast, reverse ----

static BOOL inferTile(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    NSArray<NSNumber *> *multiplier = attributeArray(op, @"multiplier");
    if (in->rank < 0) {
        appendUnknown(outputs, in->dataType);
        return YES;
    }
    if ((int32_t)multiplier.count != in->rank)
        return fail(error, MPSGraphMakeError(@"tile: %lu multipliers for rank %d", (unsigned long)multiplier.count,
                                             (int)in->rank));
    MPSGraphTypeInfo type = plainType(in);
    for (int32_t d = 0; d < in->rank; d++) {
        long long m = multiplier[d].longLongValue;
        if (m < 0)
            return fail(error, MPSGraphMakeError(@"tile: negative multiplier"));
        type.shape[d] = in->shape[d] < 0 ? -1 : in->shape[d] * m;
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeTile(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type, *out = &outputs[0].type;
    int64_t inStrides[MPSGRAPH_MAX_RANK], outStrides[MPSGRAPH_MAX_RANK], mod[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStrides);
    MPSGraphPackedStrides(out, outStrides);
    for (int32_t d = 0; d < in->rank; d++)
        mod[d] = in->shape[d];
    return copyRegion(encoder, &inputs[0], &outputs[0], out->rank, out->shape, inStrides, mod, 0, outStrides, 0, error);
}

static BOOL inferBroadcast(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeList *outputs, NSError **error)
{
    int64_t dims[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known;
    if (!integerList(op, @"shape", inputs, inputCount, 1, dims, &count, &known, error))
        return NO;
    if (!known) {
        appendUnknown(outputs, inputs[0].dataType);
        return YES;
    }
    MPSGraphTypeInfo target = MPSGraphTypeMake(inputs[0].dataType, (int32_t)count, dims);
    MPSGraphTypeInfo result = target;
    if (!MPSGraphBroadcastShapes(&inputs[0], &target, &result, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

static BOOL encodeBroadcast(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                            NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type, *out = &outputs[0].type;
    int64_t inStrides[MPSGRAPH_MAX_RANK], outStrides[MPSGRAPH_MAX_RANK], srcStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStrides);
    MPSGraphPackedStrides(out, outStrides);
    int32_t lead = out->rank - in->rank;
    for (int32_t d = 0; d < out->rank; d++) {
        int32_t id = d - lead;
        srcStrides[d] = (id < 0 || in->shape[id] == 1) ? 0 : inStrides[id];
    }
    return copyRegion(encoder, &inputs[0], &outputs[0], out->rank, out->shape, srcStrides, NULL, 0, outStrides, 0, error);
}

static BOOL reverseMask(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount, BOOL *mask,
                        BOOL *known, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0];
    BOOL all = attributeArray(op, @"axes") == nil && inputCount < 2;
    int64_t axes[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    *known = YES;
    for (int32_t d = 0; d < in->rank; d++)
        mask[d] = all;
    if (all)
        return YES;
    if (!integerList(op, @"axes", inputs, inputCount, 1, axes, &count, known, error) || !*known)
        return !*known;
    for (NSUInteger i = 0; i < count; i++) {
        int32_t axis;
        if (!MPSGraphNormalizeAxis((NSInteger)axes[i], in->rank, &axis, error))
            return NO;
        mask[axis] = YES;
    }
    return YES;
}

static BOOL inferReverse(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo type = plainType(&inputs[0]);
    if (type.rank >= 0) {
        BOOL mask[MPSGRAPH_MAX_RANK];
        BOOL known;
        if (!reverseMask(op, inputs, inputCount, mask, &known, error))
            return NO;
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeReverse(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphTypeInfo types[2] = { inputs[0].type, inputCount > 1 ? inputs[1].type : inputs[0].type };
    const MPSGraphTypeInfo *in = &inputs[0].type;
    BOOL mask[MPSGRAPH_MAX_RANK];
    BOOL known;
    if (!reverseMask(op, types, inputCount, mask, &known, error))
        return NO;
    if (!known)
        return fail(error, MPSGraphMakeError(@"reverse: the axes must be known before the graph runs"));
    int64_t strides[MPSGRAPH_MAX_RANK], srcStrides[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, strides);
    int64_t offset = 0;
    for (int32_t d = 0; d < in->rank; d++) {
        srcStrides[d] = mask[d] ? -strides[d] : strides[d];
        if (mask[d] && in->shape[d] > 0)
            offset += (in->shape[d] - 1) * strides[d];
    }
    return copyRegion(encoder, &inputs[0], &outputs[0], in->rank, in->shape, srcStrides, NULL, offset, strides, 0, error);
}

// ---- shapeOf, coordinate ----

static BOOL inferShapeOf(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    int64_t dims[1] = { inputs[0].rank };
    MPSGraphTypeInfo type = MPSGraphTypeMake(MPSDataTypeInt32, 1, dims);
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeShapeOf(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    int32_t *dst = (int32_t *)((uint8_t *)[outputs[0].buffer contents] + outputs[0].offset);
    if (dst == NULL)
        return fail(error, MPSGraphMakeError(@"shapeOf: output buffer is not CPU-visible"));
    for (int32_t d = 0; d < inputs[0].type.rank; d++)
        dst[d] = (int32_t)inputs[0].type.shape[d];
    return YES;
}

static BOOL inferCoordinate(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                            MPSGraphTypeList *outputs, NSError **error)
{
    int64_t dims[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    BOOL known;
    if (!integerList(op, @"shape", inputs, inputCount, 0, dims, &count, &known, error))
        return NO;
    if (!known) {
        appendUnknown(outputs, MPSDataTypeInt32);
        return YES;
    }
    int32_t axis;
    if (!MPSGraphNormalizeAxis(attributeInteger(op, @"axis"), (int32_t)count, &axis, error))
        return NO;
    MPSGraphTypeInfo type = MPSGraphTypeMake(MPSDataTypeInt32, (int32_t)count, dims);
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeCoordinate(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                             NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *out = &outputs[0].type;
    int32_t axis;
    if (!MPSGraphNormalizeAxis(attributeInteger(op, @"axis"), out->rank, &axis, error))
        return NO;
    int64_t count = MPSGraphTypeElementCount(out);
    if (count < 0 || count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"coordinate: result too large"));
    MPSGraphCoordinateParams params;
    memset(&params, 0, sizeof(params));
    params.count = (uint32_t)count;
    params.rank = (uint32_t)out->rank;
    params.axis = (uint32_t)axis;
    for (int32_t d = 0; d < out->rank; d++)
        params.shape[d] = (uint32_t)out->shape[d];
    MPSGraphBinding binding = { outputs[0].buffer, outputs[0].offset };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLCoordinate(out->dataType), "mpsgraph_coordinate", &binding, 1,
                                   &params, sizeof(params), params.count, error);
}

static const MPSGraphKernel kShapeKernels[] = {
    { "reshape", MPSGraphKernelAliasesInput, inferReshape, NULL, NULL, NULL },
    { "squeeze", MPSGraphKernelAliasesInput, inferSqueeze, NULL, NULL, NULL },
    { "expandDims", MPSGraphKernelAliasesInput, inferExpandDims, NULL, NULL, NULL },
    { "flatten2D", MPSGraphKernelAliasesInput, inferFlatten2D, NULL, NULL, NULL },
    { "reinterpretCast", MPSGraphKernelAliasesInput, inferReinterpretCast, NULL, NULL, NULL },
    { "cast", 0, inferCast, encodeCast, NULL, NULL },
    { "transpose", 0, inferTranspose, encodeTranspose, NULL, NULL },
    { "slice", 0, inferSlice, encodeSlice, NULL, NULL },
    { "concat", 0, inferConcat, encodeConcat, NULL, NULL },
    { "stack", 0, inferStack, encodeStack, NULL, NULL },
    { "split", 0, inferSplit, encodeSplit, NULL, NULL },
    { "tile", 0, inferTile, encodeTile, NULL, NULL },
    { "broadcast", 0, inferBroadcast, encodeBroadcast, NULL, NULL },
    { "reverse", 0, inferReverse, encodeReverse, NULL, NULL },
    { "shapeOf", MPSGraphKernelHostOutputs, inferShapeOf, encodeShapeOf, NULL, NULL },
    { "coordinate", 0, inferCoordinate, encodeCoordinate, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kShapeKernels)

static NSArray<NSNumber *> *copiedArray(NSArray<NSNumber *> *array)
{
    return array != nil ? [[array copy] autorelease] : @[];
}

@implementation MPSGraph (TensorShapeOps)

- (MPSGraphTensor *)reshapeTensor:(MPSGraphTensor *)tensor withShape:(MPSShape *)shape name:(NSString *)name
{
    return [self _tensorWithKernel:"reshape" inputs:@[ tensor ] attributes:@{ @"shape": copiedArray(shape) } name:name];
}

- (MPSGraphTensor *)reshapeTensor:(MPSGraphTensor *)tensor withShapeTensor:(MPSGraphTensor *)shapeTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"reshape" inputs:@[ tensor, shapeTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)transposeTensor:(MPSGraphTensor *)tensor
                          dimension:(NSUInteger)dimensionIndex
                      withDimension:(NSUInteger)dimensionIndex2
                               name:(NSString *)name
{
    NSUInteger rank = tensor.shape.count;
    NSMutableArray<NSNumber *> *perm = [NSMutableArray arrayWithCapacity:rank];
    for (NSUInteger d = 0; d < rank; d++)
        [perm addObject:@(d == dimensionIndex ? dimensionIndex2 : (d == dimensionIndex2 ? dimensionIndex : d))];
    return [self transposeTensor:tensor permutation:perm name:name];
}

- (MPSGraphTensor *)transposeTensor:(MPSGraphTensor *)tensor permutation:(NSArray<NSNumber *> *)permutation name:(NSString *)name
{
    return [self _tensorWithKernel:"transpose" inputs:@[ tensor ]
                        attributes:@{ @"permutation": copiedArray(permutation) } name:name];
}

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                      dimension:(NSUInteger)dimensionIndex
                          start:(NSInteger)start
                         length:(NSInteger)length
                           name:(NSString *)name
{
    NSUInteger rank = tensor.shape.count;
    NSMutableArray<NSNumber *> *starts = [NSMutableArray array], *ends = [NSMutableArray array],
                               *strides = [NSMutableArray array];
    uint32_t startMask = 0, endMask = 0;
    for (NSUInteger d = 0; d < rank; d++) {
        NSInteger s = 0, e = 0;
        if (d == dimensionIndex) {
            NSInteger dim = tensor.shape[d].integerValue;
            s = start < 0 && dim >= 0 ? start + dim : start;
            e = s + length;
        } else {
            startMask |= 1u << d;
            endMask |= 1u << d;
        }
        [starts addObject:@(s)];
        [ends addObject:@(e)];
        [strides addObject:@1];
    }
    return [self sliceTensor:tensor starts:starts ends:ends strides:strides startMask:startMask endMask:endMask
                 squeezeMask:0 name:name];
}

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                         starts:(NSArray<NSNumber *> *)starts
                           ends:(NSArray<NSNumber *> *)ends
                        strides:(NSArray<NSNumber *> *)strides
                           name:(NSString *)name
{
    return [self sliceTensor:tensor starts:starts ends:ends strides:strides startMask:0 endMask:0 squeezeMask:0 name:name];
}

- (MPSGraphTensor *)sliceTensor:(MPSGraphTensor *)tensor
                         starts:(NSArray<NSNumber *> *)starts
                           ends:(NSArray<NSNumber *> *)ends
                        strides:(NSArray<NSNumber *> *)strides
                      startMask:(uint32_t)startMask
                        endMask:(uint32_t)endMask
                    squeezeMask:(uint32_t)squeezeMask
                           name:(NSString *)name
{
    NSDictionary *attributes = @{
        @"starts": copiedArray(starts),
        @"ends": copiedArray(ends),
        @"strides": copiedArray(strides),
        @"startMask": @(startMask),
        @"endMask": @(endMask),
        @"squeezeMask": @(squeezeMask),
    };
    return [self _tensorWithKernel:"slice" inputs:@[ tensor ] attributes:attributes name:name];
}

- (MPSGraphTensor *)concatTensor:(MPSGraphTensor *)tensor
                      withTensor:(MPSGraphTensor *)tensor2
                       dimension:(NSInteger)dimensionIndex
                            name:(NSString *)name
{
    return [self concatTensors:@[ tensor, tensor2 ] dimension:dimensionIndex interleave:NO name:name];
}

- (MPSGraphTensor *)concatTensors:(NSArray<MPSGraphTensor *> *)tensors dimension:(NSInteger)dimensionIndex name:(NSString *)name
{
    return [self concatTensors:tensors dimension:dimensionIndex interleave:NO name:name];
}

- (MPSGraphTensor *)concatTensors:(NSArray<MPSGraphTensor *> *)tensors
                        dimension:(NSInteger)dimensionIndex
                       interleave:(BOOL)interleave
                             name:(NSString *)name
{
    return [self _tensorWithKernel:"concat" inputs:tensors
                        attributes:@{ @"axis": @(dimensionIndex), @"interleave": @(interleave) } name:name];
}

- (MPSGraphTensor *)tileTensor:(MPSGraphTensor *)tensor withMultiplier:(MPSShape *)multiplier name:(NSString *)name
{
    return [self _tensorWithKernel:"tile" inputs:@[ tensor ] attributes:@{ @"multiplier": copiedArray(multiplier) } name:name];
}

- (MPSGraphTensor *)broadcastTensor:(MPSGraphTensor *)tensor toShape:(MPSShape *)shape name:(NSString *)name
{
    return [self _tensorWithKernel:"broadcast" inputs:@[ tensor ] attributes:@{ @"shape": copiedArray(shape) } name:name];
}

- (MPSGraphTensor *)broadcastTensor:(MPSGraphTensor *)tensor toShapeTensor:(MPSGraphTensor *)shapeTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"broadcast" inputs:@[ tensor, shapeTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)shapeOfTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    MPSShape *shape = tensor.shape;
    BOOL known = shape != nil;
    for (NSNumber *dim in shape)
        known = known && dim.longLongValue >= 0;
    if (known) {
        // the static shape is the value
        NSMutableData *data = [NSMutableData dataWithLength:shape.count * sizeof(int32_t)];
        int32_t *dims = data.mutableBytes;
        for (NSUInteger d = 0; d < shape.count; d++)
            dims[d] = shape[d].intValue;
        return [self constantWithData:data shape:@[ @(shape.count) ] dataType:MPSDataTypeInt32];
    }
    return [self _tensorWithKernel:"shapeOf" inputs:@[ tensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)castTensor:(MPSGraphTensor *)tensor toType:(MPSDataType)type name:(NSString *)name
{
    return [self _tensorWithKernel:"cast" inputs:@[ tensor ] attributes:@{ @"dataType": @(type) } name:name];
}

- (MPSGraphTensor *)reinterpretCastTensor:(MPSGraphTensor *)tensor toType:(MPSDataType)type name:(NSString *)name
{
    return [self _tensorWithKernel:"reinterpretCast" inputs:@[ tensor ] attributes:@{ @"dataType": @(type) } name:name];
}

- (MPSGraphTensor *)stackTensors:(NSArray<MPSGraphTensor *> *)inputTensors axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"stack" inputs:inputTensors attributes:@{ @"axis": @(axis) } name:name];
}

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                                splitSizes:(NSArray<NSNumber *> *)splitSizes
                                      axis:(NSInteger)axis
                                      name:(NSString *)name
{
    return [self _addOperationWithKernel:"split" inputs:@[ tensor ]
                              attributes:@{ @"splitSizes": copiedArray(splitSizes), @"axis": @(axis) }
                                    name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                          splitSizesTensor:(MPSGraphTensor *)splitSizesTensor
                                      axis:(NSInteger)axis
                                      name:(NSString *)name
{
    return [self _addOperationWithKernel:"split" inputs:@[ tensor, splitSizesTensor ]
                              attributes:@{ @"axis": @(axis) } name:name].outputTensors;
}

- (NSArray<MPSGraphTensor *> *)splitTensor:(MPSGraphTensor *)tensor
                                 numSplits:(NSUInteger)numSplits
                                      axis:(NSInteger)axis
                                      name:(NSString *)name
{
    return [self _addOperationWithKernel:"split" inputs:@[ tensor ]
                              attributes:@{ @"numSplits": @(numSplits), @"axis": @(axis) } name:name].outputTensors;
}

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    return [self _tensorWithKernel:"squeeze" inputs:@[ tensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"squeeze" inputs:@[ tensor ] attributes:@{ @"axes": @[ @(axis) ] } name:name];
}

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"squeeze" inputs:@[ tensor ] attributes:@{ @"axes": copiedArray(axes) } name:name];
}

- (MPSGraphTensor *)squeezeTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"squeeze" inputs:@[ tensor, axesTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"expandDims" inputs:@[ tensor ] attributes:@{ @"axes": @[ @(axis) ] } name:name];
}

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"expandDims" inputs:@[ tensor ] attributes:@{ @"axes": copiedArray(axes) } name:name];
}

- (MPSGraphTensor *)expandDimsOfTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"expandDims" inputs:@[ tensor, axesTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)flatten2DTensor:(MPSGraphTensor *)tensor axis:(NSInteger)axis name:(NSString *)name
{
    return [self _tensorWithKernel:"flatten2D" inputs:@[ tensor ] attributes:@{ @"axis": @[ @(axis) ] } name:name];
}

- (MPSGraphTensor *)flatten2DTensor:(MPSGraphTensor *)tensor axisTensor:(MPSGraphTensor *)axisTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"flatten2D" inputs:@[ tensor, axisTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"reverse" inputs:@[ tensor ] attributes:@{ @"axes": copiedArray(axes) } name:name];
}

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"reverse" inputs:@[ tensor, axesTensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)reverseTensor:(MPSGraphTensor *)tensor name:(NSString *)name
{
    return [self _tensorWithKernel:"reverse" inputs:@[ tensor ] attributes:nil name:name];
}

- (MPSGraphTensor *)coordinateAlongAxis:(NSInteger)axis withShape:(MPSShape *)shape name:(NSString *)name
{
    return [self _tensorWithKernel:"coordinate" inputs:@[]
                        attributes:@{ @"axis": @(axis), @"shape": copiedArray(shape) } name:name];
}

- (MPSGraphTensor *)coordinateAlongAxis:(NSInteger)axis withShapeTensor:(MPSGraphTensor *)shapeTensor name:(NSString *)name
{
    return [self _tensorWithKernel:"coordinate" inputs:@[ shapeTensor ] attributes:@{ @"axis": @(axis) } name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
