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

// MPSGraphConvolutionOps, MPSGraphConvolutionTransposeOps and MPSGraphDepthwiseConvolutionOps.
// All of them are one convolution geometry read in three directions (the forward sum, the gradient
// with respect to the data, which is also the transposed convolution, and the gradient with
// respect to the weights), so they share one kernel. Data and weights layouts only change the
// element strides the kernel uses.
//
// Weights of a convolution are [output, input / groups, height, width] in OIHW terms; those of a
// depthwise convolution are [channel multiplier, input channel, height, width], and output channel
// c * M + m takes input channel c (the 3D depthwise weights have one filter per input channel).

#import "MPSGraphImageSupport.h"
#import <MetalPerformanceShadersGraph/MPSGraphConvolutionOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphConvolutionTransposeOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphDepthwiseConvolutionOps.h>

#include <string.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

// The geometry of an operation, independent of the descriptor class it came from. The spatial
// arrays are (z, y, x); 2D convolutions have z length 1.
__attribute__((visibility("hidden")))
@interface MPSGraphConvolutionGeometry : NSObject
{
@public
    int spatial;        // 2 or 3
    BOOL depthwise;
    NSInteger groups;
    NSInteger style;
    int64_t stride[3], dilation[3], padLo[3], padHi[3];
    // axis of batch, channel and spatial dimensions of the data tensors
    int dataAxis[5];
    // axis of output, input and spatial dimensions of the weights
    int weightAxis[5];
    // 3D depthwise: channelDimensionIndex instead of a data layout (0: unused)
    int channelIndex;
}
@end

@implementation MPSGraphConvolutionGeometry
@end

static BOOL setDataLayout(MPSGraphConvolutionGeometry *g, MPSGraphTensorNamedDataLayout layout, NSError **error)
{
    static const int nchw[5] = { 0, 1, -1, 2, 3 }, nhwc[5] = { 0, 3, -1, 1, 2 };
    static const int ncdhw[5] = { 0, 1, 2, 3, 4 }, ndhwc[5] = { 0, 4, 1, 2, 3 };
    const int *axes = NULL;
    if (g->spatial == 2 && layout == MPSGraphTensorNamedDataLayoutNCHW) axes = nchw;
    if (g->spatial == 2 && layout == MPSGraphTensorNamedDataLayoutNHWC) axes = nhwc;
    if (g->spatial == 3 && layout == MPSGraphTensorNamedDataLayoutNCDHW) axes = ncdhw;
    if (g->spatial == 3 && layout == MPSGraphTensorNamedDataLayoutNDHWC) axes = ndhwc;
    if (axes == NULL)
        return imageFail(error, MPSGraphMakeError(@"data layout %lu is not valid for this convolution", (unsigned long)layout));
    memcpy(g->dataAxis, axes, sizeof(g->dataAxis));
    return YES;
}

static BOOL setWeightsLayout(MPSGraphConvolutionGeometry *g, MPSGraphTensorNamedDataLayout layout, NSError **error)
{
    static const int oihw[5] = { 0, 1, -1, 2, 3 }, hwio[5] = { 3, 2, -1, 0, 1 };
    static const int oidhw[5] = { 0, 1, 2, 3, 4 }, dhwio[5] = { 4, 3, 0, 1, 2 };
    const int *axes = NULL;
    if (g->spatial == 2 && layout == MPSGraphTensorNamedDataLayoutOIHW) axes = oihw;
    if (g->spatial == 2 && layout == MPSGraphTensorNamedDataLayoutHWIO) axes = hwio;
    if (g->spatial == 3 && layout == MPSGraphTensorNamedDataLayoutOIDHW) axes = oidhw;
    if (g->spatial == 3 && layout == MPSGraphTensorNamedDataLayoutDHWIO) axes = dhwio;
    if (axes == NULL)
        return imageFail(error, MPSGraphMakeError(@"weights layout %lu is not valid for this convolution", (unsigned long)layout));
    memcpy(g->weightAxis, axes, sizeof(g->weightAxis));
    return YES;
}

static MPSGraphConvolutionGeometry *newGeometry(int spatial, BOOL depthwise)
{
    MPSGraphConvolutionGeometry *g = [[[MPSGraphConvolutionGeometry alloc] init] autorelease];
    g->spatial = spatial;
    g->depthwise = depthwise;
    g->groups = 1;
    for (int i = 0; i < 3; i++)
        g->stride[i] = g->dilation[i] = 1;
    return g;
}

// A descriptor's values; an invalid layout leaves dataAxis[1] == 0 and the operation reports it.
static MPSGraphConvolutionGeometry *geometry2D(MPSGraphConvolution2DOpDescriptor *d)
{
    MPSGraphConvolutionGeometry *g = newGeometry(2, NO);
    g->groups = (NSInteger)d.groups;
    g->style = (NSInteger)d.paddingStyle;
    g->stride[1] = (int64_t)d.strideInY;
    g->stride[2] = (int64_t)d.strideInX;
    g->dilation[1] = (int64_t)d.dilationRateInY;
    g->dilation[2] = (int64_t)d.dilationRateInX;
    g->padLo[1] = (int64_t)d.paddingTop;
    g->padHi[1] = (int64_t)d.paddingBottom;
    g->padLo[2] = (int64_t)d.paddingLeft;
    g->padHi[2] = (int64_t)d.paddingRight;
    setDataLayout(g, d.dataLayout, NULL);
    setWeightsLayout(g, d.weightsLayout, NULL);
    return g;
}

