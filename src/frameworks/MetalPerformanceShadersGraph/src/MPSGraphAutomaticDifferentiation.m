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

// MPSGraphAutomaticDifferentiation: reverse-mode differentiation that adds the gradient operations
// to the graph. The operations between the requested tensors and the primary tensor are visited in
// reverse dependency order; each turns the gradients of its outputs into gradients of its inputs
// (its kernel's gradient function, or the rules below), and the gradients a tensor gets from its
// users are added. A primary tensor with more than one element stands for the sum of its elements.
//
// Two kernels of its own serve the rules: gradientSumTo sums a gradient down to the shape of a
// broadcast operand, and gradientSlice puts a slice's gradient back into zeros of the sliced shape.

#import "MPSGraphKernel.h"
#import "MPSGraphSlice.h"
#import <MetalPerformanceShadersGraph/MPSGraphActivationOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphArithmeticOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphAutomaticDifferentiation.h>
#import <MetalPerformanceShadersGraph/MPSGraphMatrixMultiplicationOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphReductionOps.h>
#import <MetalPerformanceShadersGraph/MPSGraphTensorShapeOps.h>

#include <math.h>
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

// ---- gradientSumTo: inputs (gradient, operand) ----

static BOOL inferLikeOperand(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                             MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo type = inputs[1];
    type.hostData = NULL;
    type.dataType = inputs[0].dataType;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeSumTo(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    const MPSGraphTypeInfo *in = &inputs[0].type, *out = &outputs[0].type;
    int32_t lead = in->rank - out->rank;
    if (lead < 0)
        return fail(error, MPSGraphMakeError(@"gradient of rank %d for a tensor of rank %d", (int)in->rank, (int)out->rank));
    int64_t strides[MPSGRAPH_MAX_RANK];
    if (MPSGraphPackedStrides(in, strides) > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"gradient too large"));

    MPSGraphReduceParams params;
    memset(&params, 0, sizeof(params));
    params.rank = (uint32_t)in->rank;
    params.outCount = 1;
    params.redCount = 1;
    for (int32_t d = 0; d < in->rank; d++) {
        int64_t length = d < lead ? 1 : out->shape[d - lead];
        params.inStride[d] = (uint32_t)strides[d];
        if (length == in->shape[d]) {
            params.outShape[d] = (uint32_t)length;
            params.outCount *= (uint32_t)length;
        } else if (length == 1) {
            params.outShape[d] = 1;
            params.redShape[params.redRank] = (uint32_t)in->shape[d];
            params.redStride[params.redRank] = (uint32_t)strides[d];
            params.redRank++;
            params.redCount *= (uint32_t)in->shape[d];
        } else {
            return fail(error, MPSGraphMakeError(@"gradient of length %lld for a dimension of length %lld",
                                                 (long long)in->shape[d], (long long)length));
        }
    }
    MPSGraphBinding bindings[2] = {
        { inputs[0].buffer, inputs[0].offset },
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLReduce(MPSGraphReduceSum, in->dataType, out->dataType),
                                   "mpsgraph_reduce", bindings, 2, &params, sizeof(params), params.outCount, error);
}

// ---- gradientSlice: inputs (gradient, sliced operand), attributes of the slice ----

