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

// Metal Shading Language generators and parameter structs of the image operations: convolution,
// pooling, normalization, padding, resizing, grid sampling and stencils. Plain C, like MPSGraphMSL.h.
// Parameter structs hold 32-bit fields only and are declared identically in the generated sources.

#ifndef MPSGraphImageMSL_h
#define MPSGraphImageMSL_h

#include "MPSGraphMSL.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- convolution (2D convolutions run as 3D ones with a depth of 1) ----

enum {
    MPSGraphConvForward = 0,  // x, w -> y
    MPSGraphConvDataGradient, // y (gradient), w -> x-shaped (also convolution transpose)
    MPSGraphConvWeightsGradient, // y (gradient), x -> w-shaped
};

// Tensors are addressed by element strides, so any data or weights layout works. x and y strides
// are for (batch, channel, z, y, x); weight strides for (o, i, z, y, x). With depthwise set, the
// weight's o index is the channel multiplier and its i index the group (input channel).
typedef struct MPSGraphConvParams {
    uint32_t count;
    uint32_t batch;
    uint32_t groups;
    uint32_t outPerGroup;
    uint32_t inPerGroup;
    uint32_t depthwise;
    uint32_t shiftedFilter; // the weights gradient of a 2D depthwise convolution, see the quirk
    uint32_t inSize[3];
    uint32_t outSize[3];
    uint32_t kernelSize[3];
    uint32_t stride[3];
    uint32_t dilation[3];
    uint32_t padLo[3];
    uint32_t xStride[5];
    uint32_t yStride[5];
    uint32_t wStride[5];
} MPSGraphConvParams;

// Inputs at buffers 0 and 1 (see the mode), output at 2, params at 3. Function: mpsgraph_conv.
char *MPSGraphMSLConvolution(uint32_t mode, uint32_t type);

// ---- pooling ----

enum {
    MPSGraphPoolMax = 0,
    MPSGraphPoolAverage,
    MPSGraphPoolL2,
    MPSGraphPoolMaxIndex,            // x -> int32 indices of the maxima
    MPSGraphPoolMaxGradient,         // g, x
    MPSGraphPoolAverageGradient,     // g, x (x only for its shape)
    MPSGraphPoolL2Gradient,          // g, x
    MPSGraphPoolMaxIndexedGradient,  // g, indices
    MPSGraphPoolModeCount,
};

// A window over every dimension of the tensor; dimensions that are not pooled have size 1.
typedef struct MPSGraphPoolParams {
    uint32_t count;
    uint32_t rank;
    uint32_t includeZeros;
    uint32_t flatDims;   // number of innermost dimensions indices are flattened over
    uint32_t localIndex; // 1: indices are relative to the window
    uint32_t inShape[MPSGRAPH_MAX_RANK];
    uint32_t outShape[MPSGRAPH_MAX_RANK];
    uint32_t kernelSize[MPSGRAPH_MAX_RANK];
    uint32_t stride[MPSGRAPH_MAX_RANK];
    uint32_t dilation[MPSGRAPH_MAX_RANK];
    uint32_t padLo[MPSGRAPH_MAX_RANK];
} MPSGraphPoolParams;

// Forward: x at 0, output at 1, params at 2. Gradients: inputs at 0 and 1, output at 2, params at 3.
// Function: mpsgraph_pool.
char *MPSGraphMSLPool(uint32_t mode, uint32_t type);

// ---- normalization ----

enum {
    MPSGraphMomentMean = 0,      // x
    MPSGraphMomentVariance,      // x
    MPSGraphMomentVarianceMean,  // x, mean
    MPSGraphMomentSum,           // g (beta gradient)
    MPSGraphMomentGammaGradient, // g, x, mean, variance
    MPSGraphMomentModeCount,
};

// Reduction keeping the reduced dimensions with length 1. auxStride0/1 index the mean and variance
// (broadcast against the output) from the output coordinates.
typedef struct MPSGraphMomentParams {
    uint32_t outCount;
    uint32_t rank;
    uint32_t redCount;
    uint32_t redRank;
    float epsilon;
    uint32_t outShape[MPSGRAPH_MAX_RANK];
    uint32_t inStride[MPSGRAPH_MAX_RANK];
    uint32_t redShape[MPSGRAPH_MAX_RANK];
    uint32_t redStride[MPSGRAPH_MAX_RANK];
    uint32_t auxStride0[MPSGRAPH_MAX_RANK];
    uint32_t auxStride1[MPSGRAPH_MAX_RANK];
} MPSGraphMomentParams;

