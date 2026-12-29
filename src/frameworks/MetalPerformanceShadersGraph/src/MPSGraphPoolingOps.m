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

// MPSGraphPoolingOps. Every pooling is a window over all dimensions of the tensor, of length 1
// where the dimension is not pooled: 2D pooling takes the height and width of the data layout, 4D
// pooling the four innermost dimensions. The gradients have the shape of the forward input.

#import "MPSGraphImageSupport.h"
#import <MetalPerformanceShadersGraph/MPSGraphPoolingOps.h>

#include <string.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

// What an operation keeps of its descriptor. The window arrays are per spatial dimension,
// outermost first.
__attribute__((visibility("hidden")))
@interface MPSGraphPoolingGeometry : NSObject
{
@public
    int spatial; // 2 or 4
    NSInteger layout;
    NSInteger style;
    int64_t kernelSize[4], stride[4], dilation[4], padLo[4], padHi[4];
    BOOL ceilMode, includeZeros;
    NSInteger indicesMode;
    MPSDataType indicesType;
}
@end

@implementation MPSGraphPoolingGeometry
@end

static MPSGraphPoolingGeometry *geometry2D(MPSGraphPooling2DOpDescriptor *d)
{
    MPSGraphPoolingGeometry *g = [[[MPSGraphPoolingGeometry alloc] init] autorelease];
    g->spatial = 2;
    g->layout = (NSInteger)d.dataLayout;
    g->style = (NSInteger)d.paddingStyle;
    g->kernelSize[0] = (int64_t)d.kernelHeight;
    g->kernelSize[1] = (int64_t)d.kernelWidth;
    g->stride[0] = (int64_t)d.strideInY;
    g->stride[1] = (int64_t)d.strideInX;
    g->dilation[0] = (int64_t)d.dilationRateInY;
    g->dilation[1] = (int64_t)d.dilationRateInX;
    g->padLo[0] = (int64_t)d.paddingTop;
    g->padHi[0] = (int64_t)d.paddingBottom;
    g->padLo[1] = (int64_t)d.paddingLeft;
    g->padHi[1] = (int64_t)d.paddingRight;
    g->ceilMode = d.ceilMode;
    g->includeZeros = d.includeZeroPadToAverage;
    g->indicesMode = (NSInteger)d.returnIndicesMode;
    g->indicesType = d.returnIndicesDataType;
    return g;
}

static int64_t entry(NSArray<NSNumber *> *array, NSUInteger i, int64_t fallback)
{
    return i < array.count ? [array[i] longLongValue] : fallback;
}

static MPSGraphPoolingGeometry *geometry4D(MPSGraphPooling4DOpDescriptor *d)
{
    MPSGraphPoolingGeometry *g = [[[MPSGraphPoolingGeometry alloc] init] autorelease];
    g->spatial = 4;
    g->style = (NSInteger)d.paddingStyle;
    for (NSUInteger i = 0; i < 4; i++) {
        g->kernelSize[i] = entry(d.kernelSizes, i, 1);
        g->stride[i] = entry(d.strides, i, 1);
        g->dilation[i] = entry(d.dilationRates, i, 1);
        g->padLo[i] = entry(d.paddingValues, 2 * i, 0);
        g->padHi[i] = entry(d.paddingValues, 2 * i + 1, 0);
    }
    g->ceilMode = d.ceilMode;
    g->includeZeros = d.includeZeroPadToAverage;
    g->indicesMode = (NSInteger)d.returnIndicesMode;
    g->indicesType = d.returnIndicesDataType;
    return g;
}