static BOOL encodeSliceGradient(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                                NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                                NSError **error)
{
    const MPSGraphTypeInfo *out = &outputs[0].type;
    SliceGeometry g;
    if (!MPSGraphSliceGeometry(op, out, &g, error))
        return NO;
    int64_t strides[MPSGRAPH_MAX_RANK];
    uint64_t total = MPSGraphPackedStrides(out, strides);
    if (total > INT32_MAX)
        return fail(error, MPSGraphMakeError(@"gradient too large"));

    MPSGraphValue zero = inputs[0];
    zero.buffer = [encoder bufferWithLength:8];
    zero.offset = 0;
    if (zero.buffer == nil)
        return fail(error, MPSGraphMakeError(@"cannot allocate a buffer"));
    memset([zero.buffer contents], 0, 8);
    MPSGraphCopyParams fill;
    memset(&fill, 0, sizeof(fill));
    fill.count = (uint32_t)total;
    fill.rank = 1;
    fill.shape[0] = (uint32_t)total;
    fill.dstStride[0] = 1;
    if (!MPSGraphEncodeStridedCopy(encoder, &zero, &outputs[0], &fill, error))
        return NO;

    MPSGraphCopyParams params;
    memset(&params, 0, sizeof(params));
    params.rank = (uint32_t)out->rank;
    uint64_t count = 1;
    int64_t offset = 0;
    for (int32_t d = out->rank - 1; d >= 0; d--) {
        params.shape[d] = (uint32_t)g.length[d];
        params.srcStride[d] = (int32_t)count;
        params.dstStride[d] = (int32_t)(strides[d] * g.step[d]);
        offset += g.start[d] * strides[d];
        count *= (uint64_t)g.length[d];
    }
    if (count == 0)
        return YES;
    params.count = (uint32_t)count;
    params.dstOffset = (int32_t)offset;
    return MPSGraphEncodeStridedCopy(encoder, &inputs[0], &outputs[0], &params, error);
}

