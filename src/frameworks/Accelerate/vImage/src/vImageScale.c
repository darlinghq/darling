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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comments below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// The vImageScale functions of the SDK's vImage Geometry.h: one resampling pass per axis through a temporary image,
// with a Lanczos filter (3 lobes, 5 with kvImageHighQualityResampling) and the edge pixels repeated outside.
// The filter of vImageResampling.c is not used: its taps, phases and precision differ, and the shears depend on them.
//
// Integer and half results equal macOS's on the cases the test pins. Elsewhere they can differ by a unit or two,
// float results in their last bits, as the float weights do (G-XM70: integer formats from 131x67 to 90x46 without
// kvImageHighQualityResampling and from 97x61 to 41x89 with it; half formats at many sizes).
// Not copied: across 1 and 2 channel float and half images a NaN or an infinity reaches more outputs in macOS, as if
// it read one more tap, of weight 0; in place at the same size its CbCr16F and ARGB16F results differ.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vImageInternal.h"

// A fused multiply-add would change both the positions and the float results.
#pragma STDC FP_CONTRACT OFF

enum { SAMPLE_8, SAMPLE_16U, SAMPLE_16S, SAMPLE_10, SAMPLE_16F, SAMPLE_F }; // from SAMPLE_16F on: filtered in float

typedef struct {
    uint8_t type, channels, bytes; // bytes of one pixel
} PixelFormat;

typedef union {
    float f;
    int32_t q; // Q14, for the integer formats
} Weight;

typedef struct {
    size_t taps, before; // source pixels read per output, and how many of them lie before its position
    unsigned phases;     // a power of two
    double offset;       // half a source pixel if the filter has an odd number of taps
    Weight *weights;     // [phases][taps]
} Kernel;

