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

// MPSGraphRNNOps: single-gate, LSTM and GRU layers over [time, batch, features], forward and
// gradient. The kernels run one dispatch per time step on float32 copies of the operands. The
// training state holds, per step and direction, the gates' values in weight order (the single-gate
// RNN stores the value before its activation); it is what the gradient operations read back.

#import "MPSGraphKernel.h"
#import "MPSGraphFlowMSL.h"
#import <MetalPerformanceShadersGraph/MPSGraphRNNOps.h>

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

// The position of the operand with that role, or -1.
static NSInteger roleIndex(NSDictionary *attributes, NSString *role)
{
    NSUInteger index = [attributes[@"roles"] indexOfObject:role];
    return index == NSNotFound ? -1 : (NSInteger)index;
}

static BOOL isFloatType(MPSDataType type)
{
    return type == MPSDataTypeFloat32 || type == MPSDataTypeFloat16;
}

// ---- inference ----

static BOOL inferRNN(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                     MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (!isFloatType(inputs[i].dataType))
            return fail(error, MPSGraphMakeError(@"RNN operands must be float32 or float16, got 0x%x",
                                                 (unsigned)inputs[i].dataType));
    }
    if ([attributes[@"gradient"] boolValue]) {
        for (NSString *role in attributes[@"gradientsOf"]) {
            MPSGraphTypeInfo type = inputs[roleIndex(attributes, role)];
            type.hostData = NULL;
            MPSGraphTypeListAppend(outputs, &type);
        }
        return YES;
    }
    const MPSGraphTypeInfo *source = &inputs[roleIndex(attributes, @"source")];
    const MPSGraphTypeInfo *weights = &inputs[roleIndex(attributes, @"R")];
    if (source->rank >= 0 && source->rank != 3)
        return fail(error, MPSGraphMakeError(@"an RNN source has shape [T, N, I]"));
    int64_t dirs = [attributes[@"dirs"] longLongValue];
    int64_t gates = [attributes[@"gates"] longLongValue];
    int64_t units = weights->rank >= 2 ? weights->shape[weights->rank - 1] : -1;
    if (units >= 0 && weights->rank >= 2 && weights->shape[weights->rank - 2] >= 0 &&
        weights->shape[weights->rank - 2] != gates * units)
        return fail(error, MPSGraphMakeError(@"recurrent weights must have shape [%lld * H, H]", (long long)gates));
    int64_t shape[3] = { -1, -1, units < 0 ? -1 : dirs * units };
    if (source->rank == 3) {
        shape[0] = source->shape[0];
        shape[1] = source->shape[1];
    }
    MPSGraphTypeInfo type = MPSGraphTypeMake(source->dataType, 3, shape);
    MPSGraphTypeListAppend(outputs, &type);
    if ([attributes[@"producesCell"] boolValue])
        MPSGraphTypeListAppend(outputs, &type);
    if ([attributes[@"training"] boolValue]) {
        if (shape[2] >= 0)
            type.shape[2] = shape[2] * gates;
        MPSGraphTypeListAppend(outputs, &type);
    }
    return YES;
}

// ---- encoding helpers ----

typedef struct RNNContext {
    MPSGraphEncoder *encoder;
    NSDictionary *attributes;
    const MPSGraphValue *inputs;
    MPSGraphRNNParams params;
    uint32_t reverse; // unidirectional, reversed time
} RNNContext;

static BOOL newFloats(MPSGraphEncoder *encoder, int64_t count, MPSGraphValue *value, NSError **error)
{
    value->type = MPSGraphTypeMake(MPSDataTypeFloat32, 1, &count);
    value->offset = 0;
    value->buffer = nil;
    if (count >= 0 && count <= INT32_MAX)
        value->buffer = [encoder bufferWithLength:(NSUInteger)count * sizeof(float)];
    if (value->buffer == nil || [value->buffer contents] == NULL)
        return fail(error, MPSGraphMakeError(@"cannot allocate an RNN buffer of %lld values", (long long)count));
    // the CPU fills new buffers before anything on the GPU uses them
    memset([value->buffer contents], 0, (size_t)count * sizeof(float));
    return YES;
}