static const MPSGraphKernel kGradientKernels[] = {
    { "gradientSumTo", 0, inferLikeOperand, encodeSumTo, NULL, NULL, NULL },
    { "gradientSlice", 0, inferLikeOperand, encodeSliceGradient, NULL, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kGradientKernels)

// ---- building blocks for the rules ----

static BOOL isFloatTensor(MPSGraphTensor *tensor)
{
    return MPSGraphTypeClassOf(tensor.dataType) == MPSGraphTypeClassFloat;
}

static BOOL shapeIsStatic(MPSShape *shape)
{
    if (shape == nil)
        return NO;
    for (NSNumber *dim in shape) {
        if (dim.longLongValue < 0)
            return NO;
    }
    return YES;
}

static MPSGraphTensor *scalar(MPSGraph *g, double value, MPSDataType type)
{
    return [g constantWithScalar:value shape:@[] dataType:type];
}

// A tensor of like's shape filled with value.
static MPSGraphTensor *filled(MPSGraph *g, double value, MPSGraphTensor *like)
{
    if (shapeIsStatic(like.shape))
        return [g constantWithScalar:value shape:like.shape dataType:like.dataType];
    return [g broadcastTensor:scalar(g, value, like.dataType) toShapeTensor:[g shapeOfTensor:like name:nil] name:nil];
}

static MPSGraphTensor *sumTo(MPSGraph *g, MPSGraphTensor *gradient, MPSGraphTensor *like)
{
    return [g _tensorWithKernel:"gradientSumTo" inputs:@[ gradient, like ] attributes:nil name:nil];
}

static MPSGraphTensor *broadcastLike(MPSGraph *g, MPSGraphTensor *tensor, MPSGraphTensor *like)
{
    return [g broadcastTensor:tensor toShapeTensor:[g shapeOfTensor:like name:nil] name:nil];
}

static MPSGraphTensor *reshapeLike(MPSGraph *g, MPSGraphTensor *tensor, MPSGraphTensor *like)
{
    return [g reshapeTensor:tensor withShapeTensor:[g shapeOfTensor:like name:nil] name:nil];
}

#define ADD(a, b) [g additionWithPrimaryTensor:(a) secondaryTensor:(b) name:nil]
#define SUB(a, b) [g subtractionWithPrimaryTensor:(a) secondaryTensor:(b) name:nil]
#define MUL(a, b) [g multiplicationWithPrimaryTensor:(a) secondaryTensor:(b) name:nil]
#define DIV(a, b) [g divisionWithPrimaryTensor:(a) secondaryTensor:(b) name:nil]
#define NEG(a) [g negativeWithTensor:(a) name:nil]
#define SQUARE(a) [g squareWithTensor:(a) name:nil]
#define SQRT(a) [g squareRootWithTensor:(a) name:nil]
#define SELECT(p, a, b) [g selectWithPredicateTensor:(p) truePredicateTensor:(a) falsePredicateTensor:(b) name:nil]
#define K(v) scalar(g, (v), y.dataType)

// ---- elementwise rules ----

// The gradient of a one-operand function, or nil when it is not one of those below.
static MPSGraphTensor *unaryGradient(MPSGraph *g, const char *name, MPSGraphTensor *d, MPSGraphTensor *x,
                                     MPSGraphTensor *y)
{
#define IS(n) (strcmp(name, n) == 0)
    if (IS("identity") || IS("readVariable"))
        return d;
    if (IS("negative"))
        return NEG(d);
    if (IS("square") || IS("absoluteSquare"))
        return MUL(d, MUL(K(2), x));
    if (IS("squareRoot"))
        return DIV(d, MUL(K(2), y));
    if (IS("reciprocal"))
        return NEG(MUL(d, SQUARE(y)));
    if (IS("reciprocalSquareRoot"))
        return MUL(MUL(d, K(-0.5)), MUL(y, SQUARE(y)));
    if (IS("exponent"))
        return MUL(d, y);
    if (IS("exponentBase2"))
        return MUL(d, MUL(y, K(M_LN2)));
    if (IS("exponentBase10"))
        return MUL(d, MUL(y, K(M_LN10)));
    if (IS("logarithm"))
        return DIV(d, x);
    if (IS("logarithmBase2"))
        return DIV(d, MUL(x, K(M_LN2)));
    if (IS("logarithmBase10"))
        return DIV(d, MUL(x, K(M_LN10)));
    if (IS("absolute"))
        return MUL(d, [g signWithTensor:x name:nil]);
    if (IS("sin"))
        return MUL(d, [g cosWithTensor:x name:nil]);
    if (IS("cos"))
        return NEG(MUL(d, [g sinWithTensor:x name:nil]));
    if (IS("tan"))
        return MUL(d, ADD(K(1), SQUARE(y)));
    if (IS("sinh"))
        return MUL(d, [g coshWithTensor:x name:nil]);
    if (IS("cosh"))
        return MUL(d, [g sinhWithTensor:x name:nil]);
    if (IS("tanh"))
        return MUL(d, SUB(K(1), SQUARE(y)));
    if (IS("asin"))
        return DIV(d, SQRT(SUB(K(1), SQUARE(x))));
    if (IS("acos"))
        return NEG(DIV(d, SQRT(SUB(K(1), SQUARE(x)))));
    if (IS("atan"))
        return DIV(d, ADD(K(1), SQUARE(x)));
    if (IS("asinh"))
        return DIV(d, SQRT(ADD(SQUARE(x), K(1))));
    if (IS("acosh"))
        return DIV(d, SQRT(SUB(SQUARE(x), K(1))));
    if (IS("atanh"))
        return DIV(d, SUB(K(1), SQUARE(x)));
    if (IS("erf"))
        return MUL(MUL(d, K(M_2_SQRTPI)), [g exponentWithTensor:NEG(SQUARE(x)) name:nil]);
    if (IS("reLU"))
        return [g reLUGradientWithIncomingGradient:d sourceTensor:x name:nil];
    if (IS("sigmoid"))
        return [g sigmoidGradientWithIncomingGradient:d sourceTensor:x name:nil];
    return nil;
#undef IS
}

static BOOL isFlat(const char *name)
{
    static const char *const names[] = { "sign", "ceil", "floor", "round", "rint", "truncate" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcmp(name, names[i]) == 0)
            return YES;
    }
    return NO;
}