// Fills the per-dimension window of the input type and computes the pooled type.
static BOOL describe(const MPSGraphPoolingGeometry *g, const MPSGraphTypeInfo *in, MPSGraphPoolParams *p,
                     MPSGraphTypeInfo *out, NSError **error)
{
    int axes[4];
    if (g->spatial == 2) {
        if (in->rank != 4)
            return imageFail(error, MPSGraphMakeError(@"2D pooling needs a rank-4 tensor"));
        if (g->layout != MPSGraphTensorNamedDataLayoutNCHW && g->layout != MPSGraphTensorNamedDataLayoutNHWC)
            return imageFail(error, MPSGraphMakeError(@"2D pooling supports the NCHW and NHWC layouts"));
        axes[0] = g->layout == MPSGraphTensorNamedDataLayoutNCHW ? 2 : 1;
        axes[1] = axes[0] + 1;
    } else {
        if (in->rank < 4)
            return imageFail(error, MPSGraphMakeError(@"4D pooling needs a tensor of rank 4 or more"));
        for (int i = 0; i < 4; i++)
            axes[i] = in->rank - 4 + i;
    }
    memset(p, 0, sizeof(*p));
    *out = *in;
    out->hostData = NULL;
    p->rank = (uint32_t)in->rank;
    p->includeZeros = g->includeZeros;
    for (int d = 0; d < in->rank; d++)
        p->kernelSize[d] = p->stride[d] = p->dilation[d] = 1;
    for (int i = 0; i < g->spatial; i++) {
        int d = axes[i];
        int64_t length, padLo;
        if (!imageWindow(in->shape[d], g->kernelSize[i], g->stride[i], g->dilation[i], g->style, g->padLo[i],
                         g->padHi[i], g->ceilMode, &length, &padLo, error))
            return NO;
        out->shape[d] = length;
        p->kernelSize[d] = (uint32_t)g->kernelSize[i];
        p->stride[d] = (uint32_t)g->stride[i];
        p->dilation[d] = (uint32_t)g->dilation[i];
        p->padLo[d] = (uint32_t)padLo;
    }
    for (int d = 0; d < in->rank; d++) {
        p->inShape[d] = (uint32_t)(in->shape[d] < 0 ? 0 : in->shape[d]);
        p->outShape[d] = (uint32_t)(out->shape[d] < 0 ? 0 : out->shape[d]);
    }
    return YES;
}

static BOOL indexMode(const MPSGraphPoolingGeometry *g, MPSGraphPoolParams *p, NSError **error)
{
    NSInteger mode = g->indicesMode;
    if (mode == MPSGraphPoolingReturnIndicesNone)
        return YES;
    p->localIndex = mode >= (NSInteger)MPSGraphPoolingReturnIndicesLocalFlatten1D;
    p->flatDims = (uint32_t)(p->localIndex ? mode - MPSGraphPoolingReturnIndicesLocalFlatten1D + 1 : mode);
    if (p->flatDims > p->rank || p->flatDims > 4)
        return imageFail(error, MPSGraphMakeError(@"invalid return indices mode %ld", (long)mode));
    if (g->indicesType != MPSDataTypeInt32)
        return imageFail(error, MPSGraphMakeError(@"max pooling indices are int32"));
    return YES;
}

typedef struct PoolKind {
    uint32_t forward; // MPSGraphPoolMax, Average, L2
    BOOL indices;
} PoolKind;

static const PoolKind kMax = { MPSGraphPoolMax, NO }, kAverage = { MPSGraphPoolAverage, NO },
                      kL2 = { MPSGraphPoolL2, NO }, kMaxIndices = { MPSGraphPoolMax, YES };

static BOOL inferPooling(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    const PoolKind *kind = MPSGraphOperationKernel(op)->data;
    MPSGraphPoolingGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];
    if (!imageIsFloat(inputs[0].dataType))
        return imageFail(error, MPSGraphMakeError(@"pooling needs a floating-point tensor"));
    MPSGraphTypeInfo out = MPSGraphTypeMake(inputs[0].dataType, -1, NULL);
    if (inputs[0].rank >= 0) {
        MPSGraphPoolParams p;
        if (!describe(g, &inputs[0], &p, &out, error))
            return NO;
    }
    MPSGraphTypeListAppend(outputs, &out);
    if (kind->indices) {
        out.dataType = MPSDataTypeInt32;
        MPSGraphTypeListAppend(outputs, &out);
    }
    return YES;
}

static BOOL dispatchPool(MPSGraphEncoder *encoder, uint32_t mode, MPSDataType type, const MPSGraphPoolParams *p,
                         const MPSGraphBinding *bindings, NSUInteger count, NSError **error)
{
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLPool(mode, type), "mpsgraph_pool", bindings, count,
                                   p, sizeof(*p), p->count, error);
}