// The operand with that role as float32, or zeros when it was not given; count elements either way.
static BOOL operandFloats(RNNContext *rnn, NSString *role, int64_t count, MPSGraphValue *value, NSError **error)
{
    NSInteger index = roleIndex(rnn->attributes, role);
    if (index < 0)
        return newFloats(rnn->encoder, count, value, error);
    const MPSGraphValue *input = &rnn->inputs[index];
    if (MPSGraphTypeElementCount(&input->type) != count)
        return fail(error, MPSGraphMakeError(@"RNN operand %@ has %lld elements, expected %lld", role,
                                             (long long)MPSGraphTypeElementCount(&input->type), (long long)count));
    *value = *input;
    if (input->type.dataType == MPSDataTypeFloat32)
        return YES;
    value->type.dataType = MPSDataTypeFloat32;
    value->offset = 0;
    value->buffer = [rnn->encoder bufferWithLength:(NSUInteger)count * sizeof(float)];
    if (value->buffer == nil)
        return fail(error, MPSGraphMakeError(@"cannot allocate an RNN buffer"));
    return MPSGraphEncodeContiguousCopy(rnn->encoder, input, value, error);
}

// Sizes from the source and the recurrent weights.
static BOOL rnnSizes(RNNContext *rnn, NSError **error)
{
    MPSGraphRNNParams *p = &rnn->params;
    const MPSGraphTypeInfo *source = &rnn->inputs[roleIndex(rnn->attributes, @"source")].type;
    const MPSGraphTypeInfo *weights = &rnn->inputs[roleIndex(rnn->attributes, @"R")].type;
    if (source->rank != 3 || weights->rank < 2)
        return fail(error, MPSGraphMakeError(@"an RNN source has shape [T, N, I] and its recurrent weights at least two dimensions"));
    NSArray *activations = rnn->attributes[@"activations"];
    p->kind = [rnn->attributes[@"kind"] unsignedIntValue];
    p->dirs = [rnn->attributes[@"dirs"] unsignedIntValue];
    p->gates = [rnn->attributes[@"gates"] unsignedIntValue];
    for (NSUInteger i = 0; i < 4; i++)
        p->activation[i] = [activations[i] unsignedIntValue];
    p->outputActivation = [rnn->attributes[@"outputActivation"] unsignedIntValue];
    p->gi = [rnn->attributes[@"gi"] unsignedIntValue];
    p->gf = [rnn->attributes[@"gf"] unsignedIntValue];
    p->gz = [rnn->attributes[@"gz"] unsignedIntValue];
    p->go = [rnn->attributes[@"go"] unsignedIntValue];
    p->gr = [rnn->attributes[@"gr"] unsignedIntValue];
    p->flipZ = [rnn->attributes[@"flipZ"] unsignedIntValue];
    p->resetAfter = [rnn->attributes[@"resetAfter"] unsignedIntValue];
    rnn->reverse = [rnn->attributes[@"reverse"] unsignedIntValue];
    int64_t T = source->shape[0], N = source->shape[1], X = source->shape[2];
    int64_t H = weights->shape[weights->rank - 1];
    int64_t units = (int64_t)p->dirs * p->gates * H;
    if (H <= 0 || MPSGraphTypeElementCount(weights) != units * H)
        return fail(error, MPSGraphMakeError(@"recurrent weights do not have shape [%u * H, H] per direction", p->gates));
    // bounds the sizes of every buffer the layer needs
    if (T > INT32_MAX || N > INT32_MAX || X > INT32_MAX || T * N > INT32_MAX / (units > X ? units : X ? X : 1))
        return fail(error, MPSGraphMakeError(@"RNN sizes are too large"));
    p->T = (uint32_t)T;
    p->N = (uint32_t)N;
    p->H = (uint32_t)H;
    p->X = (uint32_t)X;
    p->hasWeights = roleIndex(rnn->attributes, @"W") >= 0;
    if (!p->hasWeights && X != units)
        return fail(error, MPSGraphMakeError(@"without input weights the source needs %lld features, has %lld",
                                             (long long)units, (long long)X));
    return YES;
}

