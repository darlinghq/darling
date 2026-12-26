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

// MPSGraphQuantizationOps: q = round(x / scale) + zeroPoint (clamped to the range of int8 or uint8,
// ties away from zero) and x = scale * (q - zeroPoint), with one scale, one per index of an axis, or
// one per block of the last dimension. Lookup-table dequantization is a gather (MPSGraphIndexOps.m).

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

// Operands: tensor, scale [, zero point].
static BOOL inferQuantize(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    BOOL dequantize = [attributes[@"dequantize"] boolValue];
    MPSDataType dataType = (MPSDataType)[attributes[@"dataType"] unsignedIntValue];
    char *probe = MPSGraphMSLQuantize(dequantize, inputs[0].dataType, inputs[1].dataType, dataType);
    if (probe == NULL)
        FAIL(@"quantization between data types 0x%x and 0x%x with 0x%x scales is not implemented",
             (unsigned)inputs[0].dataType, (unsigned)dataType, (unsigned)inputs[1].dataType);
    free(probe);
    MPSDataType integerType = dequantize ? inputs[0].dataType : dataType;
    if (inputCount > 2 && inputs[2].dataType != integerType)
        FAIL(@"the zero point must have the quantized data type");
    MPSGraphTypeInfo type = inputs[0];
    type.hostData = NULL;
    type.dataType = dataType;
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL encodeQuantize(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                           NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount,
                           NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    BOOL dequantize = [attributes[@"dequantize"] boolValue];
    const MPSGraphTypeInfo *in = &inputs[0].type, *scale = &inputs[1].type;
    int64_t scales = MPSGraphTypeElementCount(scale);
    MPSGraphQuantizeParams p;
    memset(&p, 0, sizeof(p));
    p.count = (uint32_t)MPSGraphTypeElementCount(in);
    p.inner = 1;
    p.length = 1;
    if (scales != 1) {
        NSNumber *axisNumber = attributes[@"axis"];
        if (axisNumber != nil) {
            int32_t axis;
            if (!MPSGraphNormalizeAxis(axisNumber.integerValue, in->rank, &axis, error))
                return NO;
            if (scales != in->shape[axis])
                FAIL(@"quantization: %lld scales for an axis of %lld", (long long)scales, (long long)in->shape[axis]);
            for (int32_t d = axis + 1; d < in->rank; d++)
                p.inner *= (uint32_t)in->shape[d];
            p.length = (uint32_t)scales;
        } else {
            // blockwise: the scales replace the last dimension by the number of blocks in it
            BOOL fits = scale->rank == in->rank && in->rank > 0;
            for (int32_t d = 0; fits && d + 1 < in->rank; d++)
                fits = scale->shape[d] == in->shape[d];
            int64_t blocks = fits ? scale->shape[in->rank - 1] : 0;
            if (!fits || blocks < 1 || in->shape[in->rank - 1] % blocks != 0)
                FAIL(@"quantization: the scales do not divide the tensor into blocks");
            p.blockwise = 1;
            p.length = (uint32_t)in->shape[in->rank - 1];
            p.block = (uint32_t)(in->shape[in->rank - 1] / blocks);
        }
    }

    MPSGraphBinding zero;
    if (inputCount > 2) {
        int64_t count = MPSGraphTypeElementCount(&inputs[2].type);
        if (count != 1 && count != scales)
            FAIL(@"quantization: the zero points do not match the scales");
        p.zeroPointScalar = count == 1;
        zero.buffer = inputs[2].buffer;
        zero.offset = inputs[2].offset;
    } else {
        p.zeroPointScalar = 1;
        zero.buffer = [encoder bufferWithLength:4];
        zero.offset = 0;
        if (zero.buffer == nil)
            FAIL(@"quantization: cannot allocate the zero point");
        memset([zero.buffer contents], 0, 4);
    }
    if (p.count == 0)
        return YES;
    MPSGraphBinding bindings[4] = {
        { inputs[0].buffer, inputs[0].offset },
        { inputs[1].buffer, inputs[1].offset },
        zero,
        { outputs[0].buffer, outputs[0].offset },
    };
    return MPSGraphEncoderDispatch(encoder,
                                   MPSGraphMSLQuantize(dequantize, in->dataType, scale->dataType, outputs[0].type.dataType),
                                   "mpsgraph_quantize", bindings, 4, &p, sizeof(p), p.count, error);
}

static const MPSGraphKernel kQuantizationKernels[] = {
    { "quantize", 0, inferQuantize, encodeQuantize, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kQuantizationKernels)

@implementation MPSGraph (QuantizationOps)

- (MPSGraphTensor *)_quantization:(BOOL)dequantize
                           tensor:(MPSGraphTensor *)tensor
                            scale:(MPSGraphTensor *)scale
                        zeroPoint:(MPSGraphTensor *)zeroPoint
                         dataType:(MPSDataType)dataType
                             axis:(NSNumber *)axis
                             name:(NSString *)name
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary:@{
        @"dequantize": @(dequantize), @"dataType": @((uint32_t)dataType),
    }];
    if (axis != nil)
        attributes[@"axis"] = axis;
    NSArray<MPSGraphTensor *> *inputs = zeroPoint != nil ? @[ tensor, scale, zeroPoint ] : @[ tensor, scale ];
    return [self _tensorWithKernel:"quantize" inputs:inputs attributes:attributes name:name];
}