static BOOL encodePooling(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                          NSError **error)
{
    const PoolKind *kind = MPSGraphOperationKernel(op)->data;
    MPSGraphPoolingGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];
    MPSGraphPoolParams p;
    MPSGraphTypeInfo out;
    if (!describe(g, &inputs[0].type, &p, &out, error) || !imageCount(&out, &p.count, error))
        return NO;
    MPSGraphBinding bindings[2] = { { inputs[0].buffer, inputs[0].offset }, { outputs[0].buffer, outputs[0].offset } };
    if (!dispatchPool(encoder, kind->forward, inputs[0].type.dataType, &p, bindings, 2, error))
        return NO;
    if (kind->indices && g->indicesMode != MPSGraphPoolingReturnIndicesNone) {
        if (!indexMode(g, &p, error))
            return NO;
        bindings[1] = (MPSGraphBinding){ outputs[1].buffer, outputs[1].offset };
        return dispatchPool(encoder, MPSGraphPoolMaxIndex, inputs[0].type.dataType, &p, bindings, 2, error);
    }
    return YES;
}

// Gradient from the forward input: inputs are the gradient and the source.
static BOOL inferGradient(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out = inputs[1];
    out.hostData = NULL;
    if (!imageIsFloat(out.dataType) || inputs[0].dataType != out.dataType)
        return imageFail(error, MPSGraphMakeError(@"pooling gradients need floating-point operands of one type"));
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeGradient(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                           NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                           NSError **error)
{
    const PoolKind *kind = MPSGraphOperationKernel(op)->data;
    MPSGraphPoolingGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];
    MPSGraphPoolParams p;
    MPSGraphTypeInfo out;
    if (!describe(g, &inputs[1].type, &p, &out, error) || !imageCount(&inputs[1].type, &p.count, error))
        return NO;
    if (MPSGraphTypeElementCount(&out) != MPSGraphTypeElementCount(&inputs[0].type))
        return imageFail(error, MPSGraphMakeError(@"pooling gradient: the gradient does not have the pooled shape"));
    uint32_t mode = kind->forward == MPSGraphPoolMax ? MPSGraphPoolMaxGradient
                  : kind->forward == MPSGraphPoolAverage ? MPSGraphPoolAverageGradient : MPSGraphPoolL2Gradient;
    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return dispatchPool(encoder, mode, inputs[1].type.dataType, &p, bindings, 3, error);
}

// Max gradient from the indices: inputs are the gradient, the indices and, optionally, the shape of
// the forward input as a tensor.
static BOOL indexedShape(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeInfo *out, NSError **error)
{
    int64_t dims[MPSGRAPH_MAX_RANK];
    int32_t rank;
    MPSShape *shape = MPSGraphOperationAttributes(op)[@"outputShape"];
    if (!imageShapeOperand(shape, inputCount > 2 ? &inputs[2] : NULL, dims, &rank, error))
        return NO;
    *out = MPSGraphTypeMake(inputs[0].dataType, rank, rank < 0 ? NULL : dims);
    return YES;
}

static BOOL inferIndexed(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo out;
    if (!imageIsFloat(inputs[0].dataType) || inputs[1].dataType != MPSDataTypeInt32)
        return imageFail(error, MPSGraphMakeError(@"max pooling gradient needs a floating-point gradient and int32 indices"));
    if (!indexedShape(op, inputs, inputCount, &out, error))
        return NO;
    MPSGraphTypeListAppend(outputs, &out);
    return YES;
}

static BOOL encodeIndexed(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                          NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                          NSError **error)
{
    MPSGraphPoolingGeometry *g = MPSGraphOperationAttributes(op)[@"geometry"];
    MPSGraphPoolParams p;
    MPSGraphTypeInfo pooled;
    if (g->indicesMode == MPSGraphPoolingReturnIndicesNone)
        return imageFail(error, MPSGraphMakeError(@"the descriptor has no return indices mode"));
    if (!describe(g, &outputs[0].type, &p, &pooled, error) || !indexMode(g, &p, error)
        || !imageCount(&outputs[0].type, &p.count, error))
        return NO;
    if (MPSGraphTypeElementCount(&pooled) != MPSGraphTypeElementCount(&inputs[0].type)
        || MPSGraphTypeElementCount(&pooled) != MPSGraphTypeElementCount(&inputs[1].type))
        return imageFail(error, MPSGraphMakeError(@"pooling gradient: the gradient or indices do not have the pooled shape"));
    MPSGraphBinding bindings[3] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return dispatchPool(encoder, MPSGraphPoolMaxIndexedGradient, outputs[0].type.dataType, &p, bindings, 3, error);
}

