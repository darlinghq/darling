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

// MPSGraphPaddingOps, MPSGraphResizeOps, MPSGraphSampleGridOps, MPSGraphStencilOps and the
// space-to-depth and space-to-batch operations.
//
// Padding and resizing gradients, and resizing itself, are done one dimension at a time (both are
// separable). The space operations only move elements and use the engine's strided copy.

#import "MPSGraphImageSupport.h"
#import <MetalPerformanceShadersGraph/MPSGraphPaddingOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphResizeOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphSampleGridOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphSpatialLayoutOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphStencilOps.h>

#include <math.h>
#include <string.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

// One pass along a dimension: src and dst differ only in its length. outShape is the shape of the
// pass's result.
static BOOL axisPass(MPSGraphEncoder *encoder, uint32_t kind, MPSDataType type, const MPSGraphTypeInfo *outShape,
                     int axis, int64_t inLength, MPSGraphAxisParams *p, MPSGraphBinding src, MPSGraphBinding dst,
                     NSError **error)
{
    uint64_t before = 1, after = 1;
    for (int d = 0; d < axis; d++)
        before *= (uint64_t)outShape->shape[d];
    for (int d = axis + 1; d < outShape->rank; d++)
        after *= (uint64_t)outShape->shape[d];
    if (!imageCount(outShape, &p->count, error))
        return NO;
    p->before = (uint32_t)before;
    p->after = (uint32_t)after;
    p->inLength = (uint32_t)inLength;
    p->outLength = (uint32_t)outShape->shape[axis];
    MPSGraphBinding bindings[2] = { src, dst };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLAxis(kind, type), "mpsgraph_axis", bindings, 2,
                                   p, sizeof(*p), p->count, error);
}

// ---- padding ----

static BOOL padValues(MPSGraphOperation *op, int32_t rank, int64_t *lo, int64_t *hi, NSError **error)
{
    MPSShape *left = MPSGraphOperationAttributes(op)[@"left"];
    MPSShape *right = MPSGraphOperationAttributes(op)[@"right"];
    if ((int32_t)left.count != rank || (int32_t)right.count != rank)
        return imageFail(error, MPSGraphMakeError(@"padding needs one value per dimension on each side"));
    for (int32_t d = 0; d < rank; d++) {
        lo[d] = [left[d] longLongValue];
        hi[d] = [right[d] longLongValue];
        if (lo[d] < 0 || hi[d] < 0)
            return imageFail(error, MPSGraphMakeError(@"negative padding is not supported"));
    }
    return YES;
}

static BOOL paddedType(MPSGraphOperation *op, const MPSGraphTypeInfo *in, MPSGraphTypeInfo *out, NSError **error)
{
    int64_t lo[MPSGRAPH_MAX_RANK], hi[MPSGRAPH_MAX_RANK];
    *out = *in;
    out->hostData = NULL;
    if (in->rank < 0)
        return YES;
    if (!padValues(op, in->rank, lo, hi, error))
        return NO;
    NSInteger mode = [MPSGraphOperationAttributes(op)[@"mode"] integerValue];
    for (int32_t d = 0; d < in->rank; d++) {
        if (in->shape[d] < 0)
            continue;
        if ((mode == MPSGraphPaddingModeReflect && (lo[d] > 0 || hi[d] > 0) && in->shape[d] < 2)
            || (mode != MPSGraphPaddingModeConstant && mode != MPSGraphPaddingModeZero && in->shape[d] == 0))
            return imageFail(error, MPSGraphMakeError(@"the tensor is too short for this padding mode"));
        out->shape[d] = in->shape[d] + lo[d] + hi[d];
    }
    return YES;
}

