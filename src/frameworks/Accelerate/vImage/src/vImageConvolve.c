/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM55). Tests of this file: tests/src/vimage_convolve_matrix.c.
// Convolutions of the SDK's vImage Convolution.h. Arithmetic, edge styles and errors follow guest probe G-XM55
// (Apple's library called in a Darling guest, arm64 only).
//
// The integer, box and tent functions give Apple's results. The functions with float kernels are NOT bit-exact:
// each result is bias, then one fused multiply-add per tap in row-major order. Largest difference in the probe:
//   Convolve and WithBias ARGBFFFF: 1024 ulp; MultiKernel ARGBFFFF: 128 ulp
//   WithBias PlanarF: 1683 ulp (the large ones are where the sum cancels)
//   Convolve and WithBias Planar16F: 1 ulp of binary16
//   FloatKernel ARGB8888: 20 of the 8-bit results differ
// kvImageTruncateKernel rescales the float sum by total weight / weight inside the image and then adds the bias as
// it is. That is what Apple's ARGBFFFF results show: bit for bit in the edge cases, where the bias is 0, and within
// the difference above for MultiKernel's nonzero biases. The header's sentence that the bias is adjusted too is not
// followed, as Apple's library does not follow it. FloatKernel_ARGB8888 and Planar16F could not be compared:
// Apple's return kvImageMemoryAllocationError.
//
// Not copied from Apple's library:
// - MultiKernel gives 255 for a divisor of 0; here it stands for 1, as in the other functions;
// - empty (0 x N) kernels and offsets that wrap around are accepted; here they are errors;
// - TentConvolve_ARGB8888 copies one more channel from the source for each of the flag bits 0x100, 0x200 and
//   0x400; here they change nothing;
// - in place, Apple's results differ from its own out-of-place ones; here they are the same;
// - NULL arguments that crash give kvImageNullPointerArgument;
// - Planar16F returns kvImageMemoryAllocationError without an edge style; here kvImageInvalidEdgeStyle;
// - FloatKernel_ARGB8888 and Planar16F fail with the same code for kvImageTruncateKernel; here it works.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "vImageInternal.h"

#pragma STDC FP_CONTRACT OFF

#define EDGE_STYLES (kvImageCopyInPlace | kvImageBackgroundColorFill | kvImageEdgeExtend | kvImageTruncateKernel)
#define FLOAT_KERNEL_FLAGS (EDGE_STYLES | kvImageDoNotTile | kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole)
// 0x1000 is kvImageUseFP16Accumulator
#define HALF_FLAGS (FLOAT_KERNEL_FLAGS | kvImageLeaveAlphaUnchanged | 0x1000)

typedef enum { SAMPLE_8, SAMPLE_16F, SAMPLE_F } Sample;
// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM55). Tests of this file: tests/src/vimage_convolve_matrix.c.
// The order of the argument checks differs between Apple's functions.
typedef enum { CHECK_PLANAR, CHECK_ARGB8888, CHECK_SIZED, CHECK_FLOAT_KERNEL, CHECK_16F } Checks;
typedef enum { BOX, TENT, KERNEL_16, KERNEL_F } Weights;

typedef struct {
    const vImage_Buffer *src, *dest;
    vImagePixelCount x, y;
    uint32_t height, width;
    vImage_Flags flags;
    Sample sample;
    int channels;
    Weights weights;
    const void *background; // one pixel, NULL for zero
    const int16_t *kernel[4];
    const float *kernelF[4];
    int32_t divisor[4], bias[4];
    float biasF[4];
    bool addHalfDivisor;
} Convolution;

static bool one_edge_style(vImage_Flags flags) {
    vImage_Flags edge = flags & EDGE_STYLES;
    return edge && !(edge & (edge - 1));
}