static const MPSGraphKernel kPoolingKernels[] = {
    { "maxPooling", 0, inferPooling, encodePooling, NULL, &kMax },
    { "maxPoolingIndices", 0, inferPooling, encodePooling, NULL, &kMaxIndices },
    { "avgPooling", 0, inferPooling, encodePooling, NULL, &kAverage },
    { "l2Pooling", 0, inferPooling, encodePooling, NULL, &kL2 },
    { "maxPoolingGradient", 0, inferGradient, encodeGradient, NULL, &kMax },
    { "avgPoolingGradient", 0, inferGradient, encodeGradient, NULL, &kAverage },
    { "l2PoolingGradient", 0, inferGradient, encodeGradient, NULL, &kL2 },
    { "maxPoolingIndexedGradient", 0, inferIndexed, encodeIndexed, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kPoolingKernels)

// ---- descriptors ----

@implementation MPSGraphPooling2DOpDescriptor

@synthesize kernelWidth = _kernelWidth, kernelHeight = _kernelHeight, strideInX = _strideInX, strideInY = _strideInY,
    dilationRateInX = _dilationRateInX, dilationRateInY = _dilationRateInY, paddingLeft = _paddingLeft,
    paddingRight = _paddingRight, paddingTop = _paddingTop, paddingBottom = _paddingBottom,
    paddingStyle = _paddingStyle, dataLayout = _dataLayout, returnIndicesMode = _returnIndicesMode,
    returnIndicesDataType = _returnIndicesDataType, ceilMode = _ceilMode,
    includeZeroPadToAverage = _includeZeroPadToAverage;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _kernelWidth = _kernelHeight = _strideInX = _strideInY = _dilationRateInX = _dilationRateInY = 1;
        _dataLayout = MPSGraphTensorNamedDataLayoutNCHW;
        _returnIndicesDataType = MPSDataTypeInt32;
    }
    return self;
}

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth kernelHeight:(NSUInteger)kernelHeight
                                strideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                          dilationRateInX:(NSUInteger)dilationRateInX dilationRateInY:(NSUInteger)dilationRateInY
                              paddingLeft:(NSUInteger)paddingLeft paddingRight:(NSUInteger)paddingRight
                               paddingTop:(NSUInteger)paddingTop paddingBottom:(NSUInteger)paddingBottom
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                               dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
{
    MPSGraphPooling2DOpDescriptor *d = [[[self alloc] init] autorelease];
    d.kernelWidth = kernelWidth;
    d.kernelHeight = kernelHeight;
    d.strideInX = strideInX;
    d.strideInY = strideInY;
    d.dilationRateInX = dilationRateInX;
    d.dilationRateInY = dilationRateInY;
    d.paddingLeft = paddingLeft;
    d.paddingRight = paddingRight;
    d.paddingTop = paddingTop;
    d.paddingBottom = paddingBottom;
    d.paddingStyle = paddingStyle;
    d.dataLayout = dataLayout;
    return d;
}