// The gradients of a two-operand function before summing down broadcast dimensions.
static NSArray *binaryGradient(MPSGraph *g, const char *name, MPSGraphTensor *d, MPSGraphTensor *a,
                               MPSGraphTensor *b, MPSGraphTensor *y)
{
#define IS(n) (strcmp(name, n) == 0)
    if (IS("addition"))
        return @[ d, d ];
    if (IS("subtraction"))
        return @[ d, NEG(d) ];
    if (IS("multiplication"))
        return @[ MUL(d, b), MUL(d, a) ];
    if (IS("division"))
        return @[ DIV(d, b), NEG(DIV(MUL(d, y), b)) ];
    if (IS("divisionNoNaN"))
        return @[ [g divisionNoNaNWithPrimaryTensor:d secondaryTensor:b name:nil],
                  NEG([g divisionNoNaNWithPrimaryTensor:MUL(d, y) secondaryTensor:b name:nil]) ];
    if (IS("power")) {
        MPSGraphTensor *lower = [g powerWithPrimaryTensor:a secondaryTensor:SUB(b, K(1)) name:nil];
        return @[ MUL(d, MUL(b, lower)), MUL(d, MUL(y, [g logarithmWithTensor:a name:nil])) ];
    }
    if (IS("modulo"))
        return @[ d, NEG(MUL(d, [g truncateWithTensor:DIV(a, b) name:nil])) ];
    if (IS("floorModulo"))
        return @[ d, NEG(MUL(d, [g floorWithTensor:DIV(a, b) name:nil])) ];
    if (IS("atan2")) {
        MPSGraphTensor *norm = ADD(SQUARE(a), SQUARE(b));
        return @[ DIV(MUL(d, b), norm), NEG(DIV(MUL(d, a), norm)) ];
    }
    // the whole gradient goes to the chosen operand, the first one when they are equal
    if (IS("maximum") || IS("maximumWithNaNPropagation")) {
        MPSGraphTensor *first = [g greaterThanOrEqualToWithPrimaryTensor:a secondaryTensor:b name:nil];
        return @[ SELECT(first, d, K(0)), SELECT(first, K(0), d) ];
    }
    if (IS("minimum") || IS("minimumWithNaNPropagation")) {
        MPSGraphTensor *first = [g lessThanOrEqualToWithPrimaryTensor:a secondaryTensor:b name:nil];
        return @[ SELECT(first, d, K(0)), SELECT(first, K(0), d) ];
    }
    if (IS("leakyReLU")) {
        MPSGraphTensor *positive = [g greaterThanWithPrimaryTensor:a secondaryTensor:scalar(g, 0, a.dataType) name:nil];
        return @[ [g leakyReLUGradientWithIncomingGradient:d sourceTensor:a alphaTensor:b name:nil],
                  SELECT(positive, K(0), MUL(d, a)) ];
    }
    return nil;
#undef IS
}

// ---- reductions ----

static MPSGraphTensor *reduceAgain(MPSGraph *g, MPSGraphTensor *tensor, NSArray *axes, BOOL product)
{
    return product ? [g reductionProductWithTensor:tensor axes:axes name:nil]
                   : [g reductionSumWithTensor:tensor axes:axes name:nil];
}

static MPSGraphTensor *reductionGradient(MPSGraph *g, const char *name, NSArray *axes, MPSGraphTensor *d,
                                         MPSGraphTensor *x, MPSGraphTensor *y)
{
    if (strcmp(name, "reductionSum") == 0)
        return broadcastLike(g, d, x);
    if (strcmp(name, "reductionProduct") == 0) {
        // the product of the other elements: y / x, except that zeros need the product of the
        // non-zero elements, and two zeros leave nothing
        MPSGraphTensor *isZero = [g equalWithPrimaryTensor:x secondaryTensor:scalar(g, 0, x.dataType) name:nil];
        MPSGraphTensor *nonZero = SELECT(isZero, scalar(g, 1, x.dataType), x);
        MPSGraphTensor *product = broadcastLike(g, reduceAgain(g, nonZero, axes, YES), x);
        MPSGraphTensor *zeros = [g castTensor:isZero toType:x.dataType name:nil];
        MPSGraphTensor *count = broadcastLike(g, reduceAgain(g, zeros, axes, NO), x);
        MPSGraphTensor *none = [g equalWithPrimaryTensor:count secondaryTensor:K(0) name:nil];
        MPSGraphTensor *one = [g equalWithPrimaryTensor:count secondaryTensor:K(1) name:nil];
        MPSGraphTensor *only = [g logicalANDWithPrimaryTensor:one secondaryTensor:isZero name:nil];
        MPSGraphTensor *others = SELECT(none, DIV(product, nonZero), SELECT(only, product, K(0)));
        return MUL(broadcastLike(g, d, x), others);
    }
    if (strncmp(name, "reductionMax", 12) == 0 || strncmp(name, "reductionMin", 12) == 0) {
        // elements equal to the extreme value share the gradient
        MPSGraphTensor *chosen = [g equalWithPrimaryTensor:x secondaryTensor:broadcastLike(g, y, x) name:nil];
        MPSGraphTensor *mask = [g castTensor:chosen toType:x.dataType name:nil];
        MPSGraphTensor *count = broadcastLike(g, reduceAgain(g, mask, axes, NO), x);
        return DIV(MUL(broadcastLike(g, d, x), mask), count);
    }
    return nil;
}