static MPSGraphConvolutionGeometry *geometry3D(MPSGraphConvolution3DOpDescriptor *d)
{
    MPSGraphConvolutionGeometry *g = newGeometry(3, NO);
    g->groups = (NSInteger)d.groups;
    g->style = (NSInteger)d.paddingStyle;
    g->stride[0] = (int64_t)d.strideInZ;
    g->stride[1] = (int64_t)d.strideInY;
    g->stride[2] = (int64_t)d.strideInX;
    g->dilation[0] = (int64_t)d.dilationRateInZ;
    g->dilation[1] = (int64_t)d.dilationRateInY;
    g->dilation[2] = (int64_t)d.dilationRateInX;
    g->padLo[0] = (int64_t)d.paddingFront;
    g->padHi[0] = (int64_t)d.paddingBack;
    g->padLo[1] = (int64_t)d.paddingTop;
    g->padHi[1] = (int64_t)d.paddingBottom;
    g->padLo[2] = (int64_t)d.paddingLeft;
    g->padHi[2] = (int64_t)d.paddingRight;
    setDataLayout(g, d.dataLayout, NULL);
    setWeightsLayout(g, d.weightsLayout, NULL);
    return g;
}

static MPSGraphConvolutionGeometry *geometryDepthwise2D(MPSGraphDepthwiseConvolution2DOpDescriptor *d)
{
    MPSGraphConvolutionGeometry *g = newGeometry(2, YES);
    g->style = (NSInteger)d.paddingStyle;
    g->stride[1] = (int64_t)d.strideInY;
    g->stride[2] = (int64_t)d.strideInX;
    g->dilation[1] = (int64_t)d.dilationRateInY;
    g->dilation[2] = (int64_t)d.dilationRateInX;
    g->padLo[1] = (int64_t)d.paddingTop;
    g->padHi[1] = (int64_t)d.paddingBottom;
    g->padLo[2] = (int64_t)d.paddingLeft;
    g->padHi[2] = (int64_t)d.paddingRight;
    setDataLayout(g, d.dataLayout, NULL);
    setWeightsLayout(g, d.weightsLayout, NULL);
    return g;
}

static MPSGraphConvolutionGeometry *geometryDepthwise3D(MPSGraphDepthwiseConvolution3DOpDescriptor *d)
{
    MPSGraphConvolutionGeometry *g = newGeometry(3, YES);
    g->style = (NSInteger)d.paddingStyle;
    g->channelIndex = (int)d.channelDimensionIndex;
    for (NSUInteger i = 0; i < 3; i++) {
        g->stride[i] = i < d.strides.count ? [d.strides[i] longLongValue] : 1;
        g->dilation[i] = i < d.dilationRates.count ? [d.dilationRates[i] longLongValue] : 1;
        g->padLo[i] = 2 * i < d.paddingValues.count ? [d.paddingValues[2 * i] longLongValue] : 0;
        g->padHi[i] = 2 * i + 1 < d.paddingValues.count ? [d.paddingValues[2 * i + 1] longLongValue] : 0;
    }
    return g;
}

// A data tensor seen as (batch, channel, z, y, x): lengths and packed element strides.
typedef struct ConvData {
    int64_t batch, channels, size[3];
    uint32_t stride[5];
} ConvData;

typedef struct ConvWeights {
    int64_t out, in, size[3];
    uint32_t stride[5];
} ConvWeights;

static BOOL describeData(const MPSGraphConvolutionGeometry *g, const MPSGraphTypeInfo *type, ConvData *data,
                         NSError **error)
{
    int axes[5];
    int64_t strides[MPSGRAPH_MAX_RANK];
    int64_t batchStride;
    int64_t batch = 1;
    memcpy(axes, g->dataAxis, sizeof(axes));
    if (g->channelIndex != 0) {
        if (type->rank < 4 || g->channelIndex < -4 || g->channelIndex > -1)
            return imageFail(error, MPSGraphMakeError(@"3D depthwise convolution needs rank 4 or more and a channel index of -4 to -1"));
        int c = type->rank + g->channelIndex;
        axes[1] = c;
        for (int d = type->rank - 4, s = 2; d < type->rank; d++) {
            if (d != c)
                axes[s++] = d;
        }
        axes[0] = -1;
    } else if (type->rank != g->spatial + 2) {
        return imageFail(error, MPSGraphMakeError(@"convolution operands must have rank %d", g->spatial + 2));
    } else if (axes[1] == 0) {
        return imageFail(error, MPSGraphMakeError(@"unsupported convolution data layout"));
    }
    for (int d = 0; d < type->rank; d++) {
        if (type->shape[d] < 0)
            return imageFail(error, MPSGraphMakeError(@"convolution operand shape is not known"));
    }
    MPSGraphPackedStrides(type, strides);
    if (g->channelIndex != 0) {
        for (int d = 0; d < type->rank - 4; d++)
            batch *= type->shape[d];
        batchStride = 1;
        for (int d = type->rank - 4; d < type->rank; d++)
            batchStride *= type->shape[d];
    } else {
        batch = type->shape[axes[0]];
        batchStride = strides[axes[0]];
    }
    data->batch = batch;
    data->channels = type->shape[axes[1]];
    data->stride[0] = (uint32_t)batchStride;
    data->stride[1] = (uint32_t)strides[axes[1]];
    for (int k = 0; k < 3; k++) {
        data->size[k] = axes[k + 2] < 0 ? 1 : type->shape[axes[k + 2]];
        data->stride[k + 2] = axes[k + 2] < 0 ? 0 : (uint32_t)strides[axes[k + 2]];
    }
    return YES;
}