+ (instancetype)descriptorWithKernelWidth:(NSUInteger)kernelWidth kernelHeight:(NSUInteger)kernelHeight
                                strideInX:(NSUInteger)strideInX strideInY:(NSUInteger)strideInY
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
                               dataLayout:(MPSGraphTensorNamedDataLayout)dataLayout
{
    return [self descriptorWithKernelWidth:kernelWidth kernelHeight:kernelHeight strideInX:strideInX
                                 strideInY:strideInY dilationRateInX:1 dilationRateInY:1 paddingLeft:0 paddingRight:0
                                paddingTop:0 paddingBottom:0 paddingStyle:paddingStyle dataLayout:dataLayout];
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

- (instancetype)copyWithZone:(NSZone *)zone
{
    MPSGraphPooling2DOpDescriptor *c = [[[self class] allocWithZone:zone] init];
    if (c != nil) {
        c.kernelWidth = _kernelWidth;
        c.kernelHeight = _kernelHeight;
        c.strideInX = _strideInX;
        c.strideInY = _strideInY;
        c.dilationRateInX = _dilationRateInX;
        c.dilationRateInY = _dilationRateInY;
        c.paddingLeft = _paddingLeft;
        c.paddingRight = _paddingRight;
        c.paddingTop = _paddingTop;
        c.paddingBottom = _paddingBottom;
        c.paddingStyle = _paddingStyle;
        c.dataLayout = _dataLayout;
        c.returnIndicesMode = _returnIndicesMode;
        c.returnIndicesDataType = _returnIndicesDataType;
        c.ceilMode = _ceilMode;
        c.includeZeroPadToAverage = _includeZeroPadToAverage;
    }
    return c;
}

@end

@implementation MPSGraphPooling4DOpDescriptor

@synthesize kernelSizes = _kernelSizes, strides = _strides, dilationRates = _dilationRates,
    paddingValues = _paddingValues, paddingStyle = _paddingStyle, returnIndicesMode = _returnIndicesMode,
    returnIndicesDataType = _returnIndicesDataType, ceilMode = _ceilMode,
    includeZeroPadToAverage = _includeZeroPadToAverage;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _kernelSizes = [@[ @1, @1, @1, @1 ] copy];
        _strides = [@[ @1, @1, @1, @1 ] copy];
        _dilationRates = [@[ @1, @1, @1, @1 ] copy];
        _paddingValues = [@[ @0, @0, @0, @0, @0, @0, @0, @0 ] copy];
        _returnIndicesDataType = MPSDataTypeInt32;
    }
    return self;
}

- (void)dealloc
{
    [_kernelSizes release];
    [_strides release];
    [_dilationRates release];
    [_paddingValues release];
    [super dealloc];
}

+ (instancetype)descriptorWithKernelSizes:(NSArray<NSNumber *> *)kernelSizes
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
{
    MPSGraphPooling4DOpDescriptor *d = [[[self alloc] init] autorelease];
    d.kernelSizes = kernelSizes;
    d.paddingStyle = paddingStyle;
    return d;
}

+ (instancetype)descriptorWithKernelSizes:(NSArray<NSNumber *> *)kernelSizes strides:(NSArray<NSNumber *> *)strides
                            dilationRates:(NSArray<NSNumber *> *)dilationRates
                            paddingValues:(NSArray<NSNumber *> *)paddingValues
                             paddingStyle:(MPSGraphPaddingStyle)paddingStyle
{
    MPSGraphPooling4DOpDescriptor *d = [self descriptorWithKernelSizes:kernelSizes paddingStyle:paddingStyle];
    d.strides = strides;
    d.dilationRates = dilationRates;
    d.paddingValues = paddingValues;
    return d;
}

- (instancetype)copyWithZone:(NSZone *)zone
{
    MPSGraphPooling4DOpDescriptor *c = [[[self class] allocWithZone:zone] init];
    if (c != nil) {
        c.kernelSizes = _kernelSizes;
        c.strides = _strides;
        c.dilationRates = _dilationRates;
        c.paddingValues = _paddingValues;
        c.paddingStyle = _paddingStyle;
        c.returnIndicesMode = _returnIndicesMode;
        c.returnIndicesDataType = _returnIndicesDataType;
        c.ceilMode = _ceilMode;
        c.includeZeroPadToAverage = _includeZeroPadToAverage;
    }
    return c;
}

@end

// ---- graph methods ----

@interface MPSGraph (MPSGraphPoolingKernels)
- (MPSGraphTensor *)_pooling:(const char *)kernel inputs:(NSArray<MPSGraphTensor *> *)inputs
                    geometry:(MPSGraphPoolingGeometry *)geometry outputShape:(MPSShape *)outputShape
                        name:(NSString *)name;
- (NSArray<MPSGraphTensor *> *)_poolingIndices:(MPSGraphTensor *)source geometry:(MPSGraphPoolingGeometry *)geometry
                                          name:(NSString *)name;
@end

@implementation MPSGraph (MPSGraphPoolingKernels)

