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

// MPSGraphFourierTransformOps: complex, real-to-Hermitian and Hermitian-to-real discrete Fourier
// transforms, one direct transform pass per axis (quadratic in the axis length).

#import "MPSGraphKernel.h"
#import "MPSGraphFlowMSL.h"
#import <MetalPerformanceShadersGraph/MPSGraphFourierTransformOps.h>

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

enum { kFFTComplex, kFFTRealToHermitean, kFFTHermiteanToReal };

// The transform axes, from the attribute or the axes tensor, as distinct dimensions within the
// last four. An axes tensor whose values are not known yet gives *known = NO.
static BOOL transformAxes(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          int32_t rank, int32_t axes[4], NSUInteger *axisCount, BOOL *known, NSError **error)
{
    int64_t values[MPSGRAPH_MAX_RANK];
    NSUInteger count = 0;
    *known = YES;
    if (inputCount > 1) {
        if (inputs[1].hostData == NULL) {
            *known = NO;
            return YES;
        }
        if (!MPSGraphReadHostIntegers(&inputs[1], values, MPSGRAPH_MAX_RANK, &count, error))
            return NO;
    } else {
        for (NSNumber *axis in MPSGraphOperationAttributes(op)[@"axes"]) {
            if (count < MPSGRAPH_MAX_RANK)
                values[count++] = axis.longLongValue;
        }
    }
    if (count == 0 || count > 4)
        return fail(error, MPSGraphMakeError(@"a Fourier transform takes one to four axes"));
    for (NSUInteger i = 0; i < count; i++) {
        if (!MPSGraphNormalizeAxis((NSInteger)values[i], rank, &axes[i], error))
            return NO;
        if (axes[i] < rank - 4)
            return fail(error, MPSGraphMakeError(@"Fourier transform axes must be within the last four dimensions"));
        for (NSUInteger j = 0; j < i; j++) {
            if (axes[j] == axes[i])
                return fail(error, MPSGraphMakeError(@"Fourier transform axes must be distinct"));
        }
    }
    *axisCount = count;
    return YES;
}

static BOOL inferFFT(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                     MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    int mode = [attributes[@"mode"] intValue];
    MPSDataType in = inputs[0].dataType;
    BOOL real32 = in == MPSDataTypeFloat32, real16 = in == MPSDataTypeFloat16;
    BOOL complex32 = in == MPSDataTypeComplexFloat32, complex16 = in == MPSDataTypeComplexFloat16;
    MPSDataType out;
    if (mode == kFFTHermiteanToReal) {
        if (!complex32 && !complex16)
            return fail(error, MPSGraphMakeError(@"a Hermitean-to-real transform needs a complex float32 or float16 input"));
        out = complex32 ? MPSDataTypeFloat32 : MPSDataTypeFloat16;
    } else {
        if (!real32 && !real16 && (mode == kFFTRealToHermitean || (!complex32 && !complex16)))
            return fail(error, MPSGraphMakeError(@"Fourier transform input of data type 0x%x is not supported", (unsigned)in));
        out = (real32 || complex32) ? MPSDataTypeComplexFloat32 : MPSDataTypeComplexFloat16;
    }
    MPSGraphTypeInfo result = inputs[0];
    result.dataType = out;
    result.hostData = NULL;
    if (inputs[0].rank >= 0) {
        int32_t axes[4];
        NSUInteger count = 0;
        BOOL known = YES;
        if (!transformAxes(op, inputs, inputCount, inputs[0].rank, axes, &count, &known, error))
            return NO;
        if (!known) {
            result = MPSGraphTypeMake(out, -1, NULL);
        } else if (mode != kFFTComplex) {
            int32_t last = axes[count - 1];
            int64_t length = inputs[0].shape[last];
            if (length >= 0 && mode == kFFTRealToHermitean)
                result.shape[last] = length / 2 + 1;
            else if (length >= 0)
                result.shape[last] = (length - 1) * 2 + ([attributes[@"odd"] boolValue] ? 1 : 0);
        }
    }
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

// One transform pass along an axis, from src to dst (which differ in that axis' length only).
static BOOL dftPass(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst, int32_t axis,
                    uint32_t length, int32_t sign, float scale, NSError **error)
{
    MPSGraphDFTParams params;
    memset(&params, 0, sizeof(params));
    int64_t stride = 1;
    for (int32_t d = axis + 1; d < dst->type.rank; d++)
        stride *= dst->type.shape[d];
    int64_t count = MPSGraphTypeElementCount(&dst->type);
    if (count < 0 || count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"Fourier transform of %lld elements is not supported", (long long)count));
    params.count = (uint32_t)count;
    params.stride = (uint32_t)stride;
    params.inAxis = (uint32_t)src->type.shape[axis];
    params.outAxis = (uint32_t)dst->type.shape[axis];
    params.length = length;
    params.sign = sign;
    params.scale = scale;
    MPSGraphBinding bindings[2] = { { src->buffer, src->offset }, { dst->buffer, dst->offset } };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLDFT(src->type.dataType, dst->type.dataType), "mpsgraph_dft",
                                   bindings, 2, &params, sizeof(params), (NSUInteger)count, error);
}