// The mask broadcast to [N, dirs * H]; ones without one.
static BOOL maskFloats(RNNContext *rnn, MPSGraphValue *mask, NSError **error)
{
    MPSGraphRNNParams *p = &rnn->params;
    int64_t width = (int64_t)p->dirs * p->H, count = (int64_t)p->N * width;
    if (!newFloats(rnn->encoder, count, mask, error))
        return NO;
    NSInteger index = roleIndex(rnn->attributes, @"mask");
    if (index < 0) {
        float *values = [mask->buffer contents];
        for (int64_t i = 0; i < count; i++)
            values[i] = 1.0f;
        return YES;
    }
    const MPSGraphValue *given = &rnn->inputs[index];
    if (given->type.rank > 2)
        return fail(error, MPSGraphMakeError(@"an RNN mask broadcasts to [N, H]"));
    int64_t rows = given->type.rank == 2 ? given->type.shape[0] : 1;
    int64_t columns = given->type.rank >= 1 ? given->type.shape[given->type.rank - 1] : 1;
    if ((rows != 1 && rows != p->N) || (columns != 1 && columns != width))
        return fail(error, MPSGraphMakeError(@"an RNN mask of %lld by %lld does not broadcast to %u by %lld",
                                             (long long)rows, (long long)columns, p->N, (long long)width));
    MPSGraphCopyParams copy;
    memset(&copy, 0, sizeof(copy));
    copy.count = (uint32_t)count;
    copy.rank = 2;
    copy.shape[0] = p->N;
    copy.shape[1] = (uint32_t)width;
    copy.srcStride[0] = rows == 1 ? 0 : (int32_t)columns;
    copy.srcStride[1] = columns == 1 ? 0 : 1;
    copy.dstStride[0] = (int32_t)width;
    copy.dstStride[1] = 1;
    return MPSGraphEncodeStridedCopy(rnn->encoder, given, mask, &copy, error);
}

// Sets the parameters of processing step s of direction dir.
static void setStep(RNNContext *rnn, uint32_t dir, uint32_t s)
{
    MPSGraphRNNParams *p = &rnn->params;
    BOOL backwards = p->dirs == 2 ? dir == 1 : rnn->reverse != 0;
    p->dir = dir;
    p->step = s;
    p->t = backwards ? p->T - 1 - s : s;
    p->previous = backwards ? p->t + 1 : p->t - 1;
}

static BOOL dispatch(RNNContext *rnn, char *source, const char *function, const MPSGraphValue *values,
                     NSUInteger count, NSUInteger threads, NSError **error)
{
    MPSGraphBinding bindings[20];
    for (NSUInteger i = 0; i < count; i++) {
        bindings[i].buffer = values[i].buffer;
        bindings[i].offset = values[i].offset;
    }
    return MPSGraphEncoderDispatch(rnn->encoder, source, function, bindings, count, &rnn->params,
                                   sizeof(rnn->params), threads, error);
}

// ---- forward ----

static BOOL encodeForward(RNNContext *rnn, const MPSGraphValue *outputs, NSError **error)
{
    MPSGraphRNNParams *p = &rnn->params;
    int64_t D = p->dirs, G = p->gates, H = p->H, T = p->T, N = p->N;
    // 0 source, 1 R, 2 W, 3 b, 4 peephole, 5 b2, 6 h0, 7 c0, 8 mask, 9 h, 10 cell, 11 z
    MPSGraphValue v[12];
    if (!operandFloats(rnn, @"source", T * N * p->X, &v[0], error) ||
        !operandFloats(rnn, @"R", D * G * H * H, &v[1], error) ||
        !operandFloats(rnn, @"W", p->hasWeights ? D * G * H * p->X : 1, &v[2], error) ||
        !operandFloats(rnn, @"b", D * G * H, &v[3], error) ||
        !operandFloats(rnn, @"peephole", D * G * H, &v[4], error) ||
        !operandFloats(rnn, @"b2", D * H, &v[5], error) ||
        !operandFloats(rnn, @"h0", N * D * H, &v[6], error) ||
        !operandFloats(rnn, @"c0", N * D * H, &v[7], error) ||
        !maskFloats(rnn, &v[8], error) ||
        !newFloats(rnn->encoder, T * N * D * H, &v[9], error) ||
        !newFloats(rnn->encoder, p->kind == MPSGraphRNNKindLSTM ? T * N * D * H : 1, &v[10], error) ||
        !newFloats(rnn->encoder, T * N * D * G * H, &v[11], error))
        return NO;
    for (uint32_t dir = 0; dir < p->dirs; dir++) {
        for (uint32_t s = 0; s < p->T; s++) {
            setStep(rnn, dir, s);
            if (!dispatch(rnn, MPSGraphMSLRNNForward(), "mpsgraph_rnn_forward0", v, 12, (NSUInteger)(N * H), error))
                return NO;
            if (p->kind == MPSGraphRNNKindGRU &&
                !dispatch(rnn, MPSGraphMSLRNNForward(), "mpsgraph_rnn_forward1", v, 12, (NSUInteger)(N * H), error))
                return NO;
        }
    }
    NSUInteger next = 0;
    if (!MPSGraphEncodeContiguousCopy(rnn->encoder, &v[9], &outputs[next++], error))
        return NO;
    if ([rnn->attributes[@"producesCell"] boolValue] &&
        !MPSGraphEncodeContiguousCopy(rnn->encoder, &v[10], &outputs[next++], error))
        return NO;
    if ([rnn->attributes[@"training"] boolValue] &&
        !MPSGraphEncodeContiguousCopy(rnn->encoder, &v[11], &outputs[next++], error))
        return NO;
    return YES;
}