- (MPSGraphTensor *)quantizeTensor:(MPSGraphTensor *)tensor scale:(double)scale zeroPoint:(double)zeroPoint
                          dataType:(MPSDataType)dataType name:(NSString *)name
{
    return [self _quantization:NO tensor:tensor
                         scale:[self constantWithScalar:scale dataType:MPSDataTypeFloat32]
                     zeroPoint:[self constantWithScalar:zeroPoint dataType:dataType]
                      dataType:dataType axis:nil name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor scale:(double)scale zeroPoint:(double)zeroPoint
                            dataType:(MPSDataType)dataType name:(NSString *)name
{
    return [self _quantization:YES tensor:tensor
                         scale:[self constantWithScalar:scale dataType:dataType]
                     zeroPoint:[self constantWithScalar:zeroPoint dataType:tensor.dataType]
                      dataType:dataType axis:nil name:name];
}

- (MPSGraphTensor *)quantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                         zeroPoint:(double)zeroPoint dataType:(MPSDataType)dataType axis:(NSInteger)axis
                              name:(NSString *)name
{
    return [self _quantization:NO tensor:tensor scale:scaleTensor
                     zeroPoint:[self constantWithScalar:zeroPoint dataType:dataType]
                      dataType:dataType axis:@(axis) name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                           zeroPoint:(double)zeroPoint dataType:(MPSDataType)dataType axis:(NSInteger)axis
                                name:(NSString *)name
{
    return [self _quantization:YES tensor:tensor scale:scaleTensor
                     zeroPoint:[self constantWithScalar:zeroPoint dataType:tensor.dataType]
                      dataType:dataType axis:@(axis) name:name];
}

- (MPSGraphTensor *)quantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                   zeroPointTensor:(MPSGraphTensor *)zeroPointTensor dataType:(MPSDataType)dataType
                              axis:(NSInteger)axis name:(NSString *)name
{
    return [self _quantization:NO tensor:tensor scale:scaleTensor zeroPoint:zeroPointTensor
                      dataType:dataType axis:@(axis) name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                     zeroPointTensor:(MPSGraphTensor *)zeroPointTensor dataType:(MPSDataType)dataType
                                axis:(NSInteger)axis name:(NSString *)name
{
    return [self _quantization:YES tensor:tensor scale:scaleTensor zeroPoint:zeroPointTensor
                      dataType:dataType axis:@(axis) name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                     zeroPointTensor:(MPSGraphTensor *)zeroPointTensor dataType:(MPSDataType)dataType
                                name:(NSString *)name
{
    return [self _quantization:YES tensor:tensor scale:scaleTensor zeroPoint:zeroPointTensor
                      dataType:dataType axis:nil name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor scaleTensor:(MPSGraphTensor *)scaleTensor
                            dataType:(MPSDataType)dataType name:(NSString *)name
{
    return [self _quantization:YES tensor:tensor scale:scaleTensor zeroPoint:nil dataType:dataType axis:nil name:name];
}

- (MPSGraphTensor *)dequantizeTensor:(MPSGraphTensor *)tensor LUTTensor:(MPSGraphTensor *)LUTTensor
                                name:(NSString *)name
{
    return [self _tensorWithKernel:"dequantizeLUT" inputs:@[ LUTTensor, tensor ]
                        attributes:@{ @"axis": @0, @"batchDimensions": @0 } name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