static BOOL encodeFFT(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                      NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    int mode = [attributes[@"mode"] intValue];
    MPSGraphTypeInfo types[2] = { inputs[0].type, inputCount > 1 ? inputs[1].type : inputs[0].type };
    int32_t rank = inputs[0].type.rank;
    int32_t axes[4];
    NSUInteger count = 0;
    BOOL known = YES;
    if (!transformAxes(op, types, inputCount, rank, axes, &count, &known, error))
        return NO;
    if (!known)
        return fail(error, MPSGraphMakeError(@"the axes tensor's values must be known before the graph runs"));

    // the transform lengths of the axes, and their product for scaling
    int64_t lengths[4];
    double volume = 1;
    for (NSUInteger i = 0; i < count; i++) {
        BOOL last = i == count - 1;
        lengths[i] = (mode == kFFTHermiteanToReal && last) ? outputs[0].type.shape[axes[i]] : inputs[0].type.shape[axes[i]];
        if (lengths[i] <= 0 || lengths[i] > INT32_MAX)
            return fail(error, MPSGraphMakeError(@"Fourier transform length %lld is not supported", (long long)lengths[i]));
        volume *= (double)lengths[i];
    }
    NSUInteger scaling = [attributes[@"scaling"] unsignedIntegerValue];
    float scale = scaling == MPSGraphFFTScalingModeSize ? (float)(1.0 / volume)
                : scaling == MPSGraphFFTScalingModeUnitary ? (float)(1.0 / sqrt(volume)) : 1.0f;
    int32_t sign = [attributes[@"inverse"] boolValue] ? 1 : -1;

    // Real-to-Hermitean transforms the last listed axis first (that halves the data), Hermitean-to-
    // real the same axis last.
    NSUInteger order[4];
    for (NSUInteger i = 0; i < count; i++)
        order[i] = mode == kFFTRealToHermitean ? (i + count - 1) % count : i;

    MPSGraphValue current = inputs[0];
    MPSDataType complexType = (inputs[0].type.dataType == MPSDataTypeFloat32 ||
                               inputs[0].type.dataType == MPSDataTypeComplexFloat32)
                                  ? MPSDataTypeComplexFloat32 : MPSDataTypeComplexFloat16;
    for (NSUInteger pass = 0; pass < count; pass++) {
        NSUInteger which = order[pass];
        int32_t axis = axes[which];
        MPSGraphValue next;
        if (pass == count - 1) {
            next = outputs[0];
        } else {
            next = current;
            next.type.dataType = complexType;
            if (mode == kFFTRealToHermitean && pass == 0)
                next.type.shape[axis] = outputs[0].type.shape[axis];
            NSUInteger length = (NSUInteger)MPSGraphTypeElementCount(&next.type) * MPSGraphElementSize(complexType);
            next.buffer = [encoder bufferWithLength:length];
            next.offset = 0;
            if (next.buffer == nil)
                return fail(error, MPSGraphMakeError(@"cannot allocate %lu bytes", (unsigned long)length));
        }
        if (!dftPass(encoder, &current, &next, axis, (uint32_t)lengths[which], sign,
                     pass == count - 1 ? scale : 1.0f, error))
            return NO;
        current = next;
    }
    return YES;
}