// ---- matrix multiplication ----

static MPSGraphTensor *transposeMatrices(MPSGraph *g, MPSGraphTensor *tensor)
{
    NSUInteger rank = tensor.shape.count;
    return [g transposeTensor:tensor dimension:rank - 2 withDimension:rank - 1 name:nil];
}

static NSArray *matmulGradient(MPSGraph *g, MPSGraphTensor *d, MPSGraphTensor *a, MPSGraphTensor *b, NSError **error)
{
    if (a.shape == nil || b.shape == nil) {
        fail(error, MPSGraphMakeError(@"the gradient of a matrix multiplication needs operands of known rank"));
        return nil;
    }
    BOOL aVector = a.shape.count == 1, bVector = b.shape.count == 1;
    MPSGraphTensor *am = aVector ? [g expandDimsOfTensor:a axis:0 name:nil] : a;
    MPSGraphTensor *bm = bVector ? [g expandDimsOfTensor:b axis:1 name:nil] : b;
    // give the gradient back the dimensions dropped for vector operands
    MPSGraphTensor *dm = d;
    if (aVector && bVector)
        dm = [g expandDimsOfTensor:d axes:@[ @-2, @-1 ] name:nil];
    else if (aVector)
        dm = [g expandDimsOfTensor:d axis:-2 name:nil];
    else if (bVector)
        dm = [g expandDimsOfTensor:d axis:-1 name:nil];

    // for a vector operand the dimension of length 1 is a leading one, which sumTo adds up
    MPSGraphTensor *da = [g matrixMultiplicationWithPrimaryTensor:dm secondaryTensor:transposeMatrices(g, bm) name:nil];
    MPSGraphTensor *db = [g matrixMultiplicationWithPrimaryTensor:transposeMatrices(g, am) secondaryTensor:dm name:nil];
    if (bVector)
        db = [g squeezeTensor:db axis:-1 name:nil];
    return @[ sumTo(g, da, a), sumTo(g, db, b) ];
}

// ---- shape operations ----

// The part of gradient that belongs to operand index of count joined along axis: from start, step
// apart, length long; every other dimension whole.
static MPSGraphTensor *section(MPSGraph *g, MPSGraphTensor *gradient, NSInteger axis, int64_t start,
                               int64_t length, int64_t step)
{
    NSUInteger rank = gradient.shape.count;
    NSMutableArray *starts = [NSMutableArray array], *ends = [NSMutableArray array], *strides = [NSMutableArray array];
    uint32_t wholeMask = 0;
    for (NSUInteger d = 0; d < rank; d++) {
        BOOL cut = (NSInteger)d == axis;
        [starts addObject:@(cut ? start : 0)];
        [ends addObject:@(cut ? start + (length - 1) * step + 1 : 0)];
        [strides addObject:@(cut ? step : 1)];
        if (!cut)
            wholeMask |= 1u << d;
    }
    return [g sliceTensor:gradient starts:starts ends:ends strides:strides startMask:wholeMask endMask:wholeMask
              squeezeMask:0 name:nil];
}

