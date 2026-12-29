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

// MPSGraphNormalizationOps: the mean and variance over axes (kept with length 1), the
// normalization (x - mean) / sqrt(variance + epsilon) * gamma + beta, and the gradients. Which
// axes the moments were taken over is what makes it batch, instance or group normalization.

#import "MPSGraphImageSupport.h"
#import <MetalPerformanceShadersGraph/MPSGraphNormalizationOps.h>

#include <string.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static BOOL reducedMask(MPSGraphOperation *op, int32_t rank, BOOL *mask, NSError **error)
{
    for (int32_t d = 0; d < rank; d++)
        mask[d] = NO;
    for (NSNumber *axis in MPSGraphOperationAttributes(op)[@"axes"]) {
        int32_t normalized;
        if (!MPSGraphNormalizeAxis(axis.integerValue, rank, &normalized, error))
            return NO;
        mask[normalized] = YES;
    }
    return YES;
}

// The operand the reduced shape comes from: the source, which is input 1 of the gradients.
static NSUInteger sourceIndex(uint32_t mode)
{
    return mode == MPSGraphMomentGammaGradient ? 1 : 0;
}

static BOOL inferMoment(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                        MPSGraphTypeList *outputs, NSError **error)
{
    uint32_t mode = (uint32_t)(uintptr_t)MPSGraphOperationKernel(op)->data;
    MPSGraphTypeInfo type = inputs[sourceIndex(mode)];
    type.hostData = NULL;
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (!imageIsFloat(inputs[i].dataType) || inputs[i].dataType != type.dataType)
            return imageFail(error, MPSGraphMakeError(@"normalization needs floating-point operands of one type"));
    }
    if (type.rank >= 0) {
        BOOL mask[MPSGRAPH_MAX_RANK];
        if (!reducedMask(op, type.rank, mask, error))
            return NO;
        for (int32_t d = 0; d < type.rank; d++) {
            if (mask[d])
                type.shape[d] = 1;
        }
    }
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

// The strides that read operand (broadcast against shape) at coordinates of shape.
static BOOL broadcastStrides(const MPSGraphTypeInfo *operand, const MPSGraphTypeInfo *shape, uint32_t *stride,
                             NSError **error)
{
    int64_t packed[MPSGRAPH_MAX_RANK];
    if (operand->rank > shape->rank)
        return imageFail(error, MPSGraphMakeError(@"an operand has more dimensions than the result"));
    MPSGraphPackedStrides(operand, packed);
    for (int32_t d = 0; d < shape->rank; d++) {
        int32_t i = d - (shape->rank - operand->rank);
        stride[d] = 0;
        if (i < 0 || operand->shape[i] == 1)
            continue;
        if (operand->shape[i] != shape->shape[d])
            return imageFail(error, MPSGraphMakeError(@"an operand does not broadcast to the result"));
        stride[d] = (uint32_t)packed[i];
    }
    return YES;
}