static BOOL inferPad(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                     MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out;
    if (MPSGraphMSLStorageType(inputs[0].dataType) == NULL)
        return imageFail(error, MPSGraphMakeError(@"padding does not support this data type"));
    if (!paddedType(op, &inputs[0], &out, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodePad(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                      NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    int64_t lo[MPSGRAPH_MAX_RANK], hi[MPSGRAPH_MAX_RANK];
    const MPSGraphTypeInfo *in = &inputs[0].type;
    MPSGraphPadParams p;
    memset(&p, 0, sizeof(p));
    if (!padValues(op, in->rank, lo, hi, error) || !imageCount(&outputs[0].type, &p.count, error))
        return NO;
    p.rank = (uint32_t)in->rank;
    p.mode = (uint32_t)[MPSGraphOperationAttributes(op)[@"mode"] integerValue];
    p.constantValue = (float)[MPSGraphOperationAttributes(op)[@"value"] doubleValue];
    for (int32_t d = 0; d < in->rank; d++) {
        p.inShape[d] = (uint32_t)in->shape[d];
        p.outShape[d] = (uint32_t)outputs[0].type.shape[d];
        p.padLo[d] = (int32_t)lo[d];
    }
    MPSGraphBinding bindings[2] = { { inputs[0].buffer, inputs[0].offset }, { outputs[0].buffer, outputs[0].offset } };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLPad(in->dataType), "mpsgraph_pad", bindings, 2,
                                   &p, sizeof(p), p.count, error);
}

static BOOL inferPadGradient(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                             MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out = inputs[1];
    out.hostData = NULL;
    if (!imageIsFloat(inputs[0].dataType) || inputs[0].dataType != out.dataType)
        return imageFail(error, MPSGraphMakeError(@"padding gradient needs floating-point operands of one type"));
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

// Folds the padding back onto the source one dimension at a time.
static BOOL encodePadGradient(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                              NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                              NSError **error)
{
    int64_t lo[MPSGRAPH_MAX_RANK], hi[MPSGRAPH_MAX_RANK];
    const MPSGraphTypeInfo *source = &outputs[0].type;
    MPSGraphTypeInfo current;
    if (!padValues(op, source->rank, lo, hi, error) || !paddedType(op, source, &current, error))
        return NO;
    if (MPSGraphTypeElementCount(&current) != MPSGraphTypeElementCount(&inputs[0].type))
        return imageFail(error, MPSGraphMakeError(@"padding gradient: the gradient does not have the padded shape"));

    int last = -1;
    for (int32_t d = 0; d < source->rank; d++) {
        if (lo[d] != 0 || hi[d] != 0)
            last = d;
    }
    if (last < 0)
        return MPSGraphEncodeContiguousCopy(encoder, &inputs[0], &outputs[0], error);
    MPSGraphBinding from = { inputs[0].buffer, inputs[0].offset };
    size_t size = MPSGraphElementSize(source->dataType);
    for (int32_t d = 0; d <= last; d++) {
        if (lo[d] == 0 && hi[d] == 0)
            continue;
        int64_t inLength = current.shape[d];
        current.shape[d] = source->shape[d];
        MPSGraphBinding to = { outputs[0].buffer, outputs[0].offset };
        if (d != last) {
            to.buffer = [encoder bufferWithLength:(NSUInteger)MPSGraphTypeElementCount(&current) * size];
            to.offset = 0;
            if (to.buffer == nil)
                return imageFail(error, MPSGraphMakeError(@"out of memory"));
        }
        MPSGraphAxisParams p;
        memset(&p, 0, sizeof(p));
        p.mode = (uint32_t)[MPSGraphOperationAttributes(op)[@"mode"] integerValue];
        p.padLo = (int32_t)lo[d];
        if (!axisPass(encoder, MPSGraphAxisPadGradient, source->dataType, &current, d, inLength, &p, from, to, error))
            return NO;
        from = to;
    }
    return YES;
}

// ---- resizing ----

// How the operation sizes and samples: which variant of the method built it.
typedef NS_ENUM(int, ResizeVariant) {
    ResizeAligned,     // centerResult / alignCorners
    ResizeScaleOffset, // one tensor [scaleY, scaleX, offsetY, offsetX]
    ResizeScaleAndOffset, // per-dimension scale and offset tensors
};

// The dimensions that are resized: those of H and W in the layout, or all of them without one.
static BOOL resizeAxes(NSNumber *layout, int32_t rank, int *axes, int *count, NSError **error)
{
    if (layout == nil) {
        for (int d = 0; d < rank; d++)
            axes[d] = d;
        *count = rank;
        return YES;
    }
    int height = -1, expected = 0;
    switch ((MPSGraphTensorNamedDataLayout)layout.unsignedIntegerValue) {
        case MPSGraphTensorNamedDataLayoutNHWC: height = 1; expected = 4; break;
        case MPSGraphTensorNamedDataLayoutNCHW: height = 2; expected = 4; break;
        case MPSGraphTensorNamedDataLayoutHWC: height = 0; expected = 3; break;
        case MPSGraphTensorNamedDataLayoutCHW: height = 1; expected = 3; break;
        case MPSGraphTensorNamedDataLayoutHW: height = 0; expected = 2; break;
        default:
            return imageFail(error, MPSGraphMakeError(@"unsupported resize layout"));
    }
    if (rank != expected)
        return imageFail(error, MPSGraphMakeError(@"the tensor's rank does not fit the resize layout"));
    axes[0] = height;
    axes[1] = height + 1;
    *count = 2;
    return YES;
}

// Resize inputs: image, then the size tensor when the size is not a constant, then the scale and
// offset tensors of the variant.
static BOOL resizedType(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeInfo *out, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    const MPSGraphTypeInfo *in = &inputs[0];
    *out = *in;
    out->hostData = NULL;
    if (in->rank < 0)
        return YES;
    int axes[MPSGRAPH_MAX_RANK], count;
    if (!resizeAxes(attributes[@"layout"], in->rank, axes, &count, error))
        return NO;
    int64_t size[MPSGRAPH_MAX_RANK];
    int32_t sizeRank;
    MPSShape *constant = attributes[@"size"];
    if (!imageShapeOperand(constant, constant == nil ? &inputs[1] : NULL, size, &sizeRank, error))
        return NO;
    if (sizeRank >= 0 && sizeRank != count)
        return imageFail(error, MPSGraphMakeError(@"resize: the size needs %d values", count));
    for (int i = 0; i < count; i++) {
        if (sizeRank >= 0 && size[i] < 0)
            return imageFail(error, MPSGraphMakeError(@"resize: negative size"));
        out->shape[axes[i]] = sizeRank >= 0 ? size[i] : -1;
    }
    return YES;
}

static BOOL inferResize(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out;
    if (!imageIsFloat(inputs[0].dataType))
        return imageFail(error, MPSGraphMakeError(@"resize needs a floating-point tensor"));
    if (!resizedType(op, inputs, inputCount, &out, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL readFloats(const MPSGraphTypeInfo *type, float *values, int64_t count, NSError **error)
{
    if (type->hostData == NULL || type->dataType != MPSDataTypeFloat32 || MPSGraphTypeElementCount(type) != count)
        return imageFail(error, MPSGraphMakeError(@"resize: scale and offset must be constant or fed float32 tensors of the right size"));
    memcpy(values, type->hostData, (size_t)count * sizeof(float));
    return YES;
}

// For every resized dimension, the sampled source position of destination index i as
// i * step + base. original is the source's shape, resized the result's; extra are the scale and
// offset tensors.
static BOOL samplingFor(MPSGraphOperation *op, const MPSGraphTypeInfo *original, const MPSGraphTypeInfo *resized,
                        const MPSGraphValue *extra, const int *axes, int count, float *step, float *base,
                        NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    ResizeVariant variant = (ResizeVariant)[attributes[@"variant"] intValue];
    if (variant == ResizeAligned) {
        BOOL center = [attributes[@"center"] boolValue], align = [attributes[@"align"] boolValue];
        for (int i = 0; i < count; i++) {
            double in = (double)original->shape[axes[i]], out = (double)resized->shape[axes[i]];
            base[i] = 0;
            if (align) {
                step[i] = out > 1 ? (float)((in - 1) / (out - 1)) : 0;
            } else {
                step[i] = out > 0 ? (float)(in / out) : 0;
                if (center)
                    base[i] = 0.5f * step[i] - 0.5f;
            }
        }
        return YES;
    }
    // destination = source * scale + offset
    float scale[MPSGRAPH_MAX_RANK], offset[MPSGRAPH_MAX_RANK];
    if (variant == ResizeScaleOffset) {
        float values[4] = { 0 };
        if (count != 2)
            return imageFail(error, MPSGraphMakeError(@"resize: a scale-offset tensor needs a two-dimensional size"));
        if (!readFloats(&extra[0].type, values, 4, error))
            return NO;
        for (int i = 0; i < 2; i++) {
            scale[i] = values[i];
            offset[i] = values[2 + i];
        }
    } else if (!readFloats(&extra[0].type, scale, count, error) || !readFloats(&extra[1].type, offset, count, error)) {
        return NO;
    }
    for (int i = 0; i < count; i++) {
        if (scale[i] == 0)
            return imageFail(error, MPSGraphMakeError(@"resize: zero scale"));
        step[i] = 1.0f / scale[i];
        base[i] = -offset[i] / scale[i];
    }
    return YES;
}

// Resizes (or, for the gradient, applies the adjoint of resizing) one dimension at a time.
static BOOL resizePasses(MPSGraphEncoder *encoder, MPSGraphOperation *op, BOOL gradient, const MPSGraphValue *src,
                         const MPSGraphValue *dst, const int *axes, int count, const float *step, const float *base,
                         NSError **error)
{
    int last = -1;
    BOOL needed[MPSGRAPH_MAX_RANK];
    for (int i = 0; i < count; i++) {
        needed[i] = src->type.shape[axes[i]] != dst->type.shape[axes[i]] || step[i] != 1 || base[i] != 0;
        if (needed[i])
            last = i;
    }
    if (last < 0)
        return MPSGraphEncodeContiguousCopy(encoder, src, dst, error);
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    MPSGraphTypeInfo current = src->type;
    MPSGraphBinding from = { src->buffer, src->offset };
    size_t size = MPSGraphElementSize(src->type.dataType);
    for (int i = 0; i <= last; i++) {
        if (!needed[i])
            continue;
        int axis = axes[i];
        int64_t inLength = current.shape[axis];
        current.shape[axis] = dst->type.shape[axis];
        MPSGraphBinding to = { dst->buffer, dst->offset };
        if (i != last) {
            to.buffer = [encoder bufferWithLength:(NSUInteger)MPSGraphTypeElementCount(&current) * size];
            to.offset = 0;
            if (to.buffer == nil)
                return imageFail(error, MPSGraphMakeError(@"out of memory"));
        }
        if (inLength == 0)
            return imageFail(error, MPSGraphMakeError(@"cannot resize an empty dimension"));
        MPSGraphAxisParams p;
        memset(&p, 0, sizeof(p));
        p.mode = [attributes[@"mode"] integerValue] == MPSGraphResizeBilinear;
        p.rounding = (uint32_t)[attributes[@"rounding"] integerValue];
        p.scale = step[i];
        p.offset = base[i];
        if (!axisPass(encoder, gradient ? MPSGraphAxisResizeGradient : MPSGraphAxisResize, src->type.dataType,
                      &current, axis, inLength, &p, from, to, error))
            return NO;
        from = to;
    }
    return YES;
}

static BOOL encodeResize(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    int axes[MPSGRAPH_MAX_RANK], count;
    float step[MPSGRAPH_MAX_RANK], base[MPSGRAPH_MAX_RANK];
    if (!resizeAxes(MPSGraphOperationAttributes(op)[@"layout"], inputs[0].type.rank, axes, &count, error))
        return NO;
    const MPSGraphValue *extra = inputs + (MPSGraphOperationAttributes(op)[@"size"] == nil ? 2 : 1);
    if (!samplingFor(op, &inputs[0].type, &outputs[0].type, extra, axes, count, step, base, error))
        return NO;
    return resizePasses(encoder, op, NO, &inputs[0], &outputs[0], axes, count, step, base, error);
}

// Gradient inputs: the gradient, the forward input, then the scale and offset tensors.
static BOOL inferResizeGradient(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                                MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out = inputs[1];
    out.hostData = NULL;
    if (!imageIsFloat(inputs[0].dataType) || inputs[0].dataType != out.dataType)
        return imageFail(error, MPSGraphMakeError(@"resize gradient needs floating-point operands of one type"));
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeResizeGradient(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                                 NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                                 NSError **error)
{
    int axes[MPSGRAPH_MAX_RANK], count;
    float step[MPSGRAPH_MAX_RANK], base[MPSGRAPH_MAX_RANK];
    if (inputs[0].type.rank != outputs[0].type.rank)
        return imageFail(error, MPSGraphMakeError(@"resize gradient: ranks differ"));
    if (!resizeAxes(MPSGraphOperationAttributes(op)[@"layout"], outputs[0].type.rank, axes, &count, error))
        return NO;
    if (!samplingFor(op, &outputs[0].type, &inputs[0].type, inputs + 2, axes, count, step, base, error))
        return NO;
    return resizePasses(encoder, op, YES, &inputs[0], &outputs[0], axes, count, step, base, error);
}

// ---- grid sampling ----

// The sampled type: the source's, with the coordinates' height and width.
static BOOL sampledType(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, MPSGraphTypeInfo *out,
                        int *heightAxis, NSError **error)
{
    NSInteger layout = [MPSGraphOperationAttributes(op)[@"layout"] integerValue];
    if (layout != MPSGraphTensorNamedDataLayoutNCHW && layout != MPSGraphTensorNamedDataLayoutNHWC)
        return imageFail(error, MPSGraphMakeError(@"grid sampling supports the NCHW and NHWC layouts"));
    *heightAxis = layout == MPSGraphTensorNamedDataLayoutNCHW ? 2 : 1;
    *out = inputs[0];
    out->hostData = NULL;
    if (inputs[0].rank < 0 || inputs[1].rank < 0)
        return YES;
    if (inputs[0].rank != 4 || inputs[1].rank != 4 || (inputs[1].shape[3] >= 0 && inputs[1].shape[3] != 2))
        return imageFail(error, MPSGraphMakeError(@"grid sampling needs a rank-4 source and (N, H, W, 2) coordinates"));
    out->shape[*heightAxis] = inputs[1].shape[1];
    out->shape[*heightAxis + 1] = inputs[1].shape[2];
    return YES;
}

static BOOL inferSample(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out;
    int height;
    if (!imageIsFloat(inputs[0].dataType) || !imageIsFloat(inputs[1].dataType))
        return imageFail(error, MPSGraphMakeError(@"grid sampling needs floating-point operands"));
    if (!sampledType(op, inputs, &out, &height, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeSample(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    const MPSGraphTypeInfo *in = &inputs[0].type, *grid = &inputs[1].type;
    const MPSGraphTypeInfo *types[2] = { in, &outputs[0].type };
    MPSGraphSampleParams p;
    memset(&p, 0, sizeof(p));
    MPSGraphTypeInfo both[2] = { *in, *grid }, out;
    int height;
    if (!sampledType(op, both, &out, &height, error) || !imageCount(&outputs[0].type, &p.count, error))
        return NO;
    int channel = height == 2 ? 1 : 3;
    if (grid->shape[0] != in->shape[0])
        return imageFail(error, MPSGraphMakeError(@"grid sampling: batch sizes differ"));
    p.batch = (uint32_t)in->shape[0];
    p.channels = (uint32_t)in->shape[channel];
    p.inHeight = (uint32_t)in->shape[height];
    p.inWidth = (uint32_t)in->shape[height + 1];
    p.outHeight = (uint32_t)grid->shape[1];
    p.outWidth = (uint32_t)grid->shape[2];
    for (int i = 0; i < 2; i++) {
        uint32_t *stride = i == 0 ? p.xStride : p.yStride;
        int64_t packed[MPSGRAPH_MAX_RANK];
        MPSGraphPackedStrides(types[i], packed);
        stride[0] = (uint32_t)packed[0];
        stride[1] = (uint32_t)packed[channel];
        stride[2] = (uint32_t)packed[height];
        stride[3] = (uint32_t)packed[height + 1];
    }
    p.normalizeCoordinates = [attributes[@"normalize"] boolValue];
    p.relativeCoordinates = [attributes[@"relative"] boolValue];
    p.alignCorners = [attributes[@"align"] boolValue];
    p.paddingMode = (uint32_t)[attributes[@"padding"] integerValue];
    p.bilinear = [attributes[@"sampling"] integerValue] == MPSGraphResizeBilinear;
    p.rounding = (uint32_t)[attributes[@"rounding"] integerValue];
    p.constantValue = (float)[attributes[@"value"] doubleValue];
    if (p.paddingMode > MPSGraphPaddingModeClampToEdge && p.paddingMode != MPSGraphPaddingModeZero)
        return imageFail(error, MPSGraphMakeError(@"grid sampling does not support this padding mode"));
    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLSample(in->dataType, grid->dataType), "mpsgraph_sample",
                                   bindings, 3, &p, sizeof(p), p.count, error);
}

// ---- stencil ----

static int64_t shapeEntry(MPSShape *shape, NSUInteger i, int64_t fallback)
{
    return i < shape.count ? [shape[i] longLongValue] : fallback;
}

// The window covers the four innermost dimensions of the source. Explicit offsets move the read
// position of the first window from the (padded) start of the input.
static BOOL stencilType(MPSGraphOperation *op, const MPSGraphTypeInfo *x, const MPSGraphTypeInfo *w,
                        MPSGraphStencilParams *p, MPSGraphTypeInfo *out, NSError **error)
{
    MPSGraphStencilOpDescriptor *d = MPSGraphOperationAttributes(op)[@"descriptor"];
    if (x->rank < 4 || w->rank != 4)
        return imageFail(error, MPSGraphMakeError(@"stencil needs a source of rank 4 or more and rank-4 weights"));
    memset(p, 0, sizeof(*p));
    *out = *x;
    out->hostData = NULL;
    NSInteger style = (NSInteger)d.paddingStyle;
    BOOL offsets = style == MPSGraphPaddingStyleExplicitOffset;
    for (int i = 0; i < 4; i++) {
        int axis = x->rank - 4 + i;
        int64_t dilation = shapeEntry(d.dilationRates, i, 1), stride = shapeEntry(d.strides, i, 1);
        int64_t length, padLo;
        if (!imageWindow(x->shape[axis], w->shape[i], stride, dilation, offsets ? MPSGraphPaddingStyleExplicit : style,
                         shapeEntry(d.explicitPadding, 2 * i, 0), shapeEntry(d.explicitPadding, 2 * i + 1, 0), NO,
                         &length, &padLo, error))
            return NO;
        out->shape[axis] = length;
        p->inShape[i] = (uint32_t)x->shape[axis];
        p->outShape[i] = (uint32_t)length;
        p->weightShape[i] = (uint32_t)w->shape[i];
        p->stride[i] = (uint32_t)stride;
        p->dilation[i] = (uint32_t)dilation;
        p->start[i] = (int32_t)(-padLo + (offsets ? shapeEntry(d.offsets, i, 0) : 0));
    }
    p->reduction = (uint32_t)d.reductionMode;
    p->boundary = (uint32_t)d.boundaryMode;
    p->constantValue = d.paddingConstant;
    return YES;
}

static BOOL inferStencil(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out = MPSGraphTypeMake(inputs[0].dataType, -1, NULL);
    MPSGraphStencilParams p;
    if (!imageIsFloat(inputs[0].dataType) || inputs[1].dataType != inputs[0].dataType)
        return imageFail(error, MPSGraphMakeError(@"stencil needs floating-point operands of one type"));
    if (MPSGraphTypeElementCount(&inputs[0]) >= 0 && MPSGraphTypeElementCount(&inputs[1]) >= 0
        && !stencilType(op, &inputs[0], &inputs[1], &p, &out, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeStencil(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                          NSError **error)
{
    MPSGraphStencilParams p;
    MPSGraphTypeInfo out;
    if (!stencilType(op, &inputs[0].type, &inputs[1].type, &p, &out, error) || !imageCount(&out, &p.count, error))
        return NO;
    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLStencil(inputs[0].type.dataType), "mpsgraph_stencil",
                                   bindings, 3, &p, sizeof(p), p.count, error);
}

// ---- space to depth and to batch ----

typedef struct SpaceKind {
    BOOL toSpace; // depthToSpace and batchToSpace spread the blocks out again
    BOOL depth;   // the two-dimensional depth forms, whose axes are separate arguments
} SpaceKind;

static const SpaceKind kSpaceToDepth = { NO, YES }, kDepthToSpace = { YES, YES },
                       kSpaceToBatch = { NO, NO }, kBatchToSpace = { YES, NO };

// The block description: the axis blocks move to or from, and the spatial axes (slowest first)
// with their block lengths.
typedef struct SpaceBlocks {
    int32_t axis;
    int count;
    int32_t spatial[MPSGRAPH_MAX_RANK];
    int64_t block[MPSGRAPH_MAX_RANK];
    int64_t product;
} SpaceBlocks;

static BOOL spaceBlocks(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        SpaceBlocks *b, BOOL *known, NSError **error)
{
    const SpaceKind *kind = MPSGraphOperationKernel(op)->data;
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    NSInteger axis;
    NSInteger spatial[MPSGRAPH_MAX_RANK];
    int64_t block[MPSGRAPH_MAX_RANK];
    int count = 0, blocks = 0;
    *known = NO;
    memset(b, 0, sizeof(*b));
    if (kind->depth) {
        // width, height and depth axes: constants, or scalar tensors
        NSArray<NSNumber *> *constant = attributes[@"axes"];
        int64_t axes[3];
        if (constant != nil) {
            for (int i = 0; i < 3; i++)
                axes[i] = [constant[i] longLongValue];
        } else {
            for (int i = 0; i < 3; i++) {
                NSUInteger n;
                if (inputs[1 + i].hostData == NULL)
                    return YES;
                if (!MPSGraphReadHostIntegers(&inputs[1 + i], &axes[i], 1, &n, error))
                    return NO;
            }
        }
        axis = (NSInteger)axes[2];
        spatial[0] = (NSInteger)axes[1];
        spatial[1] = (NSInteger)axes[0];
        block[0] = block[1] = [attributes[@"blockSize"] longLongValue];
        count = blocks = 2;
    } else if (attributes[@"spatialAxes"] != nil) {
        NSArray<NSNumber *> *axes = attributes[@"spatialAxes"], *dims = attributes[@"blockDimensions"];
        if (axes.count > MPSGRAPH_MAX_RANK || dims.count > MPSGRAPH_MAX_RANK)
            return imageFail(error, MPSGraphMakeError(@"too many spatial axes"));
        for (NSUInteger i = 0; i < axes.count; i++)
            spatial[i] = axes[i].integerValue;
        for (NSUInteger i = 0; i < dims.count; i++)
            block[i] = dims[i].longLongValue;
        count = (int)axes.count;
        blocks = (int)dims.count;
        axis = [attributes[@"batchAxis"] integerValue];
    } else {
        int64_t values[MPSGRAPH_MAX_RANK], batch;
        NSUInteger n, m;
        if (inputs[1].hostData == NULL || inputs[2].hostData == NULL || inputs[3].hostData == NULL)
            return YES;
        if (!MPSGraphReadHostIntegers(&inputs[1], values, MPSGRAPH_MAX_RANK, &n, error)
            || !MPSGraphReadHostIntegers(&inputs[2], &batch, 1, &m, error))
            return NO;
        for (NSUInteger i = 0; i < n; i++)
            spatial[i] = (NSInteger)values[i];
        if (!MPSGraphReadHostIntegers(&inputs[3], block, MPSGRAPH_MAX_RANK, &m, error))
            return NO;
        count = (int)n;
        blocks = (int)m;
        axis = (NSInteger)batch;
    }
    if (inputs[0].rank < 0)
        return YES;
    if (count != blocks)
        return imageFail(error, MPSGraphMakeError(@"one block length is needed per spatial axis"));
    if (!MPSGraphNormalizeAxis(axis, inputs[0].rank, &b->axis, error))
        return NO;
    b->count = count;
    b->product = 1;
    for (int i = 0; i < count; i++) {
        if (!MPSGraphNormalizeAxis(spatial[i], inputs[0].rank, &b->spatial[i], error))
            return NO;
        if (b->spatial[i] == b->axis || block[i] < 1)
            return imageFail(error, MPSGraphMakeError(@"invalid spatial axis or block length"));
        for (int j = 0; j < i; j++) {
            if (b->spatial[j] == b->spatial[i])
                return imageFail(error, MPSGraphMakeError(@"a spatial axis is repeated"));
        }
        b->block[i] = block[i];
        b->product *= block[i];
    }
    if (inputs[0].rank + count > MPSGRAPH_MAX_RANK)
        return imageFail(error, MPSGraphMakeError(@"rank too large"));
    *known = YES;
    return YES;
}

static BOOL spaceType(MPSGraphOperation *op, const MPSGraphTypeInfo *in, const SpaceBlocks *b,
                      MPSGraphTypeInfo *out, NSError **error)
{
    const SpaceKind *kind = MPSGraphOperationKernel(op)->data;
    *out = *in;
    out->hostData = NULL;
    int64_t *moved = &out->shape[b->axis];
    if (*moved >= 0) {
        if (kind->toSpace) {
            if (*moved % b->product != 0)
                return imageFail(error, MPSGraphMakeError(@"the block dimension is not divisible by the block size"));
            *moved /= b->product;
        } else {
            *moved *= b->product;
        }
    }
    for (int i = 0; i < b->count; i++) {
        int64_t *s = &out->shape[b->spatial[i]];
        if (*s < 0)
            continue;
        if (kind->toSpace) {
            *s *= b->block[i];
        } else {
            if (*s % b->block[i] != 0)
                return imageFail(error, MPSGraphMakeError(@"a spatial dimension is not divisible by its block length"));
            *s /= b->block[i];
        }
    }
    return YES;
}

static BOOL inferSpace(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                       MPSGraphTypeList *outputs, NSError **error)
{
    SpaceBlocks b;
    BOOL known;
    MPSGraphTypeInfo out = MPSGraphTypeMake(inputs[0].dataType, -1, NULL);
    if (!spaceBlocks(op, inputs, inputCount, &b, &known, error))
        return NO;
    if (known && !spaceType(op, &inputs[0], &b, &out, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

// One strided copy over the result with each dimension that blocks move in or out of split into
// its two parts.
static BOOL encodeSpace(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const SpaceKind *kind = MPSGraphOperationKernel(op)->data;
    BOOL contiguous = [MPSGraphOperationAttributes(op)[@"pixelShuffle"] boolValue];
    const MPSGraphTypeInfo *in = &inputs[0].type, *out = &outputs[0].type;
    MPSGraphTypeInfo types[4];
    for (NSUInteger i = 0; i < inputCount && i < 4; i++)
        types[i] = inputs[i].type;
    SpaceBlocks b;
    BOOL known;
    if (!spaceBlocks(op, types, inputCount, &b, &known, error))
        return NO;
    if (!known)
        return imageFail(error, MPSGraphMakeError(@"the axes and block sizes are not known"));

    int64_t inStride[MPSGRAPH_MAX_RANK];
    MPSGraphPackedStrides(in, inStride);
    MPSGraphCopyParams p;
    memset(&p, 0, sizeof(p));
    if (!imageCount(out, &p.count, error))
        return NO;
    int rank = 0;
#define PART(length, stride) \
    do { p.shape[rank] = (uint32_t)(length); p.srcStride[rank] = (int32_t)(stride); rank++; } while (0)

    for (int d = 0; d < out->rank; d++) {
        int spatial = -1;
        for (int i = 0; i < b.count; i++) {
            if (b.spatial[i] == d)
                spatial = i;
        }
        if (kind->toSpace) {
            if (spatial >= 0) {
                // the block coordinate is part of the input's block dimension
                int64_t weight = 1;
                for (int j = spatial + 1; j < b.count; j++)
                    weight *= b.block[j];
                if (!contiguous)
                    weight *= out->shape[b.axis];
                PART(in->shape[d], inStride[d]);
                PART(b.block[spatial], inStride[b.axis] * weight);
            } else if (d == b.axis) {
                PART(out->shape[d], inStride[d] * (contiguous ? b.product : 1));
            } else {
                PART(out->shape[d], inStride[d]);
            }
        } else if (d == b.axis) {
            // the block axes join the original one, after it when each block is contiguous
            if (contiguous)
                PART(in->shape[d], inStride[d]);
            for (int i = 0; i < b.count; i++)
                PART(b.block[i], inStride[b.spatial[i]]);
            if (!contiguous)
                PART(in->shape[d], inStride[d]);
        } else if (spatial >= 0) {
            PART(out->shape[d], inStride[d] * b.block[spatial]);
        } else {
            PART(out->shape[d], inStride[d]);
        }
    }
#undef PART
    p.rank = (uint32_t)rank;
    int64_t stride = 1;
    for (int d = rank; d > 0; d--) {
        p.dstStride[d - 1] = (int32_t)stride;
        stride *= p.shape[d - 1];
    }
    if ((uint64_t)stride != p.count)
        return imageFail(error, MPSGraphMakeError(@"rank too large"));
    return MPSGraphEncodeStridedCopy(encoder, &inputs[0], &outputs[0], &p, error);
}

static const MPSGraphKernel kSpatialKernels[] = {
    { "padTensor", 0, inferPad, encodePad, NULL, NULL },
    { "padGradient", 0, inferPadGradient, encodePadGradient, NULL, NULL },
    { "resize", 0, inferResize, encodeResize, NULL, NULL },
    { "resizeGradient", 0, inferResizeGradient, encodeResizeGradient, NULL, NULL },
    { "sampleGrid", 0, inferSample, encodeSample, NULL, NULL },
    { "stencil", 0, inferStencil, encodeStencil, NULL, NULL },
    { "spaceToDepth", 0, inferSpace, encodeSpace, NULL, &kSpaceToDepth },
    { "depthToSpace", 0, inferSpace, encodeSpace, NULL, &kDepthToSpace },
    { "spaceToBatch", 0, inferSpace, encodeSpace, NULL, &kSpaceToBatch },
    { "batchToSpace", 0, inferSpace, encodeSpace, NULL, &kBatchToSpace },
};
MPSGRAPH_REGISTER_KERNELS(kSpatialKernels)

// ---- descriptor ----

@implementation MPSGraphStencilOpDescriptor

@synthesize reductionMode = _reductionMode, offsets = _offsets, strides = _strides, dilationRates = _dilationRates,
    explicitPadding = _explicitPadding, boundaryMode = _boundaryMode, paddingStyle = _paddingStyle,
    paddingConstant = _paddingConstant;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _reductionMode = MPSGraphReductionModeSum;
        _offsets = [@[ @0, @0, @0, @0 ] copy];
        _strides = [@[ @1, @1, @1, @1 ] copy];
        _dilationRates = [@[ @1, @1, @1, @1 ] copy];
        _explicitPadding = [@[ @0, @0, @0, @0, @0, @0, @0, @0 ] copy];
        _boundaryMode = MPSGraphPaddingModeZero;
        _paddingStyle = MPSGraphPaddingStyleExplicit;
    }
    return self;
}

- (void)dealloc
{
    [_offsets release];
    [_strides release];
    [_dilationRates release];
    [_explicitPadding release];
    [super dealloc];
}

+ (instancetype)descriptorWithExplicitPadding:(MPSShape *)explicitPadding
{
    MPSGraphStencilOpDescriptor *d = [[[self alloc] init] autorelease];
    d.explicitPadding = explicitPadding;
    return d;
}

+ (instancetype)descriptorWithOffsets:(MPSShape *)offsets explicitPadding:(MPSShape *)explicitPadding
{
    MPSGraphStencilOpDescriptor *d = [self descriptorWithExplicitPadding:explicitPadding];
    d.offsets = offsets;
    d.paddingStyle = MPSGraphPaddingStyleExplicitOffset;
    return d;
}

+ (instancetype)descriptorWithPaddingStyle:(MPSGraphPaddingStyle)paddingStyle
{
    MPSGraphStencilOpDescriptor *d = [[[self alloc] init] autorelease];
    d.paddingStyle = paddingStyle;
    return d;
}

+ (instancetype)descriptorWithReductionMode:(MPSGraphReductionMode)reductionMode offsets:(MPSShape *)offsets
                                    strides:(MPSShape *)strides dilationRates:(MPSShape *)dilationRates
                            explicitPadding:(MPSShape *)explicitPadding
                               boundaryMode:(MPSGraphPaddingMode)boundaryMode
                               paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                            paddingConstant:(float)paddingConstant
{
    MPSGraphStencilOpDescriptor *d = [[[self alloc] init] autorelease];
    d.reductionMode = reductionMode;
    d.offsets = offsets;
    d.strides = strides;
    d.dilationRates = dilationRates;
    d.explicitPadding = explicitPadding;
    d.boundaryMode = boundaryMode;
    d.paddingStyle = paddingStyle;
    d.paddingConstant = paddingConstant;
    return d;
}

- (instancetype)copyWithZone:(NSZone *)zone
{
    MPSGraphStencilOpDescriptor *c = [[[self class] allocWithZone:zone] init];
    if (c != nil) {
        c.reductionMode = _reductionMode;
        c.offsets = _offsets;
        c.strides = _strides;
        c.dilationRates = _dilationRates;
        c.explicitPadding = _explicitPadding;
        c.boundaryMode = _boundaryMode;
        c.paddingStyle = _paddingStyle;
        c.paddingConstant = _paddingConstant;
    }
    return c;
}

@end

// ---- graph methods ----

@implementation MPSGraph (PaddingOps)

- (MPSGraphTensor *)padTensor:(MPSGraphTensor *)tensor withPaddingMode:(MPSGraphPaddingMode)paddingMode
                  leftPadding:(MPSShape *)leftPadding rightPadding:(MPSShape *)rightPadding
                constantValue:(double)constantValue name:(NSString *)name
{
    return [self _tensorWithKernel:"padTensor" inputs:@[ tensor ]
                        attributes:@{ @"mode": @(paddingMode), @"left": [[leftPadding copy] autorelease],
                                      @"right": [[rightPadding copy] autorelease], @"value": @(constantValue) }
                              name:name];
}

- (MPSGraphTensor *)padGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)sourceTensor paddingMode:(MPSGraphPaddingMode)paddingMode
    leftPadding:(MPSShape *)leftPadding rightPadding:(MPSShape *)rightPadding name:(NSString *)name
{
    return [self _tensorWithKernel:"padGradient" inputs:@[ incomingGradientTensor, sourceTensor ]
                        attributes:@{ @"mode": @(paddingMode), @"left": [[leftPadding copy] autorelease],
                                      @"right": [[rightPadding copy] autorelease] }
                              name:name];
}

@end

// size nil: the second input is the size tensor. extra: the scale and offset tensors.
static MPSGraphTensor *resize(MPSGraph *graph, MPSGraphTensor *image, MPSShape *size, MPSGraphTensor *sizeTensor,
                              NSArray<MPSGraphTensor *> *extra, MPSGraphResizeMode mode, NSInteger rounding,
                              ResizeVariant variant, BOOL center, BOOL align, NSNumber *layout, NSString *name)
{
    NSMutableArray *inputs = [NSMutableArray arrayWithObject:image];
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:
        @{ @"mode": @(mode), @"rounding": @(rounding), @"variant": @(variant), @"center": @(center),
           @"align": @(align) }];
    if (size != nil)
        attributes[@"size"] = [[size copy] autorelease];
    else
        [inputs addObject:sizeTensor];
    if (extra != nil)
        [inputs addObjectsFromArray:extra];
    if (layout != nil)
        attributes[@"layout"] = layout;
    return [graph _tensorWithKernel:"resize" inputs:inputs attributes:attributes name:name];
}

static MPSGraphTensor *resizeGradient(MPSGraph *graph, MPSGraphTensor *gradient, MPSGraphTensor *input,
                                      NSArray<MPSGraphTensor *> *extra, MPSGraphResizeMode mode, NSInteger rounding,
                                      ResizeVariant variant, BOOL center, BOOL align, NSNumber *layout,
                                      NSString *name)
{
    NSMutableArray *inputs = [NSMutableArray arrayWithObjects:gradient, input, nil];
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:
        @{ @"mode": @(mode), @"rounding": @(rounding), @"variant": @(variant), @"center": @(center),
           @"align": @(align) }];
    if (extra != nil)
        [inputs addObjectsFromArray:extra];
    if (layout != nil)
        attributes[@"layout"] = layout;
    return [graph _tensorWithKernel:"resizeGradient" inputs:inputs attributes:attributes name:name];
}

#define ROUND_DEFAULT MPSGraphResizeNearestRoundingModeRoundPreferCeil
#define LAYOUT(l) @((NSUInteger)(l))

@implementation MPSGraph (ResizeOps)

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor size:(MPSShape *)size mode:(MPSGraphResizeMode)mode
                    centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners
                          layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, size, nil, nil, mode, ROUND_DEFAULT, ResizeAligned, centerResult, alignCorners,
                  LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                            mode:(MPSGraphResizeMode)mode centerResult:(BOOL)centerResult
                    alignCorners:(BOOL)alignCorners layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, mode, ROUND_DEFAULT, ResizeAligned, centerResult, alignCorners,
                  LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                            mode:(MPSGraphResizeMode)mode centerResult:(BOOL)centerResult
                    alignCorners:(BOOL)alignCorners name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, mode, ROUND_DEFAULT, ResizeAligned, centerResult, alignCorners,
                  nil, name);
}

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
               scaleOffsetTensor:(MPSGraphTensor *)scaleOffset mode:(MPSGraphResizeMode)mode
                          layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scaleOffset ], mode, ROUND_DEFAULT, ResizeScaleOffset, NO, NO,
                  LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                     scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                            mode:(MPSGraphResizeMode)mode name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scale, offset ], mode, ROUND_DEFAULT, ResizeScaleAndOffset, NO, NO,
                  nil, name);
}

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                        mode:(MPSGraphResizeMode)mode centerResult:(BOOL)centerResult
                                alignCorners:(BOOL)alignCorners layout:(MPSGraphTensorNamedDataLayout)layout
                                        name:(NSString *)name
{
    return resizeGradient(self, gradient, input, nil, mode, ROUND_DEFAULT, ResizeAligned, centerResult, alignCorners,
                          LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                 scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                                        mode:(MPSGraphResizeMode)mode name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scale, offset ], mode, ROUND_DEFAULT, ResizeScaleAndOffset, NO, NO,
                          nil, name);
}

- (MPSGraphTensor *)resizeWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                           scaleOffsetTensor:(MPSGraphTensor *)scaleOffset mode:(MPSGraphResizeMode)mode
                                      layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scaleOffset ], mode, ROUND_DEFAULT, ResizeScaleOffset, NO, NO,
                          LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                                centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners
                                      layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, MPSGraphResizeBilinear, ROUND_DEFAULT, ResizeAligned,
                  centerResult, alignCorners, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                                centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, MPSGraphResizeBilinear, ROUND_DEFAULT, ResizeAligned,
                  centerResult, alignCorners, nil, name);
}

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                           scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                      layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scaleOffset ], MPSGraphResizeBilinear, ROUND_DEFAULT,
                  ResizeScaleOffset, NO, NO, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeBilinearWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                                 scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                                        name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scale, offset ], MPSGraphResizeBilinear, ROUND_DEFAULT,
                  ResizeScaleAndOffset, NO, NO, nil, name);
}

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                        centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners
                                              layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resizeGradient(self, gradient, input, nil, MPSGraphResizeBilinear, ROUND_DEFAULT, ResizeAligned,
                          centerResult, alignCorners, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                         scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                                                name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scale, offset ], MPSGraphResizeBilinear, ROUND_DEFAULT,
                          ResizeScaleAndOffset, NO, NO, nil, name);
}