// ---- gradient ----

// Copies columns [dir * H, dir * H + H) of an [N, dirs * H] tensor to or from an [N, H] one.
static BOOL copyDirection(RNNContext *rnn, const MPSGraphValue *src, const MPSGraphValue *dst, uint32_t dir,
                          BOOL intoWide, NSError **error)
{
    MPSGraphRNNParams *p = &rnn->params;
    MPSGraphCopyParams copy;
    memset(&copy, 0, sizeof(copy));
    copy.count = p->N * p->H;
    copy.rank = 2;
    copy.shape[0] = p->N;
    copy.shape[1] = p->H;
    int32_t wide = (int32_t)(p->dirs * p->H), narrow = (int32_t)p->H;
    copy.srcStride[0] = intoWide ? narrow : wide;
    copy.srcStride[1] = 1;
    copy.dstStride[0] = intoWide ? wide : narrow;
    copy.dstStride[1] = 1;
    if (intoWide)
        copy.dstOffset = (int32_t)(dir * p->H);
    else
        copy.srcOffset = (int32_t)(dir * p->H);
    return MPSGraphEncodeStridedCopy(rnn->encoder, src, dst, &copy, error);
}

static BOOL encodeGradient(RNNContext *rnn, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    MPSGraphRNNParams *p = &rnn->params;
    int64_t D = p->dirs, G = p->gates, H = p->H, T = p->T, N = p->N;
    NSString *forwardRole = p->kind == MPSGraphRNNKindSimple ? @"none" : @"fwd";
    // 0 R, 1 peephole, 2 b2, 3 h0, 4 c0, 5 mask, 6 z, 7 forward output, 8 source gradient,
    // 9 carry, 10 carried cell gradient, 11 direct, 12 da, 13 daR, 14 u, 15 previous cell
    MPSGraphValue v[16];
    if (!operandFloats(rnn, @"R", D * G * H * H, &v[0], error) ||
        !operandFloats(rnn, @"peephole", D * G * H, &v[1], error) ||
        !operandFloats(rnn, @"b2", D * H, &v[2], error) ||
        !operandFloats(rnn, @"h0", N * D * H, &v[3], error) ||
        !operandFloats(rnn, @"c0", N * D * H, &v[4], error) ||
        !maskFloats(rnn, &v[5], error) ||
        !operandFloats(rnn, @"z", T * N * D * G * H, &v[6], error) ||
        !operandFloats(rnn, forwardRole, T * N * D * H, &v[7], error) ||
        !operandFloats(rnn, @"sourceGradient", T * N * D * H, &v[8], error) ||
        !newFloats(rnn->encoder, N * H, &v[11], error) ||
        !newFloats(rnn->encoder, T * N * D * G * H, &v[12], error) ||
        !newFloats(rnn->encoder, T * N * D * G * H, &v[13], error) ||
        !newFloats(rnn->encoder, T * N * D * G * H, &v[14], error) ||
        !newFloats(rnn->encoder, T * N * D * H, &v[15], error))
        return NO;

    MPSGraphValue stateGradient, cellGradient, stateOut, cellOut;
    if (!operandFloats(rnn, @"stateGradient", N * D * H, &stateGradient, error) ||
        !operandFloats(rnn, @"cellGradient", N * D * H, &cellGradient, error) ||
        !newFloats(rnn->encoder, N * D * H, &stateOut, error) ||
        !newFloats(rnn->encoder, N * D * H, &cellOut, error))
        return NO;

    for (uint32_t dir = 0; dir < p->dirs; dir++) {
        if (!newFloats(rnn->encoder, N * H, &v[9], error) || !newFloats(rnn->encoder, N * H, &v[10], error))
            return NO;
        // gradients arriving from the step after the last one processed
        p->dir = dir;
        if (!copyDirection(rnn, &stateGradient, &v[9], dir, NO, error) ||
            !copyDirection(rnn, &cellGradient, &v[10], dir, NO, error))
            return NO;
        for (uint32_t s = p->T; s > 0; s--) {
            setStep(rnn, dir, s - 1);
            if (!dispatch(rnn, MPSGraphMSLRNNBackward(), "mpsgraph_rnn_backward1", v, 16, (NSUInteger)(N * H), error))
                return NO;
            if (p->kind == MPSGraphRNNKindGRU && !p->resetAfter &&
                !dispatch(rnn, MPSGraphMSLRNNBackward(), "mpsgraph_rnn_backward2", v, 16, (NSUInteger)(N * H), error))
                return NO;
            if (!dispatch(rnn, MPSGraphMSLRNNBackward(), "mpsgraph_rnn_backward3", v, 16, (NSUInteger)(N * H), error))
                return NO;
        }
        if (!copyDirection(rnn, &v[9], &stateOut, dir, YES, error) ||
            !copyDirection(rnn, &v[10], &cellOut, dir, YES, error))
            return NO;
    }

    // weight and source gradients: 0 da, 1 daR, 2 u, 3 source, 4 W, 5 previous cell, 6 output, 7 cell
    MPSGraphValue w[8] = { v[12], v[13], v[14] };
    if (!operandFloats(rnn, @"source", T * N * p->X, &w[3], error) ||
        !operandFloats(rnn, @"W", p->hasWeights ? D * G * H * p->X : 1, &w[4], error))
        return NO;
    w[5] = v[15];
    w[7] = v[7];
    NSDictionary *kinds = @{
        @"R": @(MPSGraphRNNGradRecurrent), @"W": @(MPSGraphRNNGradInput), @"b": @(MPSGraphRNNGradBias),
        @"peephole": @(MPSGraphRNNGradPeephole), @"b2": @(MPSGraphRNNGradSecondaryBias),
        @"source": @(MPSGraphRNNGradSource),
    };
    NSArray<NSString *> *roles = rnn->attributes[@"gradientsOf"];
    for (NSUInteger i = 0; i < outputCount; i++) {
        NSString *role = roles[i];
        if ([role isEqualToString:@"h0"] || [role isEqualToString:@"c0"]) {
            const MPSGraphValue *state = [role isEqualToString:@"h0"] ? &stateOut : &cellOut;
            if (!MPSGraphEncodeContiguousCopy(rnn->encoder, state, &outputs[i], error))
                return NO;
            continue;
        }
        int64_t count = MPSGraphTypeElementCount(&outputs[i].type);
        if (!newFloats(rnn->encoder, count, &w[6], error))
            return NO;
        p->grad = [kinds[role] unsignedIntValue];
        p->count = (uint32_t)count;
        if (!dispatch(rnn, MPSGraphMSLRNNWeights(), "mpsgraph_rnn_weights", w, 8, (NSUInteger)count, error) ||
            !MPSGraphEncodeContiguousCopy(rnn->encoder, &w[6], &outputs[i], error))
            return NO;
    }
    return YES;
}