// True when there is something to compute; otherwise *result is what the function returns.
static bool prepare(const Convolution *c, Checks checks, bool nullKernel, vImage_Error *result) {
    const vImage_Buffer *src = c->src, *dest = c->dest;
    bool temp = c->flags & kvImageGetTempBufferSize;

    *result = kvImageNullPointerArgument;
    if (!dest)
        return false;
    bool empty = !dest->width || !dest->height;
    *result = kvImageNoError;
    if ((checks == CHECK_PLANAR && temp) || (checks != CHECK_16F && empty))
        return false;
    *result = kvImageNullPointerArgument;
    if (!src)
        return false;
    bool noData = !src->data || !dest->data;
    if ((checks == CHECK_FLOAT_KERNEL || checks == CHECK_16F) && noData)
        return false;

    bool tooWide = dest->width > src->width, tooHigh = dest->height > src->height;
    bool badX = !tooWide && c->x > src->width - dest->width;
    bool badY = !tooHigh && c->y > src->height - dest->height;
    if (tooWide || badX || tooHigh || badY) {
        if (checks == CHECK_SIZED)
            *result = kvImageBufferSizeMismatch;
        else if (checks == CHECK_16F || tooWide || (!badX && tooHigh))
            *result = kvImageRoiLargerThanInputBuffer;
        else
            *result = badX ? kvImageInvalidOffset_X : kvImageInvalidOffset_Y;
        return false;
    }
    *result = kvImageInvalidKernelSize;
    if (!(c->height & 1) || !(c->width & 1))
        return false;
    *result = kvImageInvalidEdgeStyle;
    if (checks == CHECK_FLOAT_KERNEL && !one_edge_style(c->flags))
        return false;
    if (checks == CHECK_FLOAT_KERNEL || checks == CHECK_16F) {
        *result = kvImageUnknownFlagsBit;
        if (c->flags & ~(vImage_Flags)(checks == CHECK_16F ? HALF_FLAGS : FLOAT_KERNEL_FLAGS))
            return false;
        *result = kvImageNoError;
        if (temp || empty)
            return false;
    }
    // No scratch memory is used, so the size of the temporary buffer is 0.
    if ((checks == CHECK_ARGB8888 || checks == CHECK_SIZED) && temp) {
        *result = one_edge_style(c->flags) ? kvImageNoError : kvImageInvalidEdgeStyle;
        return false;
    }
    *result = kvImageNullPointerArgument;
    if (nullKernel && (checks == CHECK_PLANAR || checks == CHECK_ARGB8888))
        return false;
    *result = kvImageInvalidEdgeStyle;
    if (!one_edge_style(c->flags))
        return false;
    *result = kvImageNullPointerArgument;
    return !nullKernel && !noData;
}

static size_t sample_size(Sample sample) {
    return sample == SAMPLE_8 ? 1 : sample == SAMPLE_16F ? 2 : 4;
}

// The source pixel under a kernel element at (x, y), or NULL when kvImageTruncateKernel leaves it out.
static const uint8_t *tap(const Convolution *c, int64_t x, int64_t y) {
    static const float zero[4];
    int64_t width = (int64_t)c->src->width, height = (int64_t)c->src->height;
    if (x < 0 || x >= width || y < 0 || y >= height) {
        if (c->flags & kvImageBackgroundColorFill)
            return c->background ? c->background : (const void *)zero;
        if (!(c->flags & kvImageEdgeExtend))
            return NULL;
        x = x < 0 ? 0 : x >= width ? width - 1 : x;
        y = y < 0 ? 0 : y >= height ? height - 1 : y;
    }
    return (const uint8_t *)c->src->data + y * c->src->rowBytes + x * c->channels * sample_size(c->sample);
}

static int64_t weight(const Convolution *c, int channel, uint32_t row, uint32_t column) {
    if (c->weights == BOX)
        return 1;
    if (c->weights == TENT) {
        int64_t h = c->height / 2, w = c->width / 2;
        return (h + 1 - llabs((int64_t)row - h)) * (w + 1 - llabs((int64_t)column - w));
    }
    return c->kernel[channel][(size_t)row * c->width + column];
}