// Inputs at 0.., output after them, params last. Function: mpsgraph_moment.
char *MPSGraphMSLMoment(uint32_t mode, uint32_t type);

#define MPSGRAPH_NORM_MAX_INPUTS 7

// Elementwise over up to seven broadcast inputs.
typedef struct MPSGraphNormalizeParams {
    uint32_t count;
    uint32_t rank;
    float epsilon;
    float inverseCount; // 1 / number of elements each moment was taken over
    uint32_t shape[MPSGRAPH_MAX_RANK];
    uint32_t stride[MPSGRAPH_NORM_MAX_INPUTS][MPSGRAPH_MAX_RANK];
} MPSGraphNormalizeParams;

// gradient 0: x, mean, variance, gamma, beta at 0..4, output 5, params 6.
// gradient 1: g, x, mean, variance, gamma, gammaGradient, betaGradient at 0..6, output 7, params 8.
// Function: mpsgraph_normalize.
char *MPSGraphMSLNormalize(int gradient, uint32_t type);

// ---- padding ----

typedef struct MPSGraphPadParams {
    uint32_t count;
    uint32_t rank;
    uint32_t mode; // MPSGraphPaddingMode
    float constantValue;
    uint32_t inShape[MPSGRAPH_MAX_RANK];
    uint32_t outShape[MPSGRAPH_MAX_RANK];
    int32_t padLo[MPSGRAPH_MAX_RANK];
} MPSGraphPadParams;

// x at 0, output at 1, params at 2. Function: mpsgraph_pad.
char *MPSGraphMSLPad(uint32_t type);

// ---- one axis passes (pad gradient, resize, resize gradient) ----

enum {
    MPSGraphAxisPadGradient = 0,
    MPSGraphAxisResize,
    MPSGraphAxisResizeGradient,
    MPSGraphAxisModeCount,
};

// The input and output differ only in the length of dimension axis. before is the product of the
// dimensions before it, after of those after it.
typedef struct MPSGraphAxisParams {
    uint32_t count;
    uint32_t before;
    uint32_t after;
    uint32_t inLength;
    uint32_t outLength;
    uint32_t mode;     // padding mode, or 1 for bilinear / 0 for nearest resizing
    uint32_t rounding; // MPSGraphResizeNearestRoundingMode
    int32_t padLo;
    float scale;       // the sampled position of destination index i is i * scale + offset
    float offset;
} MPSGraphAxisParams;

// Input at 0, output at 1, params at 2. Function: mpsgraph_axis.
char *MPSGraphMSLAxis(uint32_t kind, uint32_t type);

// ---- grid sampling ----

typedef struct MPSGraphSampleParams {
    uint32_t count;
    uint32_t batch;
    uint32_t channels;
    uint32_t outHeight;
    uint32_t outWidth;
    uint32_t inHeight;
    uint32_t inWidth;
    uint32_t xStride[4]; // (n, c, h, w)
    uint32_t yStride[4];
    uint32_t normalizeCoordinates;
    uint32_t relativeCoordinates;
    uint32_t alignCorners;
    uint32_t paddingMode;
    uint32_t bilinear;
    uint32_t rounding;
    float constantValue;
} MPSGraphSampleParams;

// x at 0, coordinates (float, N x H x W x 2) at 1, output at 2, params at 3. Function: mpsgraph_sample.
char *MPSGraphMSLSample(uint32_t type, uint32_t coordinateType);

// ---- stencil ----

typedef struct MPSGraphStencilParams {
    uint32_t count;
    uint32_t batch;
    uint32_t reduction; // MPSGraphReductionMode
    uint32_t boundary;  // MPSGraphPaddingMode
    float constantValue;
    uint32_t inShape[4];
    uint32_t outShape[4];
    uint32_t weightShape[4];
    uint32_t stride[4];
    uint32_t dilation[4];
    int32_t start[4]; // input position of weight 0 of output 0
} MPSGraphStencilParams;

// x at 0, weights at 1, output at 2, params at 3. Function: mpsgraph_stencil.
char *MPSGraphMSLStencil(uint32_t type);

#ifdef __cplusplus
}
#endif

#endif /* MPSGraphImageMSL_h */