static BOOL describeWeights(const MPSGraphConvolutionGeometry *g, const MPSGraphTypeInfo *type, ConvWeights *w,
                            NSError **error)
{
    int axes[5];
    int64_t strides[MPSGRAPH_MAX_RANK];
    memcpy(axes, g->weightAxis, sizeof(axes));
    int rank = g->channelIndex != 0 ? 4 : g->spatial + 2;
    if (type->rank != rank)
        return imageFail(error, MPSGraphMakeError(@"convolution weights must have rank %d", rank));
    for (int d = 0; d < rank; d++) {
        if (type->shape[d] < 0)
            return imageFail(error, MPSGraphMakeError(@"convolution weights shape is not known"));
    }
    MPSGraphPackedStrides(type, strides);
    if (g->channelIndex != 0) {
        int c = 4 + g->channelIndex;
        axes[0] = -1; // one filter per input channel
        axes[1] = c;
        for (int d = 0, s = 2; d < 4; d++) {
            if (d != c)
                axes[s++] = d;
        }
    } else if (axes[0] == axes[1]) {
        return imageFail(error, MPSGraphMakeError(@"unsupported convolution weights layout"));
    }
    w->out = axes[0] < 0 ? 1 : type->shape[axes[0]];
    w->in = type->shape[axes[1]];
    w->stride[0] = axes[0] < 0 ? 0 : (uint32_t)strides[axes[0]];
    w->stride[1] = (uint32_t)strides[axes[1]];
    for (int k = 0; k < 3; k++) {
        w->size[k] = axes[k + 2] < 0 ? 1 : type->shape[axes[k + 2]];
        w->stride[k + 2] = axes[k + 2] < 0 ? 0 : (uint32_t)strides[axes[k + 2]];
    }
    return YES;
}

// Channel counts of the forward convolution from its weights and input channels.
typedef struct ConvChannels {
    int64_t groups, inPerGroup, outPerGroup, output;
} ConvChannels;

static BOOL channelsFor(const MPSGraphConvolutionGeometry *g, const ConvWeights *w, int64_t inChannels,
                        ConvChannels *c, NSError **error)
{
    if (g->depthwise) {
        if (w->in != inChannels)
            return imageFail(error, MPSGraphMakeError(@"depthwise weights have %lld input channels, the input %lld",
                                                      (long long)w->in, (long long)inChannels));
        c->groups = inChannels;
        c->inPerGroup = 1;
        c->outPerGroup = w->out;
    } else {
        c->groups = g->groups;
        if (c->groups < 1 || inChannels % c->groups != 0 || w->out % c->groups != 0 || w->in != inChannels / c->groups)
            return imageFail(error, MPSGraphMakeError(@"weights channels %lld x %lld do not match %lld input channels in %lld groups",
                                                      (long long)w->out, (long long)w->in, (long long)inChannels,
                                                      (long long)g->groups));
        c->inPerGroup = w->in;
        c->outPerGroup = w->out / c->groups;
    }
    c->output = c->groups * c->outPerGroup;
    return YES;
}

static BOOL spatialOutput(const MPSGraphConvolutionGeometry *g, const int64_t in[3], const int64_t kernel[3],
                          int64_t out[3], int64_t padLo[3], NSError **error)
{
    for (int k = 0; k < 3; k++) {
        int64_t lo = 0, hi = 0;
        NSInteger style = MPSGraphPaddingStyleExplicit;
        if (k >= 3 - g->spatial) { // the z dimension of a 2D convolution is unpadded
            style = g->style;
            lo = g->padLo[k];
            hi = g->padHi[k];
        }
        if (!imageWindow(in[k], kernel[k], g->stride[k], g->dilation[k], style, lo, hi, NO, &out[k], &padLo[k], error))
            return NO;
    }
    return YES;
}

// The type of a data tensor with the layout of like and the given channel count and spatial sizes.
static MPSGraphTypeInfo dataType(const MPSGraphConvolutionGeometry *g, const MPSGraphTypeInfo *like, int64_t channels,
                                 const int64_t size[3])
{
    MPSGraphTypeInfo type = *like;
    type.hostData = NULL;
    if (g->channelIndex != 0) {
        int c = like->rank + g->channelIndex;
        type.shape[c] = channels;
        for (int d = like->rank - 4, s = 0; d < like->rank; d++) {
            if (d != c)
                type.shape[d] = size[s++];
        }
        return type;
    }
    type.shape[g->dataAxis[1]] = channels;
    for (int k = 0; k < 3; k++) {
        if (g->dataAxis[k + 2] >= 0)
            type.shape[g->dataAxis[k + 2]] = size[k];
    }
    return type;
}