- (MPSGraphTensor *)resizeBilinearWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                   scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                              layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scaleOffset ], MPSGraphResizeBilinear, ROUND_DEFAULT,
                          ResizeScaleOffset, NO, NO, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                               centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners
                                     layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, MPSGraphResizeNearest, nearestRoundingMode, ResizeAligned,
                  centerResult, alignCorners, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                               centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, nil, MPSGraphResizeNearest, nearestRoundingMode, ResizeAligned,
                  centerResult, alignCorners, nil, name);
}

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                          scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                     layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scaleOffset ], MPSGraphResizeNearest, nearestRoundingMode,
                  ResizeScaleOffset, NO, NO, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeNearestWithTensor:(MPSGraphTensor *)imagesTensor sizeTensor:(MPSGraphTensor *)size
                                scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                        nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                       name:(NSString *)name
{
    return resize(self, imagesTensor, nil, size, @[ scale, offset ], MPSGraphResizeNearest, nearestRoundingMode,
                  ResizeScaleAndOffset, NO, NO, nil, name);
}

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                       centerResult:(BOOL)centerResult alignCorners:(BOOL)alignCorners
                                             layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resizeGradient(self, gradient, input, nil, MPSGraphResizeNearest, nearestRoundingMode, ResizeAligned,
                          centerResult, alignCorners, LAYOUT(layout), name);
}

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                        scaleTensor:(MPSGraphTensor *)scale offsetTensor:(MPSGraphTensor *)offset
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                               name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scale, offset ], MPSGraphResizeNearest, nearestRoundingMode,
                          ResizeScaleAndOffset, NO, NO, nil, name);
}