static BOOL encodeRNN(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                      NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    RNNContext rnn;
    memset(&rnn, 0, sizeof(rnn));
    rnn.encoder = encoder;
    rnn.attributes = MPSGraphOperationAttributes(op);
    rnn.inputs = inputs;
    if (!rnnSizes(&rnn, error))
        return NO;
    if (rnn.params.T == 0 || rnn.params.N == 0) {
        for (NSUInteger i = 0; i < outputCount; i++) {
            if (MPSGraphTypeElementCount(&outputs[i].type) != 0 && [rnn.attributes[@"gradient"] boolValue])
                return fail(error, MPSGraphMakeError(@"gradients of an empty sequence are not supported"));
        }
        return YES;
    }
    if ([rnn.attributes[@"gradient"] boolValue])
        return encodeGradient(&rnn, outputs, outputCount, error);
    return encodeForward(&rnn, outputs, error);
}

static const MPSGraphKernel kRNNKernels[] = {
    { "rnn", 0, inferRNN, encodeRNN, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kRNNKernels)

// ---- descriptors ----

#define MPSGRAPH_PROPERTY(type, name, Name) \
    - (type)name { return _##name; } \
    - (void)set##Name:(type)name { _##name = name; }

@implementation MPSGraphSingleGateRNNDescriptor

+ (instancetype)descriptor
{
    return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil)
        _activation = MPSGraphRNNActivationRelu;
    return self;
}

MPSGRAPH_PROPERTY(BOOL, reverse, Reverse)
MPSGRAPH_PROPERTY(BOOL, bidirectional, Bidirectional)
MPSGRAPH_PROPERTY(BOOL, training, Training)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, activation, Activation)

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphSingleGateRNNDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy.reverse = _reverse;
    copy.bidirectional = _bidirectional;
    copy.training = _training;
    copy.activation = _activation;
    return copy;
}