typedef NS_ENUM(int, ConvKind) {
    ConvKindForward,
    ConvKindDataGradient,    // inputs: gradient, weights; "outputShape" is the shape of the forward input
    ConvKindWeightsGradient, // inputs: gradient, forward input; "outputShape" is the weights shape
};

static const ConvKind kForward = ConvKindForward, kData = ConvKindDataGradient, kWeights = ConvKindWeightsGradient;

static BOOL requestedShape(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeInfo *result, NSError **error)
{
    int64_t dims[MPSGRAPH_MAX_RANK];
    int32_t rank;
    MPSShape *shape = MPSGraphOperationAttributes(op)[@"outputShape"];
    if (!imageShapeOperand(shape, inputCount > 2 ? &inputs[2] : NULL, dims, &rank, error))
        return NO;
    *result = MPSGraphTypeMake(inputs[0].dataType, rank, rank < 0 ? NULL : dims);
    return YES;
}

static BOOL knownShape(const MPSGraphTypeInfo *t)
{
    return MPSGraphTypeElementCount(t) >= 0;
}

static BOOL inferConvolution(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                             MPSGraphTypeList *outputs, NSError **error)
{
    ConvKind kind = *(const ConvKind *)MPSGraphOperationKernel(op)->data;
    MPSGraphConvolutionGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];
    if (inputCount < 2 || inputs[0].dataType != inputs[1].dataType || !imageIsFloat(inputs[0].dataType))
        return imageFail(error, MPSGraphMakeError(@"convolution needs two floating-point operands of one type"));

    MPSGraphTypeInfo result = MPSGraphTypeMake(inputs[0].dataType, -1, NULL);
    if (kind != ConvKindForward) {
        if (!requestedShape(op, inputs, inputCount, &result, error))
            return NO;
    } else if (knownShape(&inputs[0]) && knownShape(&inputs[1])) {
        ConvData x;
        ConvWeights w;
        ConvChannels c;
        int64_t out[3], padLo[3];
        if (!describeData(g, &inputs[0], &x, error) || !describeWeights(g, &inputs[1], &w, error)
            || !channelsFor(g, &w, x.channels, &c, error) || !spatialOutput(g, x.size, w.size, out, padLo, error))
            return NO;
        result = dataType(g, &inputs[0], c.output, out);
    } else if (g->channelIndex == 0) {
        int64_t unknown[5] = { -1, -1, -1, -1, -1 };
        result = MPSGraphTypeMake(inputs[0].dataType, g->spatial + 2, unknown);
    }
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

// QUIRK: the weights gradient of a 2D depthwise convolution ignores stride, dilation and padding
// (input positions outside the image count as zero), and the weights of multiplier m and input
// channel c get the sum for output channel c + m, with the input channel that output channel came
// from, instead of c * M + m. Both agree with the gradient for stride 1, no dilation or padding and
// multiplier 1. Evidence: black-box observation on macOS 27.3 arm64 (tier 2) with NCHW/OIHW and
// NHWC/HWIO. With one input channel and a multiplier above 1 macOS gives something else still,
// which is not understood and not replicated. Test: test_quirk_depthwise_weights_gradient.
static void applyDepthwiseWeightsGradientQuirk(MPSGraphConvParams *p)
{
    for (int k = 0; k < 3; k++) {
        p->stride[k] = 1;
        p->dilation[k] = 1;
        p->padLo[k] = 0;
    }
    p->shiftedFilter = 1;
}

static BOOL encodeConvolution(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                              NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                              NSError **error)
{
    ConvKind kind = *(const ConvKind *)MPSGraphOperationKernel(op)->data;
    MPSGraphConvolutionGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];

    // x, y and w as the forward convolution sees them
    const MPSGraphTypeInfo *xType = NULL, *yType = NULL, *wType = NULL;
    switch (kind) {
        case ConvKindForward:
            xType = &inputs[0].type;
            wType = &inputs[1].type;
            yType = &outputs[0].type;
            break;
        case ConvKindDataGradient:
            yType = &inputs[0].type;
            wType = &inputs[1].type;
            xType = &outputs[0].type;
            break;
        case ConvKindWeightsGradient:
            yType = &inputs[0].type;
            xType = &inputs[1].type;
            wType = &outputs[0].type;
            break;
    }

    ConvData x, y;
    ConvWeights w;
    ConvChannels c;
    int64_t out[3], padLo[3];
    if (!describeData(g, xType, &x, error) || !describeData(g, yType, &y, error) || !describeWeights(g, wType, &w, error)
        || !channelsFor(g, &w, x.channels, &c, error) || !spatialOutput(g, x.size, w.size, out, padLo, error))
        return NO;
    if (y.batch != x.batch || y.channels != c.output || y.size[0] != out[0] || y.size[1] != out[1] || y.size[2] != out[2])
        return imageFail(error, MPSGraphMakeError(@"convolution: shapes do not fit the descriptor"));

    MPSGraphConvParams p;
    memset(&p, 0, sizeof(p));
    if (!imageCount(&outputs[0].type, &p.count, error))
        return NO;
    p.batch = (uint32_t)x.batch;
    p.groups = (uint32_t)c.groups;
    p.outPerGroup = (uint32_t)c.outPerGroup;
    p.inPerGroup = (uint32_t)c.inPerGroup;
    p.depthwise = g->depthwise;
    for (int k = 0; k < 3; k++) {
        p.inSize[k] = (uint32_t)x.size[k];
        p.outSize[k] = (uint32_t)y.size[k];
        p.kernelSize[k] = (uint32_t)w.size[k];
        p.stride[k] = (uint32_t)g->stride[k];
        p.dilation[k] = (uint32_t)g->dilation[k];
        p.padLo[k] = (uint32_t)padLo[k];
    }
    memcpy(p.xStride, x.stride, sizeof(p.xStride));
    memcpy(p.yStride, y.stride, sizeof(p.yStride));
    memcpy(p.wStride, w.stride, sizeof(p.wStride));
    if (kind == ConvKindWeightsGradient && g->depthwise && g->spatial == 2)
        applyDepthwiseWeightsGradientQuirk(&p);

    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    uint32_t mode = kind == ConvKindForward ? MPSGraphConvForward
                  : kind == ConvKindDataGradient ? MPSGraphConvDataGradient : MPSGraphConvWeightsGradient;
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLConvolution(mode, outputs[0].type.dataType), "mpsgraph_conv",
                                   bindings, 3, &p, sizeof(p), p.count, error);
}

