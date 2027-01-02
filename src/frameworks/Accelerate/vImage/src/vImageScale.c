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
// The filter functions of this file also serve the shears of vImageResampling.c.
// The affine warps at the end of this file are built from the same passes; their tests: tests/src/vimage_affine.c.
//
// Integer and half results equal macOS's on the cases the test pins. Elsewhere they can differ by a unit or two,
// float results in their last bits, as the float weights do (G-XM70: integer formats from 131x67 to 90x46 without
// kvImageHighQualityResampling and from 97x61 to 41x89 with it; half formats at many sizes).
// Not copied: across 1 and 2 channel float and half images a NaN or an infinity reaches more outputs in macOS, as if
// it read one more tap, of weight 0; in place at the same size its CbCr16F and ARGB16F results differ.

#include <Accelerate/vImage.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vImageFilter.h"
#include "vImageInternal.h"

// A fused multiply-add would change both the positions and the float results.
#pragma STDC FP_CONTRACT OFF

static int32_t to_int32(float value) {
    if (!(value > -2147483648.0f))
        return value == value ? INT32_MIN : 0; // a NaN: our choice, not observed
    return value < 2147483648.0f ? (int32_t)value : INT32_MAX;
}

static int32_t to_int16(int64_t value) {
    return value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : (int32_t)value;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// How the float weights of one phase become Q14 integers. The count of taps is rounded up to a multiple of 4, and
// the added taps, of weight 0, take part and are applied like the others (seen in shear results, G-XM73 and G-XM74;
// no scale result shows them). The products are truncated after adding a bias, searched so that the sum comes within
// 1 of 16384; the largest weight then takes the difference. The limits of the types only matter for a caller's own
// weights far above 1: each product saturates at 32 bits, their sum wraps, and the weights are kept in 16 bits.
void quantise(const float *weights, size_t count, Weight *out, size_t taps) {
    float bias = 0.5f, step = 0.25f;
    int32_t excess;
    for (int attempt = 0;; ++attempt) {
        uint32_t sum = 0;
        for (size_t t = 0; t < taps; ++t) {
            out[t].q = to_int32((t < count ? weights[t] * 16384.0f : 0.0f) + bias);
            sum += (uint32_t)out[t].q;
        }
        excess = (int32_t)(sum - 16384);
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
    for (size_t t = 0; t < taps; ++t)
        out[t].q = to_int16(out[t].q);
    for (size_t t = 1; t < taps; ++t)
        if (labs(out[t].q) > labs(out[largest].q))
            largest = t;
    out[largest].q = to_int16((int64_t)out[largest].q - excess);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// The default filter sampled at a scale: its count of taps (rounded in double) and phases, and float arithmetic
// for the weights, which are normalised to a sum of 1. Apple's float weights still differ from these in their last
// bits.
bool layout_kernel(Kernel *kernel, float scale, float radius, bool fixed) {
    const float narrow = fminf(scale, 1);
    const double width = floor(2.0 * radius / (double)narrow + 0.5);
    // Our limit, to bound the table: a reduction of about 1 to 3 million. Well before it, from about 10000 to 1, the
    // Q14 weights of the integer formats degenerate; macOS has not been observed there.
    if (!(width >= 1 && width <= 1 << 24))
        return false;
    const size_t count = (size_t)width;
    unsigned phases = 1;
    while (phases < ceilf(64 * narrow))
        phases *= 2;
    kernel->count = count;
    kernel->taps = fixed ? (count + 3) / 4 * 4 : count;
    kernel->before = (ptrdiff_t)(count / 2) - 1;
    kernel->phases = phases;
    kernel->offset = count & 1 ? 0.5 : 0;
    return kernel->taps <= SIZE_MAX / sizeof(Weight) / phases;
}

void kernel_positions(const Kernel *kernel, float scale, unsigned phase, float *x) {
    const float narrow = fminf(scale, 1);
    for (size_t t = 0; t < kernel->count; ++t)
        x[t] = (((float)t - ((float)kernel->count / 2 - 1)) - (float)phase / (float)kernel->phases) * narrow;
}

void default_weights(const float *positions, float *weights, size_t count, float radius) {
    const float pi = (float)M_PI;
    float total = 0;
    for (size_t t = 0; t < count; ++t) {
        float x = fabsf(positions[t]);
        float a = pi * x, b = a / radius;
        if (x == 0)
            weights[t] = 1;
        else if (x >= radius)
            weights[t] = 0;
        else // sin in double, so that the table does not depend on the C library's sinf
            weights[t] = (float)sin(a) * (float)sin(b) / (a * b);
        total += weights[t];
    }
    float normal = 1 / total;
    for (size_t t = 0; t < count; ++t)
        weights[t] *= normal;
}

static bool build_kernel(Kernel *kernel, float scale, bool highQuality, bool fixed) {
    const float radius = highQuality ? 5 : 3;
    if (!layout_kernel(kernel, scale, radius, fixed))
        return false;
    kernel->weights = malloc(kernel->taps * kernel->phases * sizeof(Weight));
    float *row = malloc(kernel->count * sizeof(*row));
    if (!kernel->weights || !row) {
        free(kernel->weights);
        free(row);
        kernel->weights = NULL;
        return false;
    }
    for (unsigned phase = 0; phase < kernel->phases; ++phase) {
        Weight *out = kernel->weights + phase * kernel->taps;
        kernel_positions(kernel, scale, phase, row);
        default_weights(row, row, kernel->count, radius);
        if (fixed)
            quantise(row, kernel->count, out, kernel->taps);
        else
            memcpy(out, row, kernel->count * sizeof(*row));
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

// One pass: output j of every line is filtered around position[j], counted in 1/phases of a source pixel. Beyond
// the ends of a line the filter reads the pixel `outside`, or repeats the end pixel if that is NULL.
void resample(const Kernel *kernel, PixelFormat format, Lines src, size_t length, Lines dst,
              const int64_t *position, size_t count, size_t lines, const uint8_t *outside) {
    for (size_t j = 0; j < count; ++j) {
        int64_t phase = position[j] & (int64_t)(kernel->phases - 1);
        int64_t first = (position[j] - phase) / kernel->phases - (int64_t)kernel->before;
        const Weight *weights = kernel->weights + (size_t)phase * kernel->taps;
        for (size_t i = 0; i < lines; ++i) {
            const uint8_t *line = src.data + (ptrdiff_t)i * src.stride;
            uint8_t *out = dst.data + (ptrdiff_t)i * dst.stride + (ptrdiff_t)j * dst.step;
            if (first >= (int64_t)length || first + (int64_t)kernel->count <= 0) {
                const size_t edge = first < 0 ? 0 : length - 1;
                memcpy(out, outside ? outside : line + (ptrdiff_t)edge * src.step, format.bytes);
                if (format.type == SAMPLE_10)
                    out[3] &= 0x3f; // as in store_fixed
                continue;
            }
            int64_t fixedSum[4] = {0};
            float floatSum[4] = {0};
            for (size_t t = 0; t < kernel->taps; ++t) {
                int64_t index = first + (int64_t)t;
                const uint8_t *pixel = outside;
                if (!outside || (index >= 0 && index < (int64_t)length)) {
                    index = index < 0 ? 0 : index >= (int64_t)length ? (int64_t)length - 1 : index;
                    pixel = line + (ptrdiff_t)index * src.step;
                }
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
            if (format.type >= SAMPLE_16F)
                store_float(out, format, floatSum);
            else
                store_fixed(out, format, fixedSum);
        }
    }
}

// count positions, in 1/phases of a source pixel, from the 32.32 fixed point number start + first * step on. half
// is what is added before the fraction of a phase is dropped.
void step_positions(const Kernel *kernel, int64_t start, double inverse, int64_t half, int64_t first,
                    size_t count, int64_t *position) {
    const int64_t step = (int64_t)floor(inverse * 4294967296.0);
    for (size_t j = 0; j < count; ++j) {
        int64_t x = start + (first + (int64_t)j) * step;
        // (x * phases + half) >> 32, in two parts so that it cannot overflow
        position[j] = (x >> 32) * kernel->phases + (((x & 0xffffffff) * kernel->phases + half) >> 32);
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70, G-XM73 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// The source position of each output, in 1/phases of a source pixel, stepped in 32.32 fixed point. Across, it is
// rounded to the nearest phase. Down, it is truncated, and the start is taken from the bottom of the image with the
// translation computed in float, which decides the phase taken where a position falls exactly between two.
static void scale_positions(const Kernel *kernel, float scale, size_t source, size_t count, bool vertical,
                            int64_t *position) {
    const double one = 4294967296.0, inverse = 1.0 / (double)scale;
    double start;
    if (vertical) {
        float translation = (float)(((double)source - (double)count) * ((double)count / (double)source));
        start = ceil(((0.5 - (double)count + (double)translation) * inverse + (double)count - 0.5 - kernel->offset) * one);
    } else
        start = floor((0.5 * inverse - 0.5 - kernel->offset) * one);
    step_positions(kernel, (int64_t)start, inverse, vertical ? 0 : INT64_C(1) << 31, 0, count, position);
}

// An axis that keeps its size is not filtered. XRGB2101010W still loses its two top bits.
static void copy_lines(PixelFormat format, Lines src, Lines dst, size_t count, size_t lines) {
    for (size_t i = 0; i < lines; ++i)
        for (size_t j = 0; j < count; ++j) {
            uint8_t *out = dst.data + i * dst.stride + j * dst.step;
            memcpy(out, src.data + i * src.stride + j * src.step, format.bytes);
            if (format.type == SAMPLE_10)
                out[3] &= 0x3f; // little endian
        }
}

// Resamples `lines` rows or columns from `length` pixels to `count`.
static vImage_Error scale_axis(PixelFormat format, Lines src, size_t length, Lines dst, size_t count, size_t lines,
                               bool vertical, bool highQuality, bool filterAlways) {
    if (count == length && !filterAlways) {
        copy_lines(format, src, dst, count, lines);
        return kvImageNoError;
    }
    const float scale = (float)count / (float)length;
    Kernel kernel;
    if (count > SIZE_MAX / sizeof(int64_t) || !build_kernel(&kernel, scale, highQuality, format.type < SAMPLE_16F))
        return kvImageMemoryAllocationError;
    int64_t *position = malloc(count * sizeof(*position));
    if (position) {
        scale_positions(&kernel, scale, length, count, vertical, position);
        resample(&kernel, format, src, length, dst, position, count, lines, NULL);
    }
    free(kernel.weights);
    free(position);
    return position ? kvImageNoError : kvImageMemoryAllocationError;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70 and G-XM74). Tests of this file: tests/src/vimage_scale.c.
// kvImageGetTempBufferSize answers a size above 0, also without data. Then, in this order: an empty destination is
// no error, an empty source is a size mismatch, then missing source data, then (half precision only, and only if the
// size changes) a flag outside HALF_FLAGS, then missing destination data. The other formats refuse no flag, and
// rowBytes is not checked. An axis that keeps its size is not filtered (seen with both sizes kept, and
// with one kept of length 1), except in place with both kept. 8-bit images are scaled down the columns first; the
// others along the rows first if the image between the two passes is then the smaller one.
static vImage_Error scale_image(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags,
                                PixelFormat format) {
    // Apple crashes on NULL buffers, and on NULL data if the size is unchanged.
    if (!src || !dest)
        return kvImageNullPointerArgument;
    // Not observed, our choice: the query comes before the checks of empty images and flags. The size is ours too:
    // the caller's temp buffer is not used.
    if (flags & kvImageGetTempBufferSize)
        return 1;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (!src->width || !src->height)
        return kvImageBufferSizeMismatch;
    if (!src->data)
        return kvImageNullPointerArgument;
    const bool sameSize = src->width == dest->width && src->height == dest->height;
    if (format.type == SAMPLE_16F && !sameSize && (flags & ~(vImage_Flags)HALF_FLAGS))
        return kvImageUnknownFlagsBit;
    if (!dest->data)
        return kvImageNullPointerArgument;
    if (src->width > MAX_SIDE || src->height > MAX_SIDE || dest->width > MAX_SIDE || dest->height > MAX_SIDE)
        return kvImageInvalidParameter;

    const bool highQuality = flags & kvImageHighQualityResampling;
    const bool inPlace = sameSize && src->data == dest->data; // macOS changes the data then
    const bool rowsFirst = format.type != SAMPLE_8 &&
        (uint64_t)dest->width * src->height < (uint64_t)src->width * dest->height;
    const size_t width = rowsFirst ? dest->width : src->width, height = rowsFirst ? src->height : dest->height;
    if (width > SIZE_MAX / format.bytes / height)
        return kvImageMemoryAllocationError;
    // The first pass reads all of the source before the second writes, so the two buffers may overlap.
    const size_t rowBytes = width * format.bytes;
    uint8_t *between = malloc(rowBytes * height);
    if (!between)
        return kvImageMemoryAllocationError;

    vImage_Error error = scale_axis(format,
        image_lines(src->data, src->rowBytes, format.bytes, !rowsFirst), rowsFirst ? src->width : src->height,
        image_lines(between, rowBytes, format.bytes, !rowsFirst), rowsFirst ? dest->width : dest->height,
        rowsFirst ? height : width, !rowsFirst, highQuality, inPlace);
    if (!error)
        error = scale_axis(format,
            image_lines(between, rowBytes, format.bytes, rowsFirst), rowsFirst ? height : width,
            image_lines(dest->data, dest->rowBytes, format.bytes, rowsFirst), rowsFirst ? dest->height : dest->width,
            rowsFirst ? width : height, rowsFirst, highQuality, inPlace);
    free(between);
    return error;
}

#define SCALE(name, type, channels, bytes) \
    vImage_Error vImageScale_##name(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
                                    vImage_Flags flags) { \
        (void)tempBuffer; \
        return scale_image(src, dest, flags, (PixelFormat){ type, channels, bytes }); \
    }

SCALE(PlanarF, SAMPLE_F, 1, 4)
SCALE(ARGBFFFF, SAMPLE_F, 4, 16)
SCALE(Planar16F, SAMPLE_16F, 1, 2)
SCALE(CbCr16F, SAMPLE_16F, 2, 4)
SCALE(ARGB16F, SAMPLE_16F, 4, 8)
SCALE(Planar16U, SAMPLE_16U, 1, 2)
SCALE(CbCr16U, SAMPLE_16U, 2, 4)
SCALE(ARGB16U, SAMPLE_16U, 4, 8)
SCALE(Planar16S, SAMPLE_16S, 1, 2)
SCALE(ARGB16S, SAMPLE_16S, 4, 8)
SCALE(Planar8, SAMPLE_8, 1, 1)
SCALE(ARGB8888, SAMPLE_8, 4, 4)
SCALE(CbCr8, SAMPLE_8, 2, 2)
SCALE(XRGB2101010W, SAMPLE_10, 3, 4)

// The affine warps: (x', y') = (a x + c y + tx, b x + d y + ty), pixel centres, y counted from the bottom row.

// The phase index of a position given in source pixels. Far outside the source every position reads the same
// pixels, so it is capped there; a NaN is capped too and never converted.
static int64_t phase_at(const Kernel *kernel, double position, double round) {
    const double far = 4294967296.0;
    const double capped = fmin(fmax(position - kernel->offset, -far), far);
    return (int64_t)floor(capped * kernel->phases + round);
}

static void fill_row(uint8_t *row, const void *pixel, size_t width, size_t bytes) {
    for (size_t x = 0; x < width; ++x)
        memcpy(row + x * bytes, pixel, bytes);
}

static vImage_Error fill_image(const vImage_Buffer *dest, const void *pixel, size_t bytes) {
    for (size_t y = 0; y < dest->height; ++y)
        fill_row((uint8_t *)dest->data + y * dest->rowBytes, pixel, dest->width, bytes);
    return kvImageNoError;
}

// resample() without a filter: output j of every line is a copy of the pixel at position[j], which is a whole number
// of pixels in 1/phases.
static void copy_resampled(PixelFormat format, unsigned phases, Lines src, size_t length, Lines dst,
                           const int64_t *position, size_t count, size_t lines, const uint8_t *outside) {
    for (size_t j = 0; j < count; ++j) {
        const int64_t index = position[j] / (int64_t)phases;
        const bool beyond = outside && (index < 0 || index >= (int64_t)length);
        const int64_t nearest = index < 0 ? 0 : index >= (int64_t)length ? (int64_t)length - 1 : index;
        for (size_t i = 0; i < lines; ++i)
            memcpy(dst.data + (ptrdiff_t)i * dst.stride + (ptrdiff_t)j * dst.step,
                   beyond ? outside : src.data + (ptrdiff_t)i * src.stride + (ptrdiff_t)nearest * src.step,
                   format.bytes);
    }
}

// The source as the warp reads it: the bottom left pixel and the way to the pixel on its right and above it.
typedef struct {
    uint8_t *origin;
    ptrdiff_t dx, dy;
    size_t width, height;
} Source;

typedef struct {
    double a, cp;           // the horizontal pass: x' = a u + cp y1 + tx
    double bp, sy;          // the vertical scale, then y' = y1 + bp x' + typ, mirrored if sy < 0
    double tx, typ;
} Passes;

// QUIRK: macOS behaviour that the public vImage documentation does not give, described in the comment below.
// Evidence: black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest,
// arm64 only (guest probes G-XM70 and G-XM73 to G-XM76). Tests of this file: tests/src/vimage_affine.c.
// The warp is three passes of the Scale filter: a vertical scale by |sy| that is never translated, a horizontal
// scale by |a| with the shear cp and the translation, and a vertical pass of scale 1 with the shear bp, the
// translation typ and the flip. The third is left out if it has nothing to do and |sy| is 1. At another |sy| it runs
// all the same, which shows in how far a NaN or an infinity spreads (seen at .5) and in last bits of float results.
// The first pass places its positions as Scale does for an image of its own height, translated in double. Its result
// reaches half its taps (in scaled pixels) beyond the scaled source; with kvImageEdgeExtend the second pass's
// outermost rows are repeated beyond that, or, if sy is 1, beyond the source's own rows. The second pass rounds to
// the nearest phase, the third truncates, except for the sheared columns of ARGB8888.
// The second pass filters the lines in the order they lie in memory: rows from the left, columns, which are its lines
// once the axes are exchanged, from the top. A filter with a tap more on one side shows it at phase 0.
// Two passes copy instead of filtering, which shows where a NaN or an infinity goes: the first at a scale of 1, and
// the second at a scale of 1 without shear, by whole pixels, between equal widths. The widths are inferred: copying
// between different ones too leaves fewer float results of G-XM70 and G-XM74 equal to macOS's in every bit.
// Only the rows the destination needs are computed, at most those of the scaled source and its reach. Their number
// grows with the matrix (|b / a| can exceed 1 after the exchange), not only with the two images; above 2^30 the
// matrix is refused.
static vImage_Error warp_passes(const Source *source, const vImage_Buffer *dest, const Passes *m,
                                const uint8_t *background, bool edge, bool highQuality, PixelFormat format) {
    const bool fixed = format.type < SAMPLE_16F, flipped = m->sy < 0;
    const double scaleY = fabs(m->sy);
    const bool third = flipped || m->bp != 0 || m->typ != 0 || scaleY != 1;
    const uint8_t *outside = edge ? NULL : background;
    const float upright = (float)scaleY, across = (float)fabs(m->a);
    Kernel first = {0}, second = {0}, last = {0};
    uint8_t *between = NULL, *turned = NULL;
    int64_t *position = NULL;
    vImage_Error error = kvImageMemoryAllocationError;
    if (!build_kernel(&first, upright, highQuality, fixed) ||
        !build_kernel(&second, across, highQuality, fixed) ||
        !build_kernel(&last, 1, highQuality, fixed))
        goto done;

    // Rows of the scaled source: the first pass covers [-reach, top), row 0 sitting on the bottom of the source.
    const double reach = ceil((double)(first.before + 1 + (first.offset != 0)) * scaleY);
    const double top = ceil((double)((float)source->height * upright)) + reach;
    if (!(top + reach <= (double)MAX_SIDE)) {
        error = kvImageInvalidParameter;
        goto done;
    }
    const double sign = flipped ? -1 : 1;
    const double corner = sign * (0.5 - m->bp * 0.5 - m->typ);
    const double alongX = sign * -m->bp * (double)(dest->width - 1), alongY = sign * (double)(dest->height - 1);
    const double margin = (double)last.taps;
    const double lowest = floor(corner + fmin(alongX, 0) + fmin(alongY, 0)) - margin;
    const double highest = floor(corner + fmax(alongX, 0) + fmax(alongY, 0)) + margin;
    // The rows that are there; with kvImageEdgeExtend and sy 1 only the source's own.
    const bool own = edge && m->sy == 1;
    const double bottom = own ? 0 : -reach, ceiling = own ? (double)source->height : top;
    const int64_t low = (int64_t)fmin(fmax(lowest, bottom), ceiling - 1);
    const int64_t high = (int64_t)fmin(fmax(highest, bottom), ceiling - 1);
    const size_t rows = (size_t)(high - low) + 1;

    const size_t widest = source->width > dest->width ? source->width : dest->width;
    size_t positions = dest->width > dest->height ? dest->width : dest->height;
    if (rows > positions)
        positions = rows;
    if (widest > SIZE_MAX / format.bytes / rows || positions > SIZE_MAX / sizeof(*position))
        goto done;
    const size_t betweenBytes = source->width * format.bytes, turnedBytes = dest->width * format.bytes;
    between = malloc(betweenBytes * rows);
    position = malloc(positions * sizeof(*position));
    if (third)
        turned = malloc(turnedBytes * rows);
    if (!between || !position || (third && !turned))
        goto done;

    // 1: down the columns, into rows high (at the top) to low. All of the source is read here.
    const double inverse = 1.0 / (double)upright, height = (double)source->height;
    const double translation = (height - (top + reach)) * scaleY + reach;
    const double start = (0.5 - (top + reach) + translation) * inverse + (top + reach) - 0.5 - first.offset;
    step_positions(&first, (int64_t)ceil(start * 4294967296.0), inverse, 0, (int64_t)top - 1 - high, rows, position);
    const Lines columns = { source->origin + (ptrdiff_t)(source->height - 1) * source->dy, -source->dy, source->dx };
    const Lines scaled = { between, (ptrdiff_t)betweenBytes, (ptrdiff_t)format.bytes };
    if (scaleY == 1)
        copy_resampled(format, first.phases, columns, source->height, scaled, position, rows, source->width, outside);
    else
        resample(&first, format, columns, source->height, scaled, position, rows, source->width, outside);

    // 2: along the rows, into the destination or, before a third pass, into another image of rows high to low.
    const double a = copysign((double)across, m->a);
    const bool backwards = source->dx < 0;
    const size_t count = third ? rows : dest->height;
    for (size_t r = 0; r < count; ++r) {
        int64_t row = third ? high - (int64_t)r : (int64_t)(dest->height - 1 - r);
        uint8_t *out = third ? turned + r * turnedBytes : (uint8_t *)dest->data + r * dest->rowBytes;
        if (row < low || row > high) {
            if (!edge) {
                fill_row(out, background, dest->width, format.bytes);
                continue;
            }
            row = row < low ? low : high;
        }
        const double y1 = sign * ((double)row + 0.5);
        bool copied = fabs(m->a) == 1 && m->cp == 0 && source->width == dest->width;
        for (size_t x = 0; x < dest->width; ++x) {
            double u = ((double)x + 0.5 - m->cp * y1 - m->tx) / a - 0.5;
            if (backwards)
                u = (double)(source->width - 1) - u;
            position[x] = phase_at(&second, u, 0.5);
            copied = copied && !(position[x] & (int64_t)(second.phases - 1));
        }
        uint8_t *line = between + (size_t)(high - row) * betweenBytes;
        Lines from = { line, (ptrdiff_t)format.bytes, 0 };
        if (backwards) {
            from.data += (source->width - 1) * format.bytes;
            from.step = -from.step;
        }
        const Lines to = { out, (ptrdiff_t)format.bytes, 0 };
        if (copied)
            copy_resampled(format, second.phases, from, source->width, to, position, dest->width, 1, outside);
        else
            resample(&second, format, from, source->width, to, position, dest->width, 1, outside);
    }

    // 3: down the columns again.
    if (third) {
        const double round = format.type == SAMPLE_8 && format.channels == 4 && m->bp != 0 ? 0.5 : 0;
        for (size_t x = 0; x < dest->width; ++x) {
            for (size_t r = 0; r < dest->height; ++r) {
                const double y = (double)(dest->height - 1 - r) + 0.5;
                const double v = sign * (y - m->bp * ((double)x + 0.5) - m->typ);
                position[r] = phase_at(&last, (double)high + 0.5 - v, round);
            }
            const Lines from = { turned + x * format.bytes, (ptrdiff_t)turnedBytes, 0 };
            const Lines to = { (uint8_t *)dest->data + x * format.bytes, (ptrdiff_t)dest->rowBytes, 0 };
            resample(&last, format, from, rows, to, position, dest->height, 1, outside);
        }
    }
    error = kvImageNoError;
done:
    free(first.weights);
    free(second.weights);
    free(last.weights);
    free(between);
    free(turned);
    free(position);
    return error;
}

// QUIRK: macOS behaviour that the public vImage documentation does not give, described in the comment below.
// Evidence: black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest,
// arm64 only (guest probes G-XM70 and G-XM74). Tests of this file: tests/src/vimage_affine.c.
// kvImageGetTempBufferSize answers a size above 0. An empty destination is no error. Missing data is reported before
// a flag the half precision functions refuse (the same flags as in Scale), and that before an empty source. Without
// kvImageEdgeExtend the background colour surrounds the source; an empty source or a matrix without an inverse then
// gives a destination of that colour. With it, they are a size mismatch and an invalid parameter. A NaN in the
// matrix is an invalid parameter. If |b| > |a|, the warp reads the source with its axes exchanged. rowBytes is not
// checked.
static vImage_Error warp_image(const vImage_Buffer *src, const vImage_Buffer *dest, const double *matrix,
                               const void *background, vImage_Flags flags, PixelFormat format) {
    // Apple crashes on NULL buffers and on a NULL float matrix.
    if (!src || !dest || !matrix)
        return kvImageNullPointerArgument;
    // Not observed, our choice, as in Scale: the query comes first and the caller's temp buffer is not used.
    if (flags & kvImageGetTempBufferSize)
        return 1;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    if (format.type == SAMPLE_16F && (flags & ~(vImage_Flags)HALF_FLAGS))
        return kvImageUnknownFlagsBit;
    const bool edge = flags & kvImageEdgeExtend;
    if (!edge && !background) // Not observed, our choice.
        return kvImageNullPointerArgument;
    // Not observed, our choice: infinities in a, b, c or d are refused like NaN.
    for (unsigned i = 0; i < 6; ++i)
        if (isnan(matrix[i]) || (i < 4 && isinf(matrix[i])))
            return kvImageInvalidParameter;
    if (!src->width || !src->height)
        return edge ? kvImageBufferSizeMismatch : fill_image(dest, background, format.bytes);
    // Our limit, as in Scale.
    if (src->width > MAX_SIDE || src->height > MAX_SIDE || dest->width > MAX_SIDE || dest->height > MAX_SIDE)
        return kvImageInvalidParameter;

    Source source = { (uint8_t *)src->data + (src->height - 1) * src->rowBytes, (ptrdiff_t)format.bytes,
                      -(ptrdiff_t)src->rowBytes, src->width, src->height };
    double a = matrix[0], b = matrix[1], c = matrix[2], d = matrix[3];
    if (fabs(b) > fabs(a)) {
        a = matrix[2], b = matrix[3], c = matrix[0], d = matrix[1];
        const Source exchanged = { source.origin, source.dy, source.dx, source.height, source.width };
        source = exchanged;
    }
    Passes passes;
    passes.a = a;
    passes.bp = a != 0 ? b / a : 0;
    passes.sy = d - passes.bp * c;
    // Not observed, our choice: a matrix within float rounding of having no inverse is taken to have none, so that
    // one like {.1, .3, .3, .9} is not warped by its rounding error.
    if (a == 0 || fabs(passes.sy) <= FLT_EPSILON * fabs(d))
        return edge ? kvImageInvalidParameter : fill_image(dest, background, format.bytes);
    // Our limits: the passes need scales above 0 as floats, and the first one positions that fit in 32.32.
    if (!(fabs(passes.sy) <= (double)MAX_SIDE && fabs(a) <= FLT_MAX && (float)passes.sy != 0 && (float)a != 0))
        return kvImageInvalidParameter;
    passes.cp = c / (double)(float)passes.sy;
    // An infinite translation is taken as a huge one. With kvImageEdgeExtend macOS gives another picture for it.
    passes.tx = fmin(fmax(matrix[4], -1e30), 1e30);
    passes.typ = fmin(fmax(matrix[5], -1e30), 1e30) - passes.bp * passes.tx;
    return warp_passes(&source, dest, &passes, background, edge, flags & kvImageHighQualityResampling, format);
}

// One entry. family is empty, D or CG; back is the colour as the caller passes it and pixel its address.
#define WARP(family, Transform, name, Back, pixel, type, channels, bytes) \
    vImage_Error vImageAffineWarp##family##_##name(const vImage_Buffer *src, const vImage_Buffer *dest, \
            void *tempBuffer, const Transform *transform, Back back, vImage_Flags flags) { \
        (void)tempBuffer; \
        double matrix[6]; \
        if (transform) { \
            matrix[0] = transform->a, matrix[1] = transform->b, matrix[2] = transform->c; \
            matrix[3] = transform->d, matrix[4] = transform->tx, matrix[5] = transform->ty; \
        } \
        return warp_image(src, dest, transform ? matrix : NULL, pixel, flags, \
                          (PixelFormat){ type, channels, bytes }); \
    }

#define WARPS(name, Back, pixel, type, channels, bytes) \
    WARP(, vImage_AffineTransform, name, Back, pixel, type, channels, bytes)

WARPS(PlanarF, Pixel_F, &back, SAMPLE_F, 1, 4)
WARPS(ARGBFFFF, const Pixel_FFFF, back, SAMPLE_F, 4, 16)
WARPS(Planar8, Pixel_8, &back, SAMPLE_8, 1, 1)
WARPS(ARGB8888, const Pixel_8888, back, SAMPLE_8, 4, 4)
WARPS(ARGB16U, const Pixel_ARGB_16U, back, SAMPLE_16U, 4, 8)
WARPS(ARGB16S, const Pixel_ARGB_16S, back, SAMPLE_16S, 4, 8)
WARPS(Planar16F, Pixel_16F, &back, SAMPLE_16F, 1, 2)
WARPS(CbCr16F, const Pixel_16F16F, back, SAMPLE_16F, 2, 4)
WARPS(ARGB16F, const Pixel_ARGB_16F, back, SAMPLE_16F, 4, 8)

// The double and CGAffineTransform forms differ only in the type of the matrix. The documentation lists no CG form
// for the half precision formats.
#undef WARPS
#define WARPS(name, Back, pixel, type, channels, bytes) \
    WARP(D, vImage_AffineTransform_Double, name, Back, pixel, type, channels, bytes) \
    WARP(CG, vImage_CGAffineTransform, name, Back, pixel, type, channels, bytes)

WARPS(PlanarF, Pixel_F, &back, SAMPLE_F, 1, 4)
WARPS(ARGBFFFF, const Pixel_FFFF, back, SAMPLE_F, 4, 16)
WARPS(Planar8, Pixel_8, &back, SAMPLE_8, 1, 1)
WARPS(ARGB8888, const Pixel_8888, back, SAMPLE_8, 4, 4)
WARPS(ARGB16U, const Pixel_ARGB_16U, back, SAMPLE_16U, 4, 8)
WARPS(ARGB16S, const Pixel_ARGB_16S, back, SAMPLE_16S, 4, 8)

#define WARPD_HALF(name, Back, pixel, channels, bytes) \
    WARP(D, vImage_AffineTransform_Double, name, Back, pixel, SAMPLE_16F, channels, bytes)

WARPD_HALF(Planar16F, Pixel_16F, &back, 1, 2)
WARPD_HALF(CbCr16F, const Pixel_16F16F, back, 2, 4)
WARPD_HALF(ARGB16F, const Pixel_ARGB_16F, back, 4, 8)