@end

@implementation MPSGraphLSTMDescriptor

+ (instancetype)descriptor
{
    return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _inputGateActivation = MPSGraphRNNActivationSigmoid;
        _forgetGateActivation = MPSGraphRNNActivationSigmoid;
        _cellGateActivation = MPSGraphRNNActivationTanh;
        _outputGateActivation = MPSGraphRNNActivationSigmoid;
        _activation = MPSGraphRNNActivationTanh;
    }
    return self;
}

MPSGRAPH_PROPERTY(BOOL, reverse, Reverse)
MPSGRAPH_PROPERTY(BOOL, bidirectional, Bidirectional)
MPSGRAPH_PROPERTY(BOOL, produceCell, ProduceCell)
MPSGRAPH_PROPERTY(BOOL, training, Training)
MPSGRAPH_PROPERTY(BOOL, forgetGateLast, ForgetGateLast)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, inputGateActivation, InputGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, forgetGateActivation, ForgetGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, cellGateActivation, CellGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, outputGateActivation, OutputGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, activation, Activation)

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphLSTMDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy.reverse = _reverse;
    copy.bidirectional = _bidirectional;
    copy.produceCell = _produceCell;
    copy.training = _training;
    copy.forgetGateLast = _forgetGateLast;
    copy.inputGateActivation = _inputGateActivation;
    copy.forgetGateActivation = _forgetGateActivation;
    copy.cellGateActivation = _cellGateActivation;
    copy.outputGateActivation = _outputGateActivation;
    copy.activation = _activation;
    return copy;
}

@end

@implementation MPSGraphGRUDescriptor

+ (instancetype)descriptor
{
    return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _updateGateActivation = MPSGraphRNNActivationSigmoid;
        _resetGateActivation = MPSGraphRNNActivationSigmoid;
        _outputGateActivation = MPSGraphRNNActivationTanh;
    }
    return self;
}

MPSGRAPH_PROPERTY(BOOL, reverse, Reverse)
MPSGRAPH_PROPERTY(BOOL, bidirectional, Bidirectional)
MPSGRAPH_PROPERTY(BOOL, training, Training)
MPSGRAPH_PROPERTY(BOOL, resetGateFirst, ResetGateFirst)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, updateGateActivation, UpdateGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, resetGateActivation, ResetGateActivation)
MPSGRAPH_PROPERTY(MPSGraphRNNActivation, outputGateActivation, OutputGateActivation)
MPSGRAPH_PROPERTY(BOOL, flipZ, FlipZ)
MPSGRAPH_PROPERTY(BOOL, resetAfter, ResetAfter)

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphGRUDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy.reverse = _reverse;
    copy.bidirectional = _bidirectional;
    copy.training = _training;
    copy.resetGateFirst = _resetGateFirst;
    copy.updateGateActivation = _updateGateActivation;
    copy.resetGateActivation = _resetGateActivation;
    copy.outputGateActivation = _outputGateActivation;
    copy.flipZ = _flipZ;
    copy.resetAfter = _resetAfter;
    return copy;
}