static const MPSGraphKernel kConvolutionKernels[] = {
    { "convolution", 0, inferConvolution, encodeConvolution, NULL, &kForward },
    { "convolutionDataGradient", 0, inferConvolution, encodeConvolution, NULL, &kData },
    { "convolutionWeightsGradient", 0, inferConvolution, encodeConvolution, NULL, &kWeights },
};
MPSGRAPH_REGISTER_KERNELS(kConvolutionKernels)

// ---- descriptors ----

#define FACTORY_BODY(...) \
    typeof([[[self alloc] init] autorelease]) d = [[[self alloc] init] autorelease]; \
    __VA_ARGS__; \
    return d;

#define COPY_SCALARS(cls, ...) \
    - (instancetype)copyWithZone:(NSZone *)zone \
    { \
        cls *c = [[[self class] allocWithZone:zone] init]; \
        if (c != nil) { \
            __VA_ARGS__; \
        } \
        return c; \
    }

@implementation MPSGraphConvolution2DOpDescriptor

@synthesize strideInX = _strideInX, strideInY = _strideInY, dilationRateInX = _dilationRateInX,
    dilationRateInY = _dilationRateInY, groups = _groups, paddingLeft = _paddingLeft, paddingRight = _paddingRight,
    paddingTop = _paddingTop, paddingBottom = _paddingBottom, paddingStyle = _paddingStyle, dataLayout = _dataLayout,
    weightsLayout = _weightsLayout;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _strideInX = _strideInY = _dilationRateInX = _dilationRateInY = _groups = 1;
        _dataLayout = MPSGraphTensorNamedDataLayoutNCHW;
        _weightsLayout = MPSGraphTensorNamedDataLayoutOIHW;
    }
    return self;
}

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                                 groups:(NSUInteger)groups paddingLeft:(NSUInteger)paddingLeft
                           paddingRight:(NSUInteger)paddingRight paddingTop:(NSUInteger)paddingTop
                          paddingBottom:(NSUInteger)paddingBottom paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    FACTORY_BODY(d.strideInX = strideInX; d.strideInY = strideInY; d.dilationRateInX = dilationRateInX;
                 d.dilationRateInY = dilationRateInY; d.groups = groups;
                 d.paddingLeft = paddingLeft; d.paddingRight = paddingRight; d.paddingTop = paddingTop;
                 d.paddingBottom = paddingBottom; d.paddingStyle = paddingStyle; d.dataLayout = dataLayout;
                 d.weightsLayout = weightsLayout)
}

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                                 groups:(NSUInteger)groups paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    return [self descriptorWithStrideInX:strideInX strideInY:strideInY dilationRateInX:dilationRateInX
                         dilationRateInY:dilationRateInY groups:groups paddingLeft:0 paddingRight:0 paddingTop:0
                           paddingBottom:0 paddingStyle:paddingStyle dataLayout:dataLayout weightsLayout:weightsLayout];
}

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
{
    _paddingLeft = paddingLeft;
    _paddingRight = paddingRight;
    _paddingTop = paddingTop;
    _paddingBottom = paddingBottom;
    _paddingStyle = MPSGraphPaddingStyleExplicit;
}

COPY_SCALARS(MPSGraphConvolution2DOpDescriptor,
    c.strideInX = _strideInX; c.strideInY = _strideInY; c.dilationRateInX = _dilationRateInX;
    c.dilationRateInY = _dilationRateInY; c.groups = _groups; c.paddingLeft = _paddingLeft;
    c.paddingRight = _paddingRight; c.paddingTop = _paddingTop; c.paddingBottom = _paddingBottom;
    c.paddingStyle = _paddingStyle; c.dataLayout = _dataLayout; c.weightsLayout = _weightsLayout)

@end

@implementation MPSGraphConvolution3DOpDescriptor