static NSArray *joinGradient(MPSGraph *g, MPSGraphOperation *op, BOOL stack, MPSGraphTensor *d, NSError **error)
{
    NSArray<MPSGraphTensor *> *inputs = op.inputTensors;
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    BOOL interleave = !stack && [attributes[@"interleave"] boolValue];
    NSInteger axis = [attributes[@"axis"] integerValue];
    if (d.shape == nil) {
        fail(error, MPSGraphMakeError(@"the gradient of a concatenation needs tensors of known rank"));
        return nil;
    }
    if (axis < 0)
        axis += (NSInteger)d.shape.count;
    NSMutableArray *result = [NSMutableArray array];
    int64_t position = 0;
    for (NSUInteger i = 0; i < inputs.count; i++) {
        MPSGraphTensor *x = inputs[i];
        int64_t length = 1;
        if (!stack) {
            NSInteger xAxis = axis - (NSInteger)(d.shape.count - x.shape.count);
            length = x.shape != nil && xAxis >= 0 ? x.shape[xAxis].longLongValue : -1;
            if (length < 0) {
                fail(error, MPSGraphMakeError(@"the gradient of a concatenation needs known lengths along its axis"));
                return nil;
            }
        }
        MPSGraphTensor *part;
        if (length == 0)
            part = filled(g, 0, x);
        else if (interleave)
            part = section(g, d, axis, (int64_t)i, length, (int64_t)inputs.count);
        else
            part = section(g, d, axis, position, length, 1);
        position += length;
        if (length != 0)
            part = stack ? reshapeLike(g, part, x) : sumTo(g, part, x);
        [result addObject:part];
    }
    return result;
}

static MPSGraphTensor *tileGradient(MPSGraph *g, MPSGraphOperation *op, MPSGraphTensor *d, NSError **error)
{
    MPSGraphTensor *x = op.inputTensors[0];
    NSArray<NSNumber *> *multiplier = MPSGraphOperationAttributes(op)[@"multiplier"];
    if (!shapeIsStatic(x.shape) || x.shape.count * 2 > MPSGRAPH_MAX_RANK || multiplier.count != x.shape.count) {
        fail(error, MPSGraphMakeError(@"the gradient of tile needs a static shape of at most %d dimensions",
                                      MPSGRAPH_MAX_RANK / 2));
        return nil;
    }
    // split every dimension into (repetition, element) and add up the repetitions
    NSMutableArray *split = [NSMutableArray array], *axes = [NSMutableArray array];
    for (NSUInteger i = 0; i < x.shape.count; i++) {
        [axes addObject:@(split.count)];
        [split addObject:multiplier[i]];
        [split addObject:x.shape[i]];
    }
    MPSGraphTensor *parts = [g reshapeTensor:d withShape:split name:nil];
    if (axes.count > 0)
        parts = [g reductionSumWithTensor:parts axes:axes name:nil];
    return [g reshapeTensor:parts withShape:x.shape name:nil];
}

// ---- one operation ----

static NSArray *nothing(NSUInteger count)
{
    NSMutableArray *result = [NSMutableArray arrayWithCapacity:count];
    for (NSUInteger i = 0; i < count; i++)
        [result addObject:[NSNull null]];
    return result;
}