- (MPSGraphTensor *)resizeNearestWithGradientTensor:(MPSGraphTensor *)gradient input:(MPSGraphTensor *)input
                                  scaleOffsetTensor:(MPSGraphTensor *)scaleOffset
                                nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode
                                             layout:(MPSGraphTensorNamedDataLayout)layout name:(NSString *)name
{
    return resizeGradient(self, gradient, input, @[ scaleOffset ], MPSGraphResizeNearest, nearestRoundingMode,
                          ResizeScaleOffset, NO, NO, LAYOUT(layout), name);
}

@end

static MPSGraphTensor *sampleGrid(MPSGraph *graph, MPSGraphTensor *source, MPSGraphTensor *coordinates,
                                  MPSGraphTensorNamedDataLayout layout, BOOL normalize, BOOL relative, BOOL align,
                                  MPSGraphPaddingMode padding, MPSGraphResizeMode sampling, NSInteger rounding,
                                  double value, NSString *name)
{
    return [graph _tensorWithKernel:"sampleGrid" inputs:@[ source, coordinates ]
                         attributes:@{ @"layout": @((NSInteger)layout), @"normalize": @(normalize),
                                       @"relative": @(relative), @"align": @(align), @"padding": @(padding),
                                       @"sampling": @(sampling), @"rounding": @(rounding), @"value": @(value) }
                               name:name];
}