static BOOL encodeMoment(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                         NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                         NSError **error)
{
    uint32_t mode = (uint32_t)(uintptr_t)MPSGraphOperationKernel(op)->data;
    const MPSGraphTypeInfo *in = &inputs[sourceIndex(mode)].type;
    BOOL mask[MPSGRAPH_MAX_RANK];
    int64_t strides[MPSGRAPH_MAX_RANK];
    uint32_t total;
    if (!reducedMask(op, in->rank, mask, error) || !imageCount(in, &total, error))
        return NO;
    MPSGraphPackedStrides(in, strides);

    MPSGraphMomentParams p;
    memset(&p, 0, sizeof(p));
    p.rank = (uint32_t)in->rank;
    p.outCount = 1;
    p.redCount = 1;
    p.epsilon = [MPSGraphOperationAttributes(op)[@"epsilon"] floatValue];
    for (int32_t d = 0; d < in->rank; d++) {
        p.inStride[d] = (uint32_t)strides[d];
        if (mask[d]) {
            p.outShape[d] = 1;
            p.redShape[p.redRank] = (uint32_t)in->shape[d];
            p.redStride[p.redRank] = (uint32_t)strides[d];
            p.redRank++;
            p.redCount *= (uint32_t)in->shape[d];
        } else {
            p.outShape[d] = (uint32_t)in->shape[d];
            p.outCount *= (uint32_t)in->shape[d];
        }
    }
    if (mode == MPSGraphMomentVarianceMean) {
        if (!broadcastStrides(&inputs[1].type, &outputs[0].type, p.auxStride0, error))
            return NO;
    } else if (mode == MPSGraphMomentGammaGradient) {
        if (MPSGraphTypeElementCount(&inputs[0].type) != total)
            return imageFail(error, MPSGraphMakeError(@"the gradient does not have the source's shape"));
        if (!broadcastStrides(&inputs[2].type, &outputs[0].type, p.auxStride0, error)
            || !broadcastStrides(&inputs[3].type, &outputs[0].type, p.auxStride1, error))
            return NO;
    }

    MPSGraphBinding bindings[5];
    for (NSUInteger i = 0; i < inputCount; i++)
        bindings[i] = (MPSGraphBinding){ inputs[i].buffer, inputs[i].offset };
    bindings[inputCount] = (MPSGraphBinding){ outputs[0].buffer, outputs[0].offset };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLMoment(mode, outputs[0].type.dataType), "mpsgraph_moment",
                                   bindings, inputCount + 1, &p, sizeof(p), p.outCount, error);
}

// normalize: x, mean, variance, gamma, beta. gradient: incoming, x, mean, variance, gamma,
// gammaGradient, betaGradient; the result has the source's shape.
static BOOL inferNormalize(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                           MPSGraphTypeList *outputs, NSError **error)
{
    BOOL gradient = inputCount == 7;
    MPSGraphTypeInfo result = inputs[gradient ? 1 : 0];
    result.hostData = NULL;
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (!imageIsFloat(inputs[i].dataType) || inputs[i].dataType != result.dataType)
            return imageFail(error, MPSGraphMakeError(@"normalization needs floating-point operands of one type"));
    }
    MPSGraphTypeListAppend(outputs, &result);
    return YES;
}

static BOOL encodeNormalize(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                            NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                            NSError **error)
{
    BOOL gradient = inputCount == 7;
    MPSGraphNormalizeParams p;
    memset(&p, 0, sizeof(p));
    if (!imageCount(&outputs[0].type, &p.count, error))
        return NO;
    p.rank = (uint32_t)outputs[0].type.rank;
    p.epsilon = [MPSGraphOperationAttributes(op)[@"epsilon"] floatValue];
    for (int32_t d = 0; d < outputs[0].type.rank; d++)
        p.shape[d] = (uint32_t)outputs[0].type.shape[d];
    if (gradient) {
        BOOL mask[MPSGRAPH_MAX_RANK];
        double count = 1;
        if (!reducedMask(op, outputs[0].type.rank, mask, error))
            return NO;
        for (int32_t d = 0; d < outputs[0].type.rank; d++) {
            if (mask[d])
                count *= (double)outputs[0].type.shape[d];
        }
        p.inverseCount = count > 0 ? (float)(1.0 / count) : 0.0f;
    }
    MPSGraphBinding bindings[MPSGRAPH_NORM_MAX_INPUTS + 1];
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (!broadcastStrides(&inputs[i].type, &outputs[0].type, p.stride[i], error))
            return NO;
        bindings[i] = (MPSGraphBinding){ inputs[i].buffer, inputs[i].offset };
    }
    bindings[inputCount] = (MPSGraphBinding){ outputs[0].buffer, outputs[0].offset };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLNormalize(gradient, outputs[0].type.dataType),
                                   "mpsgraph_normalize", bindings, inputCount + 1, &p, sizeof(p), p.count, error);
}

#define MOMENT(name, mode) { name, 0, inferMoment, encodeMoment, NULL, (const void *)(uintptr_t)(mode) }