static uint8_t integer_result(const Convolution *c, int channel, int64_t x, int64_t y) {
    int64_t sum = 0, total = 0, inside = 0;
    bool left = false; // a tap left out by kvImageTruncateKernel
    for (uint32_t row = 0; row < c->height; row++) {
        for (uint32_t column = 0; column < c->width; column++) {
            const uint8_t *pixel = tap(c, x + column - c->width / 2, y + row - c->height / 2);
            int64_t k = weight(c, channel, row, column);
            total += k;
            if (pixel) {
                sum += k * pixel[channel];
                inside += k;
            } else {
                left = true;
            }
        }
    }

    int64_t divisor, bias = c->bias[channel];
    if (c->weights == BOX || c->weights == TENT) {
        divisor = inside;
    } else {
        divisor = c->divisor[channel] ? c->divisor[channel] : 1;
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest,
        // arm64 only (guest probes G-XM55 and G-XM74). Tests of this file: tests/src/vimage_convolve_matrix.c.
        // Truncation rescales the sum toward zero, not the divisor or the bias. When the weight of the whole kernel
        // or of its part inside the image is 0, the sum counts as 0, so the result is bias / divisor.
        // Seen for the second rule: Convolve_Planar8, Convolve_ARGB8888 and ConvolveWithBias_ARGB8888. Not observed,
        // our choice: the same in ConvolveWithBias_Planar8 and ConvolveMultiKernel_ARGB8888.
        if (left && (!inside || !total)) {
            sum = 0;
        } else if (inside != total) {
            int64_t product;
            if (__builtin_mul_overflow(sum, total, &product))
                sum = (int64_t)((double)sum * total / inside);
            else
                sum = product / inside;
        }
    }
    int64_t value = (sum + bias + (c->addHalfDivisor ? divisor / 2 : 0)) / divisor;
    return value < 0 ? 0 : value > 255 ? 255 : (uint8_t)value;
}

static float load(const Convolution *c, const uint8_t *pixel, int channel) {
    if (c->sample == SAMPLE_8)
        return pixel[channel];
    if (c->sample == SAMPLE_16F) {
        uint16_t half;
        memcpy(&half, pixel + channel * sizeof(half), sizeof(half));
        return half_to_float(half);
    }
    float value;
    memcpy(&value, pixel + channel * sizeof(value), sizeof(value));
    return value;
}

static void float_result(const Convolution *c, int channel, int64_t x, int64_t y, uint8_t *out) {
    const float *kernel = c->kernelF[channel];
    float bias = c->biasF[channel], scale = 1;
    if (c->flags & kvImageTruncateKernel) {
        float total = 0, inside = 0;
        for (uint32_t row = 0; row < c->height; row++) {
            for (uint32_t column = 0; column < c->width; column++) {
                float k = kernel[(size_t)row * c->width + column];
                total += k;
                if (tap(c, x + column - c->width / 2, y + row - c->height / 2))
                    inside += k;
            }
        }
        if (inside != total && inside != 0)
            scale = total / inside;
    }

    float sum = scale == 1 ? bias : 0;
    for (uint32_t row = 0; row < c->height; row++) {
        for (uint32_t column = 0; column < c->width; column++) {
            const uint8_t *pixel = tap(c, x + column - c->width / 2, y + row - c->height / 2);
            if (pixel)
                sum = fmaf(kernel[(size_t)row * c->width + column], load(c, pixel, channel), sum);
        }
    }
    if (scale != 1)
        sum = sum * scale + bias;

    if (c->sample == SAMPLE_8) {
        float rounded = floorf(sum + 0.5f);
        out[channel] = rounded >= 255 ? 255 : rounded > 0 ? (uint8_t)rounded : 0;
    } else if (c->sample == SAMPLE_16F) {
        uint16_t half = float_to_half(sum);
        memcpy(out + channel * sizeof(half), &half, sizeof(half));
    } else {
        memcpy(out + channel * sizeof(sum), &sum, sizeof(sum));
    }
}