@end

// ---- building ----

// What the kernel needs of a descriptor; activations are listed in the gates' weight order.
static NSMutableDictionary *layerAttributes(uint32_t kind, uint32_t gates, BOOL reverse, BOOL bidirectional,
                                            BOOL training)
{
    return [NSMutableDictionary dictionaryWithDictionary:@{
        @"kind": @(kind), @"gates": @(gates), @"dirs": @(bidirectional ? 2 : 1),
        @"reverse": @(!bidirectional && reverse), @"training": @(training),
    }];
}

static NSMutableDictionary *attributesForSimple(MPSGraphSingleGateRNNDescriptor *d)
{
    NSMutableDictionary *a = layerAttributes(MPSGraphRNNKindSimple, 1, d.reverse, d.bidirectional, d.training);
    a[@"activations"] = @[ @(d.activation), @0, @0, @0 ];
    return a;
}

static NSMutableDictionary *attributesForLSTM(MPSGraphLSTMDescriptor *d)
{
    NSMutableDictionary *a = layerAttributes(MPSGraphRNNKindLSTM, 4, d.reverse, d.bidirectional, d.training);
    // weight order [i, f, z, o], or [i, z, f, o] with the forget gate last
    uint32_t gi = 0, gf = d.forgetGateLast ? 2 : 1, gz = d.forgetGateLast ? 1 : 2, go = 3;
    NSMutableArray *activations = [NSMutableArray arrayWithArray:@[ @0, @0, @0, @0 ]];
    activations[gi] = @(d.inputGateActivation);
    activations[gf] = @(d.forgetGateActivation);
    activations[gz] = @(d.cellGateActivation);
    activations[go] = @(d.outputGateActivation);
    a[@"activations"] = activations;
    a[@"outputActivation"] = @(d.activation);
    a[@"gi"] = @(gi);
    a[@"gf"] = @(gf);
    a[@"gz"] = @(gz);
    a[@"go"] = @(go);
    a[@"producesCell"] = @(d.produceCell || d.training);
    return a;
}

static NSMutableDictionary *attributesForGRU(MPSGraphGRUDescriptor *d)
{
    NSMutableDictionary *a = layerAttributes(MPSGraphRNNKindGRU, 3, d.reverse, d.bidirectional, d.training);
    // weight order [z, r, o], or [r, z, o] with the reset gate first
    uint32_t gz = d.resetGateFirst ? 1 : 0, gr = d.resetGateFirst ? 0 : 1, go = 2;
    NSMutableArray *activations = [NSMutableArray arrayWithArray:@[ @0, @0, @0, @0 ]];
    activations[gz] = @(d.updateGateActivation);
    activations[gr] = @(d.resetGateActivation);
    activations[go] = @(d.outputGateActivation);
    a[@"activations"] = activations;
    a[@"gz"] = @(gz);
    a[@"gr"] = @(gr);
    a[@"go"] = @(go);
    a[@"flipZ"] = @(d.flipZ);
    a[@"resetAfter"] = @(d.resetAfter);
    return a;
}

@implementation MPSGraph (MPSGraphRNNOps)

