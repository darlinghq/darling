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

// Convolutions with a separable kernel (SDK: Convolution.h): one kernel along the rows, one down the columns.
//
// Compared with Apple's images (guest probes G-XM55 and G-XM80) in all formats and edge styles: the integer formats and
// Planar16F are equal. PlanarF differs by at most 128 units in the last place in the images that the probes printed in
// full; near zero it can be more.
//
// Not copied from Apple's library:
// - a NULL kernelY passes its checks; here it is an error, as a NULL kernelX is in both;
// - a NULL src or dest crashes; here it gives kvImageNullPointerArgument;
// - offsets that wrap around are accepted; here they are errors;
// - kvImageUseFP16Accumulator changes some Planar16F results; here it has no effect;
// - in place, results differ from the out-of-place ones; here they are the same;
// - with kvImageGetTempBufferSize, all but ARGB8888 write the image; here none does, as documented.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vImageInternal.h"

#pragma STDC FP_CONTRACT OFF

#define EDGE_STYLES (kvImageCopyInPlace | kvImageBackgroundColorFill | kvImageEdgeExtend | kvImageTruncateKernel)
#define KNOWN_FLAGS (EDGE_STYLES | kvImageLeaveAlphaUnchanged | kvImageDoNotTile | kvImageGetTempBufferSize | \
                     kvImagePrintDiagnosticsToConsole | kvImageUseFP16Accumulator)

typedef enum { SAMPLE_8, SAMPLE_16U, SAMPLE_16F, SAMPLE_F } Sample;
static const size_t SAMPLE_BYTES[] = { 1, 2, 2, 4 };

typedef struct {
    const float *taps;
    uint32_t width;
} Kernel;

typedef struct {
    const vImage_Buffer *src, *dest;
    vImagePixelCount x, y;
    Kernel across, down;
    float scale, bias;
    float background[4];
    vImage_Flags flags;
    Sample from, to;
    size_t channels;
} Convolution;

static float load(const uint8_t *row, Sample sample, size_t i) {
    const void *at = row + i * SAMPLE_BYTES[sample];
    float value;
    uint16_t bits;
    if (sample == SAMPLE_8)
        return *(const uint8_t *)at;
    if (sample == SAMPLE_F) {
        memcpy(&value, at, sizeof(value));
        return value;
    }
    memcpy(&bits, at, sizeof(bits));
    return sample == SAMPLE_16F ? half_to_float(bits) : bits;
}

static void store(uint8_t *row, Sample sample, size_t i, float value) {
    void *at = row + i * SAMPLE_BYTES[sample];
    uint16_t bits;
    if (sample == SAMPLE_8) {
        *(uint8_t *)at = clamp_round_u8(value);
        return;
    }
    if (sample == SAMPLE_F) {
        memcpy(at, &value, sizeof(value));
        return;
    }
    if (sample == SAMPLE_16F)
        bits = float_to_half(value);
    else
        bits = !(value > 0) ? 0 : value >= 65535 ? 65535 : (uint16_t)(value + 0.5f);
    memcpy(at, &bits, sizeof(bits));
}

// kvImageTruncateKernel: the weight of the whole kernel over that of its taps from `first` up to `end`. Not observed:
// taps that add up to 0 are not scaled.
static float truncation(Kernel kernel, int64_t first, int64_t end) {
    float total = 0, inside = 0;
    for (int64_t i = 0; i < kernel.width; i++) {
        total += kernel.taps[i];
        if (i >= first && i < end)
            inside += kernel.taps[i];
    }
    return inside == total || inside == 0 ? 1 : total / inside;
}