static vImage_Error convolve(const Convolution *c, Checks checks, bool nullKernel) {
    vImage_Error result;
    if (!prepare(c, checks, nullKernel, &result))
        return result;

    size_t width = c->dest->width, height = c->dest->height;
    size_t sample = sample_size(c->sample), pixel = c->channels * sample;
    if (width > SIZE_MAX / pixel / height)
        return kvImageMemoryAllocationError;
    // Results are staged so that dest may share memory with src.
    uint8_t *staged = malloc(width * height * pixel);
    if (!staged)
        return kvImageMemoryAllocationError;

    int64_t halfHeight = c->height / 2, halfWidth = c->width / 2;
    for (size_t row = 0; row < height; row++) {
        for (size_t column = 0; column < width; column++) {
            int64_t x = (int64_t)(c->x + column), y = (int64_t)(c->y + row);
            const uint8_t *center = (const uint8_t *)c->src->data + y * c->src->rowBytes + x * pixel;
            uint8_t *out = staged + (row * width + column) * pixel;
            bool leaves = x < halfWidth || y < halfHeight || x + halfWidth >= (int64_t)c->src->width ||
                          y + halfHeight >= (int64_t)c->src->height;
            if ((c->flags & kvImageCopyInPlace) && leaves) {
                memcpy(out, center, pixel);
                continue;
            }
            for (int channel = 0; channel < c->channels; channel++) {
                if (channel == 0 && c->channels == 4 && (c->flags & kvImageLeaveAlphaUnchanged))
                    memcpy(out, center, sample);
                else if (c->weights == KERNEL_F)
                    float_result(c, channel, x, y, out);
                else
                    out[channel] = integer_result(c, channel, x, y);
            }
        }
    }
    for (size_t row = 0; row < height; row++)
        memcpy((uint8_t *)c->dest->data + row * c->dest->rowBytes, staged + row * width * pixel, width * pixel);
    free(staged);
    return kvImageNoError;
}

#define ROI_PARAMETERS const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y
#define COMMON .src = src, .dest = dest, .x = srcOffsetToROI_X, .y = srcOffsetToROI_Y, .flags = flags, \
    .height = kernel_height, .width = kernel_width

static vImage_Error integer_convolve(Convolution c, const int16_t *kernel, int32_t divisor, int32_t bias) {
    for (int channel = 0; channel < c.channels; channel++) {
        c.kernel[channel] = kernel;
        c.divisor[channel] = divisor;
        c.bias[channel] = bias;
    }
    return convolve(&c, c.channels == 4 ? CHECK_ARGB8888 : CHECK_PLANAR, !kernel);
}

static vImage_Error float_convolve(Convolution c, Checks checks, const float *kernel, float bias) {
    for (int channel = 0; channel < c.channels; channel++) {
        c.kernelF[channel] = kernel;
        c.biasF[channel] = bias;
    }
    return convolve(&c, checks, !kernel);
}

vImage_Error vImageConvolve_Planar8(ROI_PARAMETERS, const int16_t *kernel, uint32_t kernel_height,
        uint32_t kernel_width, int32_t divisor, Pixel_8 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 1, .weights = KERNEL_16,
        .background = &backgroundColor, .addHalfDivisor = true };
    return integer_convolve(c, kernel, divisor, 0);
}

vImage_Error vImageConvolveWithBias_Planar8(ROI_PARAMETERS, const int16_t *kernel, uint32_t kernel_height,
        uint32_t kernel_width, int32_t divisor, int32_t bias, Pixel_8 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 1, .weights = KERNEL_16,
        .background = &backgroundColor };
    return integer_convolve(c, kernel, divisor, bias);
}

vImage_Error vImageConvolve_ARGB8888(ROI_PARAMETERS, const int16_t *kernel, uint32_t kernel_height,
        uint32_t kernel_width, int32_t divisor, const Pixel_8888 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 4, .weights = KERNEL_16,
        .background = backgroundColor, .addHalfDivisor = true };
    return integer_convolve(c, kernel, divisor, 0);
}

vImage_Error vImageConvolveWithBias_ARGB8888(ROI_PARAMETERS, const int16_t *kernel, uint32_t kernel_height,
        uint32_t kernel_width, int32_t divisor, int32_t bias, const Pixel_8888 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 4, .weights = KERNEL_16,
        .background = backgroundColor };
    return integer_convolve(c, kernel, divisor, bias);
}