- (NSArray<MPSGraphTensor *> *)_rnnWithAttributes:(NSMutableDictionary *)attributes
                                         operands:(NSDictionary<NSString *, MPSGraphTensor *> *)operands
                                         gradient:(BOOL)gradient
                                             name:(NSString *)name
{
    NSMutableArray *roles = [NSMutableArray array];
    NSMutableArray<MPSGraphTensor *> *inputs = [NSMutableArray array];
    for (NSString *role in @[ @"source", @"R", @"W", @"b", @"peephole", @"h0", @"c0", @"mask", @"b2",
                              @"sourceGradient", @"z", @"fwd", @"stateGradient", @"cellGradient" ]) {
        if (operands[role] != nil) {
            [roles addObject:role];
            [inputs addObject:operands[role]];
        }
    }
    attributes[@"roles"] = roles;
    attributes[@"gradient"] = @(gradient);
    if (gradient) {
        // gradients come in this order, for the operands that were given
        // QUIRK: the peephole gradient is returned last, after the initial state and cell, although
        // the header lists it before them. Evidence: black-box observation on macOS 27.3 arm64
        // (tier 2). Test: test_quirk_lstm_peephole.
        NSMutableArray *targets = [NSMutableArray array];
        for (NSString *role in @[ @"source", @"R", @"W", @"b", @"h0", @"c0", @"b2", @"peephole" ]) {
            if (operands[role] != nil)
                [targets addObject:role];
        }
        attributes[@"gradientsOf"] = targets;
    }
    MPSGraphOperation *op = [self _addOperationWithKernel:"rnn" inputs:inputs attributes:attributes name:name];
    return op.outputTensors;
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (mask != nil)
        operands[@"mask"] = mask;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (mask != nil)
        operands[@"mask"] = mask;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)singleGateRNNGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphSingleGateRNNDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    if (stateGradient != nil)
        operands[@"stateGradient"] = stateGradient;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (mask != nil)
        operands[@"mask"] = mask;
    return [self _rnnWithAttributes:attributesForSimple(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    peephole:(MPSGraphTensor * _Nullable)peephole
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    if (mask != nil)
        operands[@"mask"] = mask;
    if (peephole != nil)
        operands[@"peephole"] = peephole;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = cellOutputFwd;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = cellOutputFwd;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = cellOutputFwd;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    if (mask != nil)
        operands[@"mask"] = mask;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)LSTMGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    cellOutputFwd:(MPSGraphTensor *)cellOutputFwd
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    cellGradient:(MPSGraphTensor * _Nullable)cellGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    initCell:(MPSGraphTensor * _Nullable)initCell
    mask:(MPSGraphTensor * _Nullable)mask
    peephole:(MPSGraphTensor * _Nullable)peephole
    descriptor:(MPSGraphLSTMDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = cellOutputFwd;
    if (stateGradient != nil)
        operands[@"stateGradient"] = stateGradient;
    if (cellGradient != nil)
        operands[@"cellGradient"] = cellGradient;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (initCell != nil)
        operands[@"c0"] = initCell;
    if (mask != nil)
        operands[@"mask"] = mask;
    if (peephole != nil)
        operands[@"peephole"] = peephole;
    return [self _rnnWithAttributes:attributesForLSTM(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    secondaryBias:(MPSGraphTensor * _Nullable)secondaryBias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (mask != nil)
        operands[@"mask"] = mask;
    if (secondaryBias != nil)
        operands[@"b2"] = secondaryBias;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:NO name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = outputFwd;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = outputFwd;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:YES name:name];
}

- (NSArray<MPSGraphTensor *> *)GRUGradientsWithSourceTensor:(MPSGraphTensor *)source
    recurrentWeight:(MPSGraphTensor *)recurrentWeight
    sourceGradient:(MPSGraphTensor *)sourceGradient
    zState:(MPSGraphTensor *)zState
    outputFwd:(MPSGraphTensor *)outputFwd
    stateGradient:(MPSGraphTensor * _Nullable)stateGradient
    inputWeight:(MPSGraphTensor * _Nullable)inputWeight
    bias:(MPSGraphTensor * _Nullable)bias
    initState:(MPSGraphTensor * _Nullable)initState
    mask:(MPSGraphTensor * _Nullable)mask
    secondaryBias:(MPSGraphTensor * _Nullable)secondaryBias
    descriptor:(MPSGraphGRUDescriptor *)descriptor
    name:(NSString *)name
{
    NSMutableDictionary *operands = [NSMutableDictionary dictionaryWithObject:source forKey:@"source"];
    operands[@"R"] = recurrentWeight;
    operands[@"sourceGradient"] = sourceGradient;
    operands[@"z"] = zState;
    operands[@"fwd"] = outputFwd;
    if (stateGradient != nil)
        operands[@"stateGradient"] = stateGradient;
    if (inputWeight != nil)
        operands[@"W"] = inputWeight;
    if (bias != nil)
        operands[@"b"] = bias;
    if (initState != nil)
        operands[@"h0"] = initState;
    if (mask != nil)
        operands[@"mask"] = mask;
    if (secondaryBias != nil)
        operands[@"b2"] = secondaryBias;
    return [self _rnnWithAttributes:attributesForGRU(descriptor) operands:operands gradient:YES name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