static NSArray *builtinGradient(MPSGraph *g, MPSGraphOperation *op, NSArray *outputGradients, NSError **error)
{
    const char *name = MPSGraphOperationKernel(op)->name;
    NSArray<MPSGraphTensor *> *in = op.inputTensors;
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    MPSGraphTensor *y = op.outputTensors[0];
    MPSGraphTensor *d = outputGradients[0] == [NSNull null] ? nil : outputGradients[0];
    NSMutableArray *result = [NSMutableArray arrayWithArray:nothing(in.count)];

    if (strcmp(name, "split") == 0) {
        NSMutableArray *parts = [NSMutableArray array];
        for (NSUInteger i = 0; i < outputGradients.count; i++)
            [parts addObject:outputGradients[i] == [NSNull null] ? filled(g, 0, op.outputTensors[i]) : outputGradients[i]];
        result[0] = [g concatTensors:parts dimension:[attributes[@"axis"] integerValue] name:nil];
        return result;
    }
    if (d == nil || isFlat(name))
        return result;

    if (strcmp(name, "cast") == 0) {
        if (isFloatTensor(in[0]))
            result[0] = [g castTensor:d toType:in[0].dataType name:nil];
        return result;
    }
    if (strncmp(name, "reduction", 9) == 0) {
        MPSGraphTensor *gradient = reductionGradient(g, name, attributes[@"axes"], d, in[0], y);
        if (gradient != nil) {
            result[0] = gradient;
            return result;
        }
    }
    if (strcmp(name, "matrixMultiplication") == 0)
        return matmulGradient(g, d, in[0], in[1], error);
    if (strcmp(name, "reshape") == 0 || strcmp(name, "squeeze") == 0 || strcmp(name, "expandDims") == 0 ||
        strcmp(name, "flatten2D") == 0) {
        result[0] = reshapeLike(g, d, in[0]);
        return result;
    }
    if (strcmp(name, "transpose") == 0) {
        NSArray<NSNumber *> *permutation = attributes[@"permutation"];
        NSMutableArray *inverse = [NSMutableArray arrayWithArray:permutation];
        for (NSUInteger i = 0; i < permutation.count; i++) {
            NSInteger axis = permutation[i].integerValue;
            inverse[axis < 0 ? axis + (NSInteger)permutation.count : axis] = @(i);
        }
        result[0] = [g transposeTensor:d permutation:inverse name:nil];
        return result;
    }
    if (strcmp(name, "slice") == 0) {
        result[0] = [g _tensorWithKernel:"gradientSlice" inputs:@[ d, in[0] ] attributes:attributes name:nil];
        return result;
    }
    if (strcmp(name, "concat") == 0 || strcmp(name, "stack") == 0)
        return joinGradient(g, op, name[0] == 's', d, error);
    if (strcmp(name, "tile") == 0) {
        MPSGraphTensor *gradient = tileGradient(g, op, d, error);
        if (gradient == nil)
            return nil;
        result[0] = gradient;
        return result;
    }
    if (strcmp(name, "broadcast") == 0) {
        result[0] = sumTo(g, d, in[0]);
        return result;
    }
    if (strcmp(name, "reverse") == 0) {
        if (in.count > 1)
            result[0] = [g reverseTensor:d axesTensor:in[1] name:nil];
        else if (attributes[@"axes"] != nil)
            result[0] = [g reverseTensor:d axes:attributes[@"axes"] name:nil];
        else
            result[0] = [g reverseTensor:d name:nil];
        return result;
    }
    if (strcmp(name, "select") == 0) {
        result[1] = sumTo(g, SELECT(in[0], d, K(0)), in[1]);
        result[2] = sumTo(g, SELECT(in[0], K(0), d), in[2]);
        return result;
    }
    if (strcmp(name, "clamp") == 0) {
        MPSGraphTensor *below = [g lessThanWithPrimaryTensor:in[0] secondaryTensor:in[1] name:nil];
        MPSGraphTensor *above = [g greaterThanWithPrimaryTensor:in[0] secondaryTensor:in[2] name:nil];
        result[0] = sumTo(g, SELECT(below, K(0), SELECT(above, K(0), d)), in[0]);
        result[1] = sumTo(g, SELECT(below, d, K(0)), in[1]);
        result[2] = sumTo(g, SELECT(above, d, K(0)), in[2]);
        return result;
    }
    if (in.count == 1) {
        MPSGraphTensor *gradient = unaryGradient(g, name, d, in[0], y);
        if (gradient != nil) {
            result[0] = gradient;
            return result;
        }
    }
    if (in.count == 2) {
        NSArray *gradients = binaryGradient(g, name, d, in[0], in[1], y);
        if (gradients != nil)
            return @[ sumTo(g, gradients[0], in[0]), sumTo(g, gradients[1], in[1]) ];
    }
    fail(error, MPSGraphMakeError(@"%s has no gradient", name));
    return nil;
}

// ---- the walk ----

static NSValue *keyFor(id object)
{
    return [NSValue valueWithPointer:(const void *)object];
}