vImage_Error vImageConvolveMultiKernel_ARGB8888(ROI_PARAMETERS, const int16_t *kernels[4], uint32_t kernel_height,
        uint32_t kernel_width, const int32_t divisors[4], const int32_t biases[4],
        const Pixel_8888 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 4, .weights = KERNEL_16,
        .background = backgroundColor };
    bool null = !kernels || !divisors || !biases;
    for (int channel = 0; !null && channel < 4; channel++) {
        c.kernel[channel] = kernels[channel];
        c.divisor[channel] = divisors[channel];
        c.bias[channel] = biases[channel];
        null = !kernels[channel];
    }
    return convolve(&c, CHECK_ARGB8888, null);
}

vImage_Error vImageBoxConvolve_Planar8(ROI_PARAMETERS, uint32_t kernel_height, uint32_t kernel_width,
        Pixel_8 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON };
    vImage_Error result;
    if (!prepare(&c, CHECK_SIZED, false, &result))
        return result;
    return vImageBoxConvolveChannels(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel_height, kernel_width,
        &backgroundColor, flags & ~(vImage_Flags)kvImageLeaveAlphaUnchanged, 1);
}

vImage_Error vImageTentConvolve_Planar8(ROI_PARAMETERS, uint32_t kernel_height, uint32_t kernel_width,
        Pixel_8 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 1, .weights = TENT,
        .background = &backgroundColor, .addHalfDivisor = true };
    return convolve(&c, CHECK_SIZED, false);
}

vImage_Error vImageTentConvolve_ARGB8888(ROI_PARAMETERS, uint32_t kernel_height, uint32_t kernel_width,
        const Pixel_8888 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 4, .weights = TENT,
        .background = backgroundColor, .addHalfDivisor = true };
    return convolve(&c, CHECK_SIZED, false);
}

vImage_Error vImageConvolveWithBias_PlanarF(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, float bias, Pixel_F backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_F, .channels = 1, .weights = KERNEL_F,
        .background = &backgroundColor };
    return float_convolve(c, CHECK_PLANAR, kernel, bias);
}

vImage_Error vImageConvolve_Planar16F(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, Pixel_16F backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_16F, .channels = 1, .weights = KERNEL_F,
        .background = &backgroundColor };
    return float_convolve(c, CHECK_16F, kernel, 0);
}

vImage_Error vImageConvolveWithBias_Planar16F(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, float bias, Pixel_16F backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_16F, .channels = 1, .weights = KERNEL_F,
        .background = &backgroundColor };
    return float_convolve(c, CHECK_16F, kernel, bias);
}

vImage_Error vImageConvolve_ARGBFFFF(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, const Pixel_FFFF backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_F, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    return float_convolve(c, CHECK_PLANAR, kernel, 0);
}

vImage_Error vImageConvolveWithBias_ARGBFFFF(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, float bias, const Pixel_FFFF backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_F, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    return float_convolve(c, CHECK_PLANAR, kernel, bias);
}

vImage_Error vImageConvolveMultiKernel_ARGBFFFF(ROI_PARAMETERS, const float *kernels[4], uint32_t kernel_height,
        uint32_t kernel_width, const float biases[4], const Pixel_FFFF backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_F, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    bool null = !kernels || !biases;
    for (int channel = 0; !null && channel < 4; channel++) {
        c.kernelF[channel] = kernels[channel];
        c.biasF[channel] = biases[channel];
        null = !kernels[channel];
    }
    return convolve(&c, CHECK_PLANAR, null);
}

vImage_Error vImageConvolveFloatKernel_ARGB8888(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, float bias, const Pixel_8888 backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_8, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    return float_convolve(c, CHECK_FLOAT_KERNEL, kernel, bias);
}

vImage_Error vImageConvolve_ARGB16F(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, const Pixel_ARGB_16F backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_16F, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    return float_convolve(c, CHECK_16F, kernel, 0);
}

vImage_Error vImageConvolveWithBias_ARGB16F(ROI_PARAMETERS, const float *kernel, uint32_t kernel_height,
        uint32_t kernel_width, float bias, const Pixel_ARGB_16F backgroundColor, vImage_Flags flags) {
    Convolution c = { COMMON, .sample = SAMPLE_16F, .channels = 4, .weights = KERNEL_F,
        .background = backgroundColor };
    return float_convolve(c, CHECK_16F, kernel, bias);
}
