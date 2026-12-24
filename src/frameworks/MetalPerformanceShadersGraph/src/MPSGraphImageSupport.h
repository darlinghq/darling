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

// Helpers shared by the image operations (convolution, pooling, normalization, padding, resizing,
// sampling, stencils): descriptor values, tensor addressing and window geometry.

#ifndef MPSGraphImageSupport_h
#define MPSGraphImageSupport_h

#import "MPSGraphKernel.h"
#include "MPSGraphImageMSL.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static inline __attribute__((unused)) BOOL imageFail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

static inline __attribute__((unused)) BOOL imageIsFloat(MPSDataType type)
{
    return MPSGraphTypeClassOf(type) == MPSGraphTypeClassFloat;
}

// The output size of a window of the given size, stride and dilation over an input of length
// length, and the padding before it, for a padding style. length < 0 (unknown) gives -1.
static inline __attribute__((unused)) BOOL imageWindow(int64_t length, int64_t kernel, int64_t stride, int64_t dilation,
                                                        NSInteger style, int64_t padLo, int64_t padHi, BOOL ceilMode,
                                                        int64_t *outLength, int64_t *outPadLo, NSError **error)
{
    if (kernel < 1 || stride < 1 || dilation < 1)
        return imageFail(error, MPSGraphMakeError(@"window size, stride and dilation must be positive"));
    int64_t span = (kernel - 1) * dilation + 1;
    switch (style) {
        case MPSGraphPaddingStyleExplicit:
            break;
        case MPSGraphPaddingStyleTF_VALID:
            padLo = padHi = 0;
            break;
        case MPSGraphPaddingStyleTF_SAME:
        case MPSGraphPaddingStyleONNX_SAME_LOWER: {
            if (length < 0) {
                padLo = padHi = 0;
                break;
            }
            int64_t out = (length + stride - 1) / stride;
            int64_t total = (out - 1) * stride + span - length;
            if (total < 0)
                total = 0;
            // TF_SAME puts the odd element after the data, ONNX SAME_LOWER before it
            padLo = style == MPSGraphPaddingStyleTF_SAME ? total / 2 : (total + 1) / 2;
            padHi = total - padLo;
            break;
        }
        default:
            return imageFail(error, MPSGraphMakeError(@"padding style %ld is not supported", (long)style));
    }
    *outPadLo = padLo;
    if (length < 0) {
        *outLength = -1;
        return YES;
    }
    int64_t room = length + padLo + padHi - span;
    if (style == MPSGraphPaddingStyleTF_SAME || style == MPSGraphPaddingStyleONNX_SAME_LOWER)
        *outLength = (length + stride - 1) / stride;
    else if (room < 0)
        return imageFail(error, MPSGraphMakeError(@"the window is larger than the padded input"));
    else
        *outLength = (ceilMode ? (room + stride - 1) : room) / stride + 1;
    return YES;
}

// A shape given to an operation: a constant array, or the values of a tensor operand.
static inline __attribute__((unused)) BOOL imageShapeOperand(MPSShape *shape, const MPSGraphTypeInfo *tensor,
                                                             int64_t *values, int32_t *rank, NSError **error)
{
    *rank = -1;
    if (shape != nil) {
        if (shape.count > MPSGRAPH_MAX_RANK)
            return imageFail(error, MPSGraphMakeError(@"rank too large"));
        for (NSUInteger i = 0; i < shape.count; i++)
            values[i] = [shape[i] longLongValue];
        *rank = (int32_t)shape.count;
        return YES;
    }
    if (tensor == NULL || tensor->hostData == NULL)
        return YES; // unknown until the run
    NSUInteger count = 0;
    if (!MPSGraphReadHostIntegers(tensor, values, MPSGRAPH_MAX_RANK, &count, error))
        return NO;
    *rank = (int32_t)count;
    return YES;
}

static inline __attribute__((unused)) BOOL imageCount(const MPSGraphTypeInfo *type, uint32_t *count, NSError **error)
{
    int64_t n = MPSGraphTypeElementCount(type);
    if (n < 0 || n > INT32_MAX)
        return imageFail(error, MPSGraphMakeError(@"tensor is too large or of unknown size"));
    *count = (uint32_t)n;
    return YES;
}

#pragma clang diagnostic pop

#endif /* MPSGraphImageSupport_h */