- (MPSGraphTensor *)_pooling:(const char *)kernel inputs:(NSArray<MPSGraphTensor *> *)inputs
                    geometry:(MPSGraphPoolingGeometry *)geometry outputShape:(MPSShape *)outputShape
                        name:(NSString *)name
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject:geometry forKey:@"geometry"];
    if (outputShape != nil)
        attributes[@"outputShape"] = [[outputShape copy] autorelease];
    return [self _tensorWithKernel:kernel inputs:inputs attributes:attributes name:name];
}

- (NSArray<MPSGraphTensor *> *)_poolingIndices:(MPSGraphTensor *)source geometry:(MPSGraphPoolingGeometry *)geometry
                                          name:(NSString *)name
{
    MPSGraphOperation *op = [self _addOperationWithKernel:"maxPoolingIndices" inputs:@[ source ]
                                               attributes:@{ @"geometry": geometry } name:name];
    if (op.outputTensors.count == 2)
        return op.outputTensors;
    MPSGraphTensor *invalid = MPSGraphInvalidOutput(op);
    return @[ invalid, invalid ];
}

@end

#define POOL(kernel, list, geom, shape) \
    return [self _pooling:kernel inputs:list geometry:geom outputShape:shape name:name];

@implementation MPSGraph (PoolingOps)

#define POOL_FORWARD(selector, kernel, Descriptor, geometryOf) \
- (MPSGraphTensor *)selector##WithSourceTensor:(MPSGraphTensor *)source descriptor:(Descriptor *)descriptor \
                                          name:(NSString *)name \
{ \
    POOL(kernel, (@[ source ]), geometryOf(descriptor), nil) \
}

#define POOL_GRADIENT(selector, kernel, Descriptor, geometryOf) \
- (MPSGraphTensor *)selector##WithGradientTensor:(MPSGraphTensor *)gradient sourceTensor:(MPSGraphTensor *)source \
                                      descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    POOL(kernel, (@[ gradient, source ]), geometryOf(descriptor), nil) \
}

#define POOL_INDEXED(dim, Descriptor, geometryOf) \
- (NSArray<MPSGraphTensor *> *)maxPooling##dim##ReturnIndicesWithSourceTensor:(MPSGraphTensor *)source \
                                              descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    return [self _poolingIndices:source geometry:geometryOf(descriptor) name:name]; \
} \
- (MPSGraphTensor *)maxPooling##dim##GradientWithGradientTensor:(MPSGraphTensor *)gradient \
    indicesTensor:(MPSGraphTensor *)indices outputShape:(MPSShape *)outputShape \
    descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    POOL("maxPoolingIndexedGradient", (@[ gradient, indices ]), geometryOf(descriptor), outputShape) \
} \
- (MPSGraphTensor *)maxPooling##dim##GradientWithGradientTensor:(MPSGraphTensor *)gradient \
    indicesTensor:(MPSGraphTensor *)indices outputShapeTensor:(MPSGraphTensor *)outputShape \
    descriptor:(Descriptor *)descriptor name:(NSString *)name \
{ \
    POOL("maxPoolingIndexedGradient", (@[ gradient, indices, outputShape ]), geometryOf(descriptor), nil) \
}

POOL_FORWARD(maxPooling2D, "maxPooling", MPSGraphPooling2DOpDescriptor, geometry2D)
POOL_FORWARD(maxPooling4D, "maxPooling", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_FORWARD(avgPooling2D, "avgPooling", MPSGraphPooling2DOpDescriptor, geometry2D)
POOL_FORWARD(avgPooling4D, "avgPooling", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_FORWARD(L2NormPooling4D, "l2Pooling", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_GRADIENT(maxPooling2DGradient, "maxPoolingGradient", MPSGraphPooling2DOpDescriptor, geometry2D)
POOL_GRADIENT(maxPooling4DGradient, "maxPoolingGradient", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_GRADIENT(avgPooling2DGradient, "avgPoolingGradient", MPSGraphPooling2DOpDescriptor, geometry2D)
POOL_GRADIENT(avgPooling4DGradient, "avgPoolingGradient", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_GRADIENT(L2NormPooling4DGradient, "l2PoolingGradient", MPSGraphPooling4DOpDescriptor, geometry4D)
POOL_INDEXED(2D, MPSGraphPooling2DOpDescriptor, geometry2D)
POOL_INDEXED(4D, MPSGraphPooling4DOpDescriptor, geometry4D)

@end

#pragma clang diagnostic pop