static const MPSGraphKernel kFourierKernels[] = {
    { "fourierTransform", 0, inferFFT, encodeFFT, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kFourierKernels)

@implementation MPSGraphFFTDescriptor

+ (instancetype)descriptor
{
    return [[[self alloc] init] autorelease];
}

- (BOOL)inverse { return _inverse; }
- (void)setInverse:(BOOL)inverse { _inverse = inverse; }
- (MPSGraphFFTScalingMode)scalingMode { return _scalingMode; }
- (void)setScalingMode:(MPSGraphFFTScalingMode)scalingMode { _scalingMode = scalingMode; }
- (BOOL)roundToOddHermitean { return _roundToOddHermitean; }
- (void)setRoundToOddHermitean:(BOOL)round { _roundToOddHermitean = round; }

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphFFTDescriptor *copy = [[[self class] allocWithZone:zone] init];
    copy->_inverse = _inverse;
    copy->_scalingMode = _scalingMode;
    copy->_roundToOddHermitean = _roundToOddHermitean;
    return copy;
}

@end

@implementation MPSGraph (MPSGraphFourierTransformOps)

- (MPSGraphTensor *)_fourier:(int)mode tensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes
                  axesTensor:(MPSGraphTensor *)axesTensor descriptor:(MPSGraphFFTDescriptor *)descriptor
                        name:(NSString *)name
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
    attributes[@"mode"] = @(mode);
    attributes[@"inverse"] = @(descriptor.inverse);
    attributes[@"scaling"] = @(descriptor.scalingMode);
    attributes[@"odd"] = @(descriptor.roundToOddHermitean);
    if (axes != nil)
        attributes[@"axes"] = [[axes copy] autorelease];
    return [self _tensorWithKernel:"fourierTransform"
                            inputs:axesTensor != nil ? @[ tensor, axesTensor ] : @[ tensor ]
                        attributes:attributes name:name];
}

- (MPSGraphTensor *)fastFourierTransformWithTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes
                                        descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTComplex tensor:tensor axes:axes axesTensor:nil descriptor:descriptor name:name];
}

- (MPSGraphTensor *)fastFourierTransformWithTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor
                                        descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTComplex tensor:tensor axes:nil axesTensor:axesTensor descriptor:descriptor name:name];
}

- (MPSGraphTensor *)realToHermiteanFFTWithTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes
                                      descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTRealToHermitean tensor:tensor axes:axes axesTensor:nil descriptor:descriptor name:name];
}

- (MPSGraphTensor *)realToHermiteanFFTWithTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor
                                      descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTRealToHermitean tensor:tensor axes:nil axesTensor:axesTensor descriptor:descriptor
                     name:name];
}

- (MPSGraphTensor *)HermiteanToRealFFTWithTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes
                                      descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTHermiteanToReal tensor:tensor axes:axes axesTensor:nil descriptor:descriptor name:name];
}

- (MPSGraphTensor *)HermiteanToRealFFTWithTensor:(MPSGraphTensor *)tensor axesTensor:(MPSGraphTensor *)axesTensor
                                      descriptor:(MPSGraphFFTDescriptor *)descriptor name:(NSString *)name
{
    return [self _fourier:kFFTHermiteanToReal tensor:tensor axes:nil axesTensor:axesTensor descriptor:descriptor
                     name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