@synthesize strideInX = _strideInX, strideInY = _strideInY, strideInZ = _strideInZ,
    dilationRateInX = _dilationRateInX, dilationRateInY = _dilationRateInY, dilationRateInZ = _dilationRateInZ,
    groups = _groups, paddingLeft = _paddingLeft, paddingRight = _paddingRight, paddingTop = _paddingTop,
    paddingBottom = _paddingBottom, paddingFront = _paddingFront, paddingBack = _paddingBack,
    paddingStyle = _paddingStyle, dataLayout = _dataLayout, weightsLayout = _weightsLayout;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _strideInX = _strideInY = _strideInZ = _dilationRateInX = _dilationRateInY = _dilationRateInZ = _groups = 1;
        _dataLayout = MPSGraphTensorNamedDataLayoutNCDHW;
        _weightsLayout = MPSGraphTensorNamedDataLayoutOIDHW;
    }
    return self;
}

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                              strideInZ:(NSUInteger)strideInZ dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY dilationRateInZ:(NSUInteger)dilationRateInZ
                                 groups:(NSUInteger)groups paddingLeft:(NSUInteger)paddingLeft
                           paddingRight:(NSUInteger)paddingRight paddingTop:(NSUInteger)paddingTop
                          paddingBottom:(NSUInteger)paddingBottom paddingFront:(NSUInteger)paddingFront
                            paddingBack:(NSUInteger)paddingBack paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    FACTORY_BODY(d.strideInX = strideInX; d.strideInY = strideInY; d.strideInZ = strideInZ;
                 d.dilationRateInX = dilationRateInX; d.dilationRateInY = dilationRateInY;
                 d.dilationRateInZ = dilationRateInZ; d.groups = groups; d.paddingLeft = paddingLeft;
                 d.paddingRight = paddingRight; d.paddingTop = paddingTop; d.paddingBottom = paddingBottom;
                 d.paddingFront = paddingFront; d.paddingBack = paddingBack; d.paddingStyle = paddingStyle;
                 d.dataLayout = dataLayout; d.weightsLayout = weightsLayout)
}

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                              strideInZ:(NSUInteger)strideInZ dilationRateInX:(NSUInteger)dilationRateInX
                        dilationRateInY:(NSUInteger)dilationRateInY dilationRateInZ:(NSUInteger)dilationRateInZ
                                 groups:(NSUInteger)groups paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    return [self descriptorWithStrideInX:strideInX strideInY:strideInY strideInZ:strideInZ
                         dilationRateInX:dilationRateInX dilationRateInY:dilationRateInY
                         dilationRateInZ:dilationRateInZ groups:groups paddingLeft:0 paddingRight:0 paddingTop:0
                           paddingBottom:0 paddingFront:0 paddingBack:0 paddingStyle:paddingStyle
                              dataLayout:dataLayout weightsLayout:weightsLayout];
}

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
                             paddingFront:(NSUInteger)paddingFront paddingBack:(NSUInteger)paddingBack
{
    _paddingLeft = paddingLeft;
    _paddingRight = paddingRight;
    _paddingTop = paddingTop;
    _paddingBottom = paddingBottom;
    _paddingFront = paddingFront;
    _paddingBack = paddingBack;
    _paddingStyle = MPSGraphPaddingStyleExplicit;
}

COPY_SCALARS(MPSGraphConvolution3DOpDescriptor,
    c.strideInX = _strideInX; c.strideInY = _strideInY; c.strideInZ = _strideInZ;
    c.dilationRateInX = _dilationRateInX; c.dilationRateInY = _dilationRateInY;
    c.dilationRateInZ = _dilationRateInZ; c.groups = _groups; c.paddingLeft = _paddingLeft;
    c.paddingRight = _paddingRight; c.paddingTop = _paddingTop; c.paddingBottom = _paddingBottom;
    c.paddingFront = _paddingFront; c.paddingBack = _paddingBack; c.paddingStyle = _paddingStyle;
    c.dataLayout = _dataLayout; c.weightsLayout = _weightsLayout)

@end

@implementation MPSGraphDepthwiseConvolution2DOpDescriptor

@synthesize strideInX = _strideInX, strideInY = _strideInY, dilationRateInX = _dilationRateInX,
    dilationRateInY = _dilationRateInY, paddingLeft = _paddingLeft, paddingRight = _paddingRight,
    paddingTop = _paddingTop, paddingBottom = _paddingBottom, paddingStyle = _paddingStyle, dataLayout = _dataLayout,
    weightsLayout = _weightsLayout;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _strideInX = _strideInY = _dilationRateInX = _dilationRateInY = 1;
        _dataLayout = MPSGraphTensorNamedDataLayoutNCHW;
        _weightsLayout = MPSGraphTensorNamedDataLayoutOIHW;
    }
    return self;
}

+ (instancetype)descriptorWithDataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                           weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    FACTORY_BODY(d.dataLayout = dataLayout; d.weightsLayout = weightsLayout)
}

+ (instancetype)descriptorWithStrideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                        dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                            paddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                             paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
                           paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                             dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
                          weightsLayout:(MPSGraphTensorNamedDataLayout)weightsLayout
{
    FACTORY_BODY(d.strideInX = strideInX; d.strideInY = strideInY; d.dilationRateInX = dilationRateInX;
                 d.dilationRateInY = dilationRateInY; d.paddingLeft = paddingLeft; d.paddingRight = paddingRight;
                 d.paddingTop = paddingTop; d.paddingBottom = paddingBottom; d.paddingStyle = paddingStyle;
                 d.dataLayout = dataLayout; d.weightsLayout = weightsLayout)
}

- (void)setExplicitPaddingWithPaddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
{
    _paddingLeft = paddingLeft;
    _paddingRight = paddingRight;
    _paddingTop = paddingTop;
    _paddingBottom = paddingBottom;
    _paddingStyle = MPSGraphPaddingStyleExplicit;
}

COPY_SCALARS(MPSGraphDepthwiseConvolution2DOpDescriptor,
    c.strideInX = _strideInX; c.strideInY = _strideInY; c.dilationRateInX = _dilationRateInX;
    c.dilationRateInY = _dilationRateInY; c.paddingLeft = _paddingLeft; c.paddingRight = _paddingRight;
    c.paddingTop = _paddingTop; c.paddingBottom = _paddingBottom; c.paddingStyle = _paddingStyle;
    c.dataLayout = _dataLayout; c.weightsLayout = _weightsLayout)

@end

@implementation MPSGraphDepthwiseConvolution3DOpDescriptor

@synthesize strides = _strides, dilationRates = _dilationRates, paddingValues = _paddingValues,
    paddingStyle = _paddingStyle, channelDimensionIndex = _channelDimensionIndex;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _strides = [@[ @1, @1, @1 ] copy];
        _dilationRates = [@[ @1, @1, @1 ] copy];
        _paddingValues = [@[ @0, @0, @0, @0, @0, @0 ] copy];
        _channelDimensionIndex = -4;
    }
    return self;
}

- (void)dealloc
{
    [_strides release];
    [_dilationRates release];
    [_paddingValues release];
    [super dealloc];
}

+ (instancetype)descriptorWithPaddingStyle:(MPSGraphPaddingStyle)paddingStyle
{
    FACTORY_BODY(d.paddingStyle = paddingStyle)
}

+ (instancetype)descriptorWithStrides:(NSArray<NSNumber *> *)strides dilationRates:(NSArray<NSNumber *> *)dilationRates
                        paddingValues:(NSArray<NSNumber *> *)paddingValues
                         paddingStyle:(MPSGraphPaddingStyle)paddingStyle
{
    FACTORY_BODY(d.strides = strides; d.dilationRates = dilationRates; d.paddingValues = paddingValues;
                 d.paddingStyle = paddingStyle)
}

COPY_SCALARS(MPSGraphDepthwiseConvolution3DOpDescriptor,
    c.strides = _strides; c.dilationRates = _dilationRates; c.paddingValues = _paddingValues;
    c.paddingStyle = _paddingStyle; c.channelDimensionIndex = _channelDimensionIndex)

@end

// ---- graph methods ----

@interface MPSGraph (MPSGraphConvolutionKernels)
- (MPSGraphTensor *)_convolution:(const char *)kernel inputs:(NSArray<MPSGraphTensor *> *)inputs
                        geometry:(MPSGraphConvolutionGeometry *)geometry outputShape:(MPSShape *)outputShape
                            name:(NSString *)name;
@end

@implementation MPSGraph (MPSGraphConvolutionKernels)

- (MPSGraphTensor *)_convolution:(const char *)kernel inputs:(NSArray<MPSGraphTensor *> *)inputs
                        geometry:(MPSGraphConvolutionGeometry *)geometry outputShape:(MPSShape *)outputShape
                            name:(NSString *)name
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject:geometry forKey:@"geometry"];
    if (outputShape != nil)
        attributes[@"outputShape"] = [[outputShape copy] autorelease];
    return [self _tensorWithKernel:kernel inputs:inputs attributes:attributes name:name];
}

@end

#define CONV(kernel, list, geom, shape) \
    return [self _convolution:kernel inputs:list geometry:geom outputShape:shape name:name];

@implementation MPSGraph (ConvolutionOps)

#define CONVOLUTION_METHODS(dim, Descriptor, geometryOf) \
- (MPSGraphTensor *)convolution##dim##WithSourceTensor:(MPSGraphTensor *)source weightsTensor:(MPSGraphTensor *)weights \
                                            descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    CONV("convolution", (@[ source, weights ]), geometryOf(descriptor), nil) \
} \
- (MPSGraphTensor *)convolution##dim##DataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient \
    weightsTensor:(MPSGraphTensor *)weights outputShape:(MPSShape *)outputShape \
    forwardConvolutionDescriptor:(Descriptor *)forwardConvolutionDescriptor name:(NSString *)name \
{ \
    CONV("convolutionDataGradient", (@[ incomingGradient, weights ]), geometryOf(forwardConvolutionDescriptor), outputShape) \
} \
- (MPSGraphTensor *)convolution##dim##DataGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient \
    weightsTensor:(MPSGraphTensor *)weights outputShapeTensor:(MPSGraphTensor *)outputShapeTensor \
    forwardConvolutionDescriptor:(Descriptor *)forwardConvolutionDescriptor name:(NSString *)name \
{ \
    CONV("convolutionDataGradient", (@[ gradient, weights, outputShapeTensor ]), geometryOf(forwardConvolutionDescriptor), nil) \
} \
- (MPSGraphTensor *)convolution##dim##WeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient \
    sourceTensor:(MPSGraphTensor *)source outputShape:(MPSShape *)outputShape \
    forwardConvolutionDescriptor:(Descriptor *)forwardConvolutionDescriptor name:(NSString *)name \
{ \
    CONV("convolutionWeightsGradient", (@[ incomingGradient, source ]), geometryOf(forwardConvolutionDescriptor), outputShape) \
} \
- (MPSGraphTensor *)convolution##dim##WeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)gradient \
    sourceTensor:(MPSGraphTensor *)source outputShapeTensor:(MPSGraphTensor *)outputShapeTensor \
    forwardConvolutionDescriptor:(Descriptor *)forwardConvolutionDescriptor name:(NSString *)name \
{ \
    CONV("convolutionWeightsGradient", (@[ gradient, source, outputShapeTensor ]), geometryOf(forwardConvolutionDescriptor), nil) \
}