// Lines of pixels: `step` bytes from one pixel of a line to the next, `stride` from one line to the next.
typedef struct {
    uint8_t *data;
    size_t step, stride;
} Lines;

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// How the float weights of one phase become Q14 integers. The count of taps is rounded up to a multiple of 4, and
// the added taps, of weight 0, take part and are applied like the others (seen in shear results, G-XM73 and G-XM74;
// no scale result shows them). The products are truncated after adding a bias, searched so that the sum comes within
// 1 of 16384; the largest weight then takes the difference.
static void quantise(const float *weights, size_t count, Weight *out, size_t taps) {
    float bias = 0.5f, step = 0.25f;
    int64_t excess;
    for (int attempt = 0;; ++attempt) {
        excess = -16384;
        for (size_t t = 0; t < taps; ++t) {
            out[t].q = (int32_t)((t < count ? weights[t] * 16384.0f : 0.0f) + bias);
            excess += out[t].q;
        }
        if ((excess >= -1 && excess <= 1) || attempt > 8)
            break;
        if (attempt == 8)
            bias = excess < 0 ? 1.0f : 0.0f;
        else {
            bias += excess > 0 ? -step : step;
            step /= 2;
        }
    }
    size_t largest = 0;
    for (size_t t = 1; t < taps; ++t)
        if (labs(out[t].q) > labs(out[largest].q))
            largest = t;
    out[largest].q -= (int32_t)excess;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// The default filter sampled at a scale: its count of taps (rounded in double) and phases, and float arithmetic
// for the weights, which are normalised to a sum of 1. Apple's float weights still differ from these in their last
// bits.
static bool build_kernel(Kernel *kernel, float scale, bool highQuality, bool fixed) {
    const float pi = (float)M_PI, radius = highQuality ? 5 : 3, narrow = fminf(scale, 1);
    const double width = floor(2.0 * radius / (double)narrow + 0.5);
    // Our limit, to bound the table: a reduction of about 1 to 3 million. Well before it, from about 10000 to 1, the
    // Q14 weights of the integer formats degenerate; macOS has not been observed there.
    if (!(width <= 1 << 24))
        return false;
    size_t count = (size_t)width;
    unsigned phases = 1;
    while (phases < ceilf(64 * narrow))
        phases *= 2;
    kernel->taps = fixed ? (count + 3) / 4 * 4 : count;
    kernel->before = count / 2 - 1;
    kernel->phases = phases;
    kernel->offset = count & 1 ? 0.5 : 0;

    if (kernel->taps > SIZE_MAX / sizeof(Weight) / phases)
        return false;
    kernel->weights = malloc(kernel->taps * phases * sizeof(Weight));
    float *row = malloc(count * sizeof(*row));
    if (!kernel->weights || !row) {
        free(kernel->weights);
        free(row);
        return false;
    }
    for (unsigned phase = 0; phase < phases; ++phase) {
        float total = 0;
        for (size_t t = 0; t < count; ++t) {
            float x = fabsf((((float)t - ((float)count / 2 - 1)) - (float)phase / (float)phases) * narrow);
            float a = pi * x, b = a / radius;
            if (x == 0)
                row[t] = 1;
            else if (x >= radius)
                row[t] = 0;
            else // sin in double, so that the table does not depend on the C library's sinf
                row[t] = (float)sin(a) * (float)sin(b) / (a * b);
            total += row[t];
        }
        float normal = 1 / total;
        for (size_t t = 0; t < count; ++t)
            row[t] *= normal;
        Weight *out = kernel->weights + phase * kernel->taps;
        if (fixed)
            quantise(row, count, out, kernel->taps);
        else
            memcpy(out, row, count * sizeof(*row));
    }
    free(row);
    return true;
}

static inline void load_fixed(const uint8_t *pixel, PixelFormat format, int32_t value[4]) {
    if (format.type == SAMPLE_10) {
        uint32_t packed;
        memcpy(&packed, pixel, 4);
        for (unsigned c = 0; c < 3; ++c)
            value[c] = (packed >> (10 * c)) & 1023;
        return;
    }
    for (unsigned c = 0; c < format.channels; ++c) {
        if (format.type == SAMPLE_8)
            value[c] = pixel[c];
        else {
            uint16_t bits;
            memcpy(&bits, pixel + 2 * c, 2);
            value[c] = format.type == SAMPLE_16S ? (int16_t)bits : bits;
        }
    }
}

// Q14 sums, rounded to nearest and clamped to the type.
static inline void store_fixed(uint8_t *pixel, PixelFormat format, const int64_t sum[4]) {
    const int32_t low = format.type == SAMPLE_16S ? INT16_MIN : 0;
    const int32_t high = format.type == SAMPLE_8 ? UINT8_MAX : format.type == SAMPLE_10 ? 1023 :
                         format.type == SAMPLE_16S ? INT16_MAX : UINT16_MAX;
    uint32_t packed = 0;
    for (unsigned c = 0; c < format.channels; ++c) {
        int64_t rounded = (sum[c] + 8192) >> 14;
        int32_t value = rounded < low ? low : rounded > high ? high : (int32_t)rounded;
        if (format.type == SAMPLE_10)
            packed |= (uint32_t)value << (10 * c);
        else if (format.type == SAMPLE_8)
            pixel[c] = (uint8_t)value;
        else {
            uint16_t bits = (uint16_t)value;
            memcpy(pixel + 2 * c, &bits, 2);
        }
    }
    if (format.type == SAMPLE_10) // the two top bits come out clear
        memcpy(pixel, &packed, 4);
}

static inline void load_float(const uint8_t *pixel, PixelFormat format, float value[4]) {
    if (format.type == SAMPLE_F) {
        memcpy(value, pixel, format.bytes);
        return;
    }
    for (unsigned c = 0; c < format.channels; ++c) {
        uint16_t bits;
        memcpy(&bits, pixel + 2 * c, 2);
        value[c] = half_to_float(bits);
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// Half precision images are rounded to half after every pass, not only at the end.
static inline void store_float(uint8_t *pixel, PixelFormat format, const float value[4]) {
    if (format.type == SAMPLE_F) {
        memcpy(pixel, value, format.bytes);
        return;
    }
    for (unsigned c = 0; c < format.channels; ++c) {
        uint16_t bits = float_to_half(value[c]);
        memcpy(pixel + 2 * c, &bits, 2);
    }
}

// One pass: output j of every line is filtered around position[j], counted in 1/phases of a source pixel.
static void resample(const Kernel *kernel, PixelFormat format, Lines src, size_t length, Lines dst,
                     const int64_t *position, size_t count, size_t lines) {
    for (size_t j = 0; j < count; ++j) {
        int64_t phase = position[j] & (int64_t)(kernel->phases - 1);
        int64_t first = (position[j] - phase) / kernel->phases - (int64_t)kernel->before;
        const Weight *weights = kernel->weights + (size_t)phase * kernel->taps;
        for (size_t i = 0; i < lines; ++i) {
            const uint8_t *line = src.data + i * src.stride;
            int64_t fixedSum[4] = {0};
            float floatSum[4] = {0};
            for (size_t t = 0; t < kernel->taps; ++t) {
                int64_t index = first + (int64_t)t;
                index = index < 0 ? 0 : index >= (int64_t)length ? (int64_t)length - 1 : index;
                const uint8_t *pixel = line + (size_t)index * src.step;
                if (format.type >= SAMPLE_16F) {
                    float value[4];
                    load_float(pixel, format, value);
                    for (unsigned c = 0; c < format.channels; ++c)
                        floatSum[c] += weights[t].f * value[c];
                } else {
                    int32_t value[4];
                    load_fixed(pixel, format, value);
                    for (unsigned c = 0; c < format.channels; ++c)
                        fixedSum[c] += (int64_t)weights[t].q * value[c];
                }
            }
            uint8_t *out = dst.data + i * dst.stride + j * dst.step;
            if (format.type >= SAMPLE_16F)
                store_float(out, format, floatSum);
            else
                store_fixed(out, format, fixedSum);
        }
    }
}