@implementation MPSGraph (SampleGridOps)

- (MPSGraphTensor *)sampleGridWithSourceTensor:(MPSGraphTensor *)source coordinateTensor:(MPSGraphTensor *)coordinates
    layout:(MPSGraphTensorNamedDataLayout)layout normalizeCoordinates:(BOOL)normalizeCoordinates
    relativeCoordinates:(BOOL)relativeCoordinates alignCorners:(BOOL)alignCorners
    paddingMode:(MPSGraphPaddingMode)paddingMode
    nearestRoundingMode:(MPSGraphResizeNearestRoundingMode)nearestRoundingMode constantValue:(double)constantValue
    name:(NSString *)name
{
    return sampleGrid(self, source, coordinates, layout, normalizeCoordinates, relativeCoordinates, alignCorners,
                      paddingMode, MPSGraphResizeNearest, nearestRoundingMode, constantValue, name);
}

- (MPSGraphTensor *)sampleGridWithSourceTensor:(MPSGraphTensor *)source coordinateTensor:(MPSGraphTensor *)coordinates
    layout:(MPSGraphTensorNamedDataLayout)layout normalizeCoordinates:(BOOL)normalizeCoordinates
    relativeCoordinates:(BOOL)relativeCoordinates alignCorners:(BOOL)alignCorners
    paddingMode:(MPSGraphPaddingMode)paddingMode samplingMode:(MPSGraphResizeMode)samplingMode
    constantValue:(double)constantValue name:(NSString *)name
{
    return sampleGrid(self, source, coordinates, layout, normalizeCoordinates, relativeCoordinates, alignCorners,
                      paddingMode, samplingMode, ROUND_DEFAULT, constantValue, name);
}