// QUIRK: macOS behaviour that the public documentation does not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM55, G-XM80 and G-XM83). Tests of this file: tests/src/vimage_sepconvolve.c.
// The order of the checks, but for the differences listed at the top. ARGB8888 does not know kvImageTruncateKernel; it
// accepts kvImageLeaveAlphaUnchanged but convolves the alpha channel all the same.
static vImage_Error check(const Convolution *c) {
    const vImage_Buffer *src = c->src, *dest = c->dest;
    if (!src->data || !dest->data || !c->across.taps || !c->down.taps)
        return kvImageNullPointerArgument;
    if (dest->width > src->width)
        return kvImageRoiLargerThanInputBuffer;
    if (c->x > src->width - dest->width)
        return kvImageInvalidOffset_X;
    if (dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (c->y > src->height - dest->height)
        return kvImageInvalidOffset_Y;
    if (!(c->across.width & c->down.width & 1))
        return kvImageInvalidKernelSize;
    if (c->flags & ~(vImage_Flags)(c->channels == 4 ? KNOWN_FLAGS & ~kvImageTruncateKernel : KNOWN_FLAGS))
        return kvImageUnknownFlagsBit;
    const vImage_Flags edge = c->flags & EDGE_STYLES;
    return edge && !(edge & (edge - 1)) ? kvImageNoError : kvImageInvalidEdgeStyle;
}

// Row y of the source, convolved down the columns, into line: the pixels under the kernel across, from
// `before` pixels left of the region of interest on.
static void convolve_down(const Convolution *c, const uint8_t *data, size_t stride, int64_t y, float *line,
                          size_t length) {
    const size_t channels = c->channels;
    const int64_t before = c->across.width / 2, rows = (int64_t)c->src->height, top = y - c->down.width / 2;
    const int64_t left = (int64_t)c->x - before; // of the line, in the source
    const size_t first = left < 0 ? (size_t)-left : 0;
    const int64_t inside = (int64_t)c->src->width - left;
    const size_t end = inside < (int64_t)length ? (size_t)inside : length;
    float outside[4] = { 0 };

    memset(line, 0, length * channels * sizeof(*line));
    for (uint32_t i = 0; i < c->down.width; i++) {
        const float tap = c->down.taps[i];
        int64_t row = top + i;
        const bool beyond = row < 0 || row >= rows;
        for (size_t channel = 0; channel < channels; channel++)
            outside[channel] = fmaf(tap, c->background[channel], outside[channel]);
        if (beyond && (c->flags & kvImageTruncateKernel))
            continue;
        if (beyond && (c->flags & kvImageBackgroundColorFill)) {
            for (size_t j = first * channels; j < end * channels; j++)
                line[j] = fmaf(tap, c->background[j % channels], line[j]);
            continue;
        }
        row = row < 0 ? 0 : row >= rows ? rows - 1 : row;
        const uint8_t *from = data + (size_t)row * stride;
        const size_t start = (size_t)(left + (int64_t)first) * channels;
        for (size_t j = 0; j < (end - first) * channels; j++)
            line[first * channels + j] = fmaf(tap, load(from, c->from, start + j), line[first * channels + j]);
    }
    if (c->flags & kvImageTruncateKernel) {
        const float scale = truncation(c->down, -top, rows - top);
        for (size_t j = first * channels; scale != 1 && j < end * channels; j++)
            line[j] *= scale;
    } else {
        for (size_t j = 0; j < length; j++) {
            if (j >= first && j < end)
                continue;
            const float *pixel = c->flags & kvImageBackgroundColorFill ? outside :
                line + (j < first ? first : end - 1) * channels;
            memcpy(line + j * channels, pixel, channels * sizeof(*line));
        }
    }
}

static vImage_Error convolve(Convolution c) {
    if (!c.src || !c.dest)
        return kvImageNullPointerArgument;
    if (!c.dest->width || !c.dest->height)
        return kvImageNoError;
    vImage_Error error = check(&c);
    // The caller's buffer is not used, so the size of the temporary buffer is 0.
    if (error != kvImageNoError || (c.flags & kvImageGetTempBufferSize))
        return error;

    const size_t width = c.dest->width, height = c.dest->height, channels = c.channels;
    const int64_t halfWidth = c.across.width / 2, halfHeight = c.down.width / 2;
    const size_t limit = SIZE_MAX / sizeof(float) / channels;
    if (width > limit || (uint64_t)halfWidth > (limit - width) / 2)
        return kvImageMemoryAllocationError;
    const size_t length = width + 2 * (size_t)halfWidth;
    const uint8_t *data = c.src->data;
    size_t stride = c.src->rowBytes;
    uint8_t *copy = NULL;
    float *line = malloc(length * channels * sizeof(float));
    const size_t fromBytes = channels * SAMPLE_BYTES[c.from], toBytes = channels * SAMPLE_BYTES[c.to];
    if (!line || (buffers_overlap(c.src, fromBytes, c.dest, toBytes) &&
                  !stage_buffer_copy(c.src, c.src->height, c.src->width, fromBytes, &copy, &data, &stride))) {
        free(line);
        return kvImageMemoryAllocationError;
    }

    for (size_t row = 0; row < height; row++) {
        const int64_t y = (int64_t)(c.y + row);
        const uint8_t *center = data + (size_t)y * stride + c.x * fromBytes;
        uint8_t *out = (uint8_t *)c.dest->data + row * c.dest->rowBytes;
        const bool leaves = y < halfHeight || y + halfHeight >= (int64_t)c.src->height;
        if (!((c.flags & kvImageCopyInPlace) && leaves))
            convolve_down(&c, data, stride, y, line, length);
        for (size_t column = 0; column < width; column++) {
            const int64_t x = (int64_t)(c.x + column);
            const bool copied = (c.flags & kvImageCopyInPlace) &&
                (leaves || x < halfWidth || x + halfWidth >= (int64_t)c.src->width);
            const float scale = c.flags & kvImageTruncateKernel ?
                truncation(c.across, halfWidth - x, halfWidth - x + (int64_t)c.src->width) * c.scale : c.scale;
            for (size_t channel = 0; channel < channels; channel++) {
                const size_t i = column * channels + channel;
                if (copied) {
                    store(out, c.to, i, load(center, c.from, i) * c.scale); // without the bias, as on macOS (G-XM83)
                    continue;
                }
                float sum = 0;
                for (uint32_t tap = 0; tap < c.across.width; tap++)
                    sum = fmaf(c.across.taps[tap], line[i + tap * channels], sum);
                store(out, c.to, i, sum * scale + c.bias);
            }
        }
    }
    free(copy);
    free(line);
    return kvImageNoError;
}

#define PARAMETERS const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX, \
    uint32_t kernelX_width, const float *kernelY, uint32_t kernelY_width
#define COMMON .src = src, .dest = dest, .x = srcOffsetToROI_X, .y = srcOffsetToROI_Y, .flags = flags, \
    .across = { kernelX, kernelX_width }, .down = { kernelY, kernelY_width }, .bias = bias

vImage_Error vImageSepConvolve_Planar8(PARAMETERS, float bias, Pixel_16U backgroundColor, vImage_Flags flags) {
    return convolve((Convolution){ COMMON, .scale = 1, .from = SAMPLE_8, .to = SAMPLE_8, .channels = 1,
                                   .background = { backgroundColor } });
}

vImage_Error vImageSepConvolve_PlanarF(PARAMETERS, float bias, Pixel_F backgroundColor, vImage_Flags flags) {
    return convolve((Convolution){ COMMON, .scale = 1, .from = SAMPLE_F, .to = SAMPLE_F, .channels = 1,
                                   .background = { backgroundColor } });
}

vImage_Error vImageSepConvolve_Planar16F(PARAMETERS, float bias, Pixel_16F backgroundColor, vImage_Flags flags) {
    return convolve((Convolution){ COMMON, .scale = 1, .from = SAMPLE_16F, .to = SAMPLE_16F, .channels = 1,
                                   .background = { half_to_float(backgroundColor) } });
}

vImage_Error vImageSepConvolve_Planar16U(PARAMETERS, float bias, Pixel_16U backgroundColor, vImage_Flags flags) {
    return convolve((Convolution){ COMMON, .scale = 1, .from = SAMPLE_16U, .to = SAMPLE_16U, .channels = 1,
                                   .background = { backgroundColor } });
}

vImage_Error vImageSepConvolve_Planar8to16U(PARAMETERS, float scale, float bias, Pixel_8 backgroundColor,
                                            vImage_Flags flags) {
    return convolve((Convolution){ COMMON, .scale = scale, .from = SAMPLE_8, .to = SAMPLE_16U, .channels = 1,
                                   .background = { backgroundColor } });
}

vImage_Error vImageSepConvolve_ARGB8888(PARAMETERS, float bias, const Pixel_8888 backgroundColor,
                                        vImage_Flags flags) {
    Convolution c = { COMMON, .scale = 1, .from = SAMPLE_8, .to = SAMPLE_8, .channels = 4 };
    // Our choice: no colour is black, as in the other convolutions.
    for (int i = 0; backgroundColor && i < 4; i++)
        c.background[i] = backgroundColor[i];
    return convolve(c);
}