static const MPSGraphKernel kNormalizationKernels[] = {
    MOMENT("normalizationMean", MPSGraphMomentMean),
    MOMENT("normalizationVariance", MPSGraphMomentVariance),
    MOMENT("normalizationVarianceFromMean", MPSGraphMomentVarianceMean),
    MOMENT("normalizationBetaGradient", MPSGraphMomentSum),
    MOMENT("normalizationGammaGradient", MPSGraphMomentGammaGradient),
    { "normalization", 0, inferNormalize, encodeNormalize, NULL, NULL },
    { "normalizationGradient", 0, inferNormalize, encodeNormalize, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kNormalizationKernels)

static NSDictionary *axesAttributes(NSArray<NSNumber *> *axes, float epsilon)
{
    return @{ @"axes": [[axes copy] autorelease], @"epsilon": @(epsilon) };
}

@implementation MPSGraph (NormalizationOps)

- (MPSGraphTensor *)meanOfTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"normalizationMean" inputs:@[ tensor ] attributes:axesAttributes(axes, 0) name:name];
}

- (MPSGraphTensor *)varianceOfTensor:(MPSGraphTensor *)tensor axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"normalizationVariance" inputs:@[ tensor ] attributes:axesAttributes(axes, 0) name:name];
}

- (MPSGraphTensor *)varianceOfTensor:(MPSGraphTensor *)tensor meanTensor:(MPSGraphTensor *)meanTensor
                                axes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    return [self _tensorWithKernel:"normalizationVarianceFromMean" inputs:@[ tensor, meanTensor ]
                        attributes:axesAttributes(axes, 0) name:name];
}

- (MPSGraphTensor *)normalizationWithTensor:(MPSGraphTensor *)tensor meanTensor:(MPSGraphTensor *)mean
                             varianceTensor:(MPSGraphTensor *)variance gammaTensor:(MPSGraphTensor *)gamma
                                 betaTensor:(MPSGraphTensor *)beta epsilon:(float)epsilon name:(NSString *)name
{
    return [self _tensorWithKernel:"normalization" inputs:@[ tensor, mean, variance, gamma, beta ]
                        attributes:@{ @"epsilon": @(epsilon) } name:name];
}

- (MPSGraphTensor *)normalizationGammaGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)sourceTensor meanTensor:(MPSGraphTensor *)meanTensor
    varianceTensor:(MPSGraphTensor *)varianceTensor reductionAxes:(NSArray<NSNumber *> *)axes epsilon:(float)epsilon
    name:(NSString *)name
{
    return [self _tensorWithKernel:"normalizationGammaGradient"
                            inputs:@[ incomingGradientTensor, sourceTensor, meanTensor, varianceTensor ]
                        attributes:axesAttributes(axes, epsilon) name:name];
}

- (MPSGraphTensor *)normalizationBetaGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)sourceTensor reductionAxes:(NSArray<NSNumber *> *)axes name:(NSString *)name
{
    // the beta gradient is the incoming gradient summed over the axes; the source only gives the shape
    return [self _tensorWithKernel:"normalizationBetaGradient" inputs:@[ incomingGradientTensor ]
                        attributes:axesAttributes(axes, 0) name:name];
}

- (MPSGraphTensor *)normalizationGradientWithIncomingGradientTensor:(MPSGraphTensor *)incomingGradientTensor
    sourceTensor:(MPSGraphTensor *)sourceTensor meanTensor:(MPSGraphTensor *)meanTensor
    varianceTensor:(MPSGraphTensor *)varianceTensor gammaTensor:(MPSGraphTensor *)gamma
    gammaGradientTensor:(MPSGraphTensor *)gammaGradient betaGradientTensor:(MPSGraphTensor *)betaGradient
    reductionAxes:(NSArray<NSNumber *> *)axes epsilon:(float)epsilon name:(NSString *)name
{
    return [self _tensorWithKernel:"normalizationGradient"
                            inputs:@[ incomingGradientTensor, sourceTensor, meanTensor, varianceTensor, gamma,
                                      gammaGradient, betaGradient ]
                        attributes:axesAttributes(axes, epsilon) name:name];
}

@end

#pragma clang diagnostic pop