@end

@implementation MPSGraph (StencilOps)

- (MPSGraphTensor *)stencilWithSourceTensor:(MPSGraphTensor *)source weightsTensor:(MPSGraphTensor *)weights
                                 descriptor:(MPSGraphStencilOpDescriptor *)descriptor name:(NSString *)name
{
    return [self _tensorWithKernel:"stencil" inputs:@[ source, weights ]
                        attributes:@{ @"descriptor": [[descriptor copy] autorelease] } name:name];
}

@end

static MPSGraphTensor *spaceDepth(MPSGraph *graph, const char *kernel, MPSGraphTensor *tensor, NSArray *axes,
                                  NSArray<MPSGraphTensor *> *axisTensors, NSUInteger blockSize, BOOL pixelShuffle,
                                  NSString *name)
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:
        @{ @"blockSize": @(blockSize), @"pixelShuffle": @(pixelShuffle) }];
    NSMutableArray *inputs = [NSMutableArray arrayWithObject:tensor];
    if (axes != nil)
        attributes[@"axes"] = axes;
    else
        [inputs addObjectsFromArray:axisTensors];
    return [graph _tensorWithKernel:kernel inputs:inputs attributes:attributes name:name];
}

@implementation MPSGraph (SpatialLayoutOps)

#define DEPTH_METHODS(selector, kernel) \
- (MPSGraphTensor *)selector##Tensor:(MPSGraphTensor *)tensor widthAxis:(NSUInteger)widthAxis \
    heightAxis:(NSUInteger)heightAxis depthAxis:(NSUInteger)depthAxis blockSize:(NSUInteger)blockSize \
    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder name:(NSString *)name \
{ \
    return spaceDepth(self, kernel, tensor, @[ @(widthAxis), @(heightAxis), @(depthAxis) ], nil, blockSize, \
                      usePixelShuffleOrder, name); \
} \
- (MPSGraphTensor *)selector##Tensor:(MPSGraphTensor *)tensor widthAxisTensor:(MPSGraphTensor *)widthAxisTensor \
    heightAxisTensor:(MPSGraphTensor *)heightAxisTensor depthAxisTensor:(MPSGraphTensor *)depthAxisTensor \
    blockSize:(NSUInteger)blockSize usePixelShuffleOrder:(BOOL)usePixelShuffleOrder name:(NSString *)name \
{ \
    return spaceDepth(self, kernel, tensor, nil, @[ widthAxisTensor, heightAxisTensor, depthAxisTensor ], blockSize, \
                      usePixelShuffleOrder, name); \
}