// Operations the tensor depends on, each after everything it depends on.
static NSArray<MPSGraphOperation *> *ancestors(MPSGraphTensor *tensor)
{
    NSMutableArray<MPSGraphOperation *> *order = [NSMutableArray array];
    NSMutableArray<MPSGraphOperation *> *stack = [NSMutableArray array];
    NSMutableSet *entered = [NSMutableSet set], *done = [NSMutableSet set];
    if (tensor.operation != nil)
        [stack addObject:tensor.operation];
    while (stack.count > 0) {
        MPSGraphOperation *op = stack.lastObject;
        NSValue *key = keyFor(op);
        if ([done containsObject:key]) {
            [stack removeLastObject];
        } else if (![entered containsObject:key]) {
            [entered addObject:key];
            for (MPSGraphTensor *input in op.inputTensors) {
                if (input.operation != nil && ![entered containsObject:keyFor(input.operation)])
                    [stack addObject:input.operation];
            }
        } else {
            [stack removeLastObject];
            [done addObject:key];
            [order addObject:op];
        }
    }
    return order;
}

@implementation MPSGraph (MPSGraphAutomaticDifferentiation)

- (NSDictionary<MPSGraphTensor *, MPSGraphTensor *> *)gradientForPrimaryTensor:(MPSGraphTensor *)primaryTensor
                                                                   withTensors:(NSArray<MPSGraphTensor *> *)tensors
                                                                          name:(NSString *)name
{
    NSArray<MPSGraphOperation *> *order = ancestors(primaryTensor);

    // the tensors that depend on a requested one: the only ones a gradient has to reach
    NSMutableSet *needed = [NSMutableSet set];
    for (MPSGraphTensor *tensor in tensors)
        [needed addObject:keyFor(tensor)];
    NSMutableSet *dependent = [NSMutableSet setWithSet:needed];
    for (MPSGraphOperation *op in order) {
        for (MPSGraphTensor *input in op.inputTensors) {
            if ([dependent containsObject:keyFor(input)]) {
                for (MPSGraphTensor *output in op.outputTensors)
                    [dependent addObject:keyFor(output)];
                break;
            }
        }
    }

    NSMutableDictionary *gradients = [NSMutableDictionary dictionary];
    gradients[keyFor(primaryTensor)] = filled(self, 1, primaryTensor);

    for (MPSGraphOperation *op in order.reverseObjectEnumerator) {
        BOOL wanted = NO;
        for (MPSGraphTensor *input in op.inputTensors)
            wanted = wanted || [dependent containsObject:keyFor(input)];
        if (!wanted)
            continue;
        NSMutableArray *outputGradients = [NSMutableArray array];
        BOOL reached = NO;
        for (MPSGraphTensor *output in op.outputTensors) {
            id gradient = gradients[keyFor(output)];
            reached = reached || gradient != nil;
            [outputGradients addObject:gradient ?: [NSNull null]];
        }
        if (!reached || !isFloatTensor(op.outputTensors[0]))
            continue;

        const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
        NSError *error = nil;
        NSArray *inputGradients = nil;
        if (kernel != NULL && kernel->gradient != NULL)
            inputGradients = kernel->gradient(self, op, outputGradients, &error);
        else if (kernel != NULL)
            inputGradients = builtinGradient(self, op, outputGradients, &error);

        for (NSUInteger i = 0; i < op.inputTensors.count; i++) {
            MPSGraphTensor *input = op.inputTensors[i];
            if (![dependent containsObject:keyFor(input)] || !isFloatTensor(input))
                continue;
            id gradient;
            if (inputGradients == nil) {
                // No kernel has this name: the tensor's run fails instead of giving a wrong value.
                NSLog(@"MPSGraph: cannot differentiate operation %@: %@", op.name, error.localizedDescription);
                gradient = [self _tensorWithKernel:"missingGradient" inputs:@[] attributes:nil name:nil];
            } else {
                gradient = inputGradients[i];
            }
            if (gradient == [NSNull null])
                continue;
            MPSGraphTensor *previous = gradients[keyFor(input)];
            gradients[keyFor(input)] = previous == nil
                ? gradient
                : [self additionWithPrimaryTensor:previous secondaryTensor:gradient name:nil];
        }
    }

    // a tensor the primary tensor does not depend on has a gradient of zero
    NSMutableDictionary *result = [NSMutableDictionary dictionaryWithCapacity:tensors.count];
    for (MPSGraphTensor *tensor in tensors)
        result[tensor] = gradients[keyFor(tensor)] ?: filled(self, 0, tensor);
    return result;
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