CONVOLUTION_METHODS(2D, MPSGraphConvolution2DOpDescriptor, geometry2D)
CONVOLUTION_METHODS(3D, MPSGraphConvolution3DOpDescriptor, geometry3D)

@end

// The transposed convolution is the data gradient of the forward convolution described; its
// gradients are that convolution and its weights gradient with the operands exchanged.
@implementation MPSGraph (ConvolutionTransposeOps)

- (MPSGraphTensor *)convolutionTranspose2DWithSourceTensor:(MPSGraphTensor *)source
                                             weightsTensor:(MPSGraphTensor *)weights
                                               outputShape:(MPSShape *)outputShape
                                                descriptor:(MPSGraphConvolution2DOpDescriptor *)descriptor
                                                      name:(NSString *)name
{
    CONV("convolutionDataGradient", (@[ source, weights ]), geometry2D(descriptor), outputShape)
}

- (MPSGraphTensor *)convolutionTranspose2DWithSourceTensor:(MPSGraphTensor *)source
                                             weightsTensor:(MPSGraphTensor *)weights
                                         outputShapeTensor:(MPSGraphTensor *)outputShape
                                                descriptor:(MPSGraphConvolution2DOpDescriptor *)descriptor
                                                      name:(NSString *)name
{
    CONV("convolutionDataGradient", (@[ source, weights, outputShape ]), geometry2D(descriptor), nil)
}

// The requested shape is that of the transposed convolution's source, which the convolution
// computes by itself from the descriptor.
- (MPSGraphTensor *)convolutionTranspose2DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
    weightsTensor:(MPSGraphTensor *)weights outputShape:(MPSShape *)outputShape
    forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor name:(NSString *)name
{
    CONV("convolution", (@[ incomingGradient, weights ]), geometry2D(forwardConvolutionDescriptor), nil)
}

- (MPSGraphTensor *)convolutionTranspose2DDataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient
    weightsTensor:(MPSGraphTensor *)weights outputShapeTensor:(MPSGraphTensor *)outputShape
    forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor name:(NSString *)name
{
    CONV("convolution", (@[ incomingGradient, weights ]), geometry2D(forwardConvolutionDescriptor), nil)
}

- (MPSGraphTensor *)convolutionTranspose2DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)source outputShape:(MPSShape *)outputShape
    forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor name:(NSString *)name
{
    CONV("convolutionWeightsGradient", (@[ source, incomingGradientTensor ]), geometry2D(forwardConvolutionDescriptor), outputShape)
}

- (MPSGraphTensor *)convolutionTranspose2DWeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)source outputShapeTensor:(MPSGraphTensor *)outputShape
    forwardConvolutionDescriptor:(MPSGraphConvolution2DOpDescriptor *)forwardConvolutionDescriptor name:(NSString *)name
{
    CONV("convolutionWeightsGradient", (@[ source, incomingGradientTensor, outputShape ]), geometry2D(forwardConvolutionDescriptor), nil)
}

@end

@implementation MPSGraph (DepthwiseConvolutionOps)

#define DEPTHWISE_METHODS(dim, Descriptor, geometryOf) \
- (MPSGraphTensor *)depthwiseConvolution##dim##WithSourceTensor:(MPSGraphTensor *)source \
    weightsTensor:(MPSGraphTensor *)weights descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    CONV("convolution", (@[ source, weights ]), geometryOf(descriptor), nil) \
} \
- (MPSGraphTensor *)depthwiseConvolution##dim##DataGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient \
    weightsTensor:(MPSGraphTensor *)weights outputShape:(MPSShape *)outputShape \
    descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    CONV("convolutionDataGradient", (@[ incomingGradient, weights ]), geometryOf(descriptor), outputShape) \
} \
- (MPSGraphTensor *)depthwiseConvolution##dim##WeightsGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradient \
    sourceTensor:(MPSGraphTensor *)source outputShape:(MPSShape *)outputShape \
    descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    CONV("convolutionWeightsGradient", (@[ incomingGradient, source ]), geometryOf(descriptor), outputShape) \
}

DEPTHWISE_METHODS(2D, MPSGraphDepthwiseConvolution2DOpDescriptor, geometryDepthwise2D)
DEPTHWISE_METHODS(3D, MPSGraphDepthwiseConvolution3DOpDescriptor, geometryDepthwise3D)

@end

#pragma clang diagnostic pop