DEPTH_METHODS(spaceToDepth2D, "spaceToDepth")
DEPTH_METHODS(depthToSpace2D, "depthToSpace")

#define BATCH_METHODS(selector, kernel) \
- (MPSGraphTensor *)selector##Tensor:(MPSGraphTensor *)tensor spatialAxes:(NSArray<NSNumber *> *)spatialAxes \
    batchAxis:(NSInteger)batchAxis blockDimensions:(NSArray<NSNumber *> *)blockDimensions \
    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder name:(NSString *)name \
{ \
    return [self _tensorWithKernel:kernel inputs:@[ tensor ] \
                        attributes:@{ @"spatialAxes": [[spatialAxes copy] autorelease], @"batchAxis": @(batchAxis), \
                                      @"blockDimensions": [[blockDimensions copy] autorelease], \
                                      @"pixelShuffle": @(usePixelShuffleOrder) } \
                              name:name]; \
} \
- (MPSGraphTensor *)selector##Tensor:(MPSGraphTensor *)tensor spatialAxesTensor:(MPSGraphTensor *)spatialAxesTensor \
    batchAxisTensor:(MPSGraphTensor *)batchAxisTensor blockDimensionsTensor:(MPSGraphTensor *)blockDimensionsTensor \
    usePixelShuffleOrder:(BOOL)usePixelShuffleOrder name:(NSString *)name \
{ \
    return [self _tensorWithKernel:kernel \
                            inputs:@[ tensor, spatialAxesTensor, batchAxisTensor, blockDimensionsTensor ] \
                        attributes:@{ @"pixelShuffle": @(usePixelShuffleOrder) } name:name]; \
}

BATCH_METHODS(spaceToBatch, "spaceToBatch")
BATCH_METHODS(batchToSpace, "batchToSpace")

@end

#pragma clang diagnostic pop
