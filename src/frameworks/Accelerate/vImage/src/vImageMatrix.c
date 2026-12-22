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
// Matrix multiplication (the SDK's vImage Transform.h). Arithmetic and errors follow guest probe G-XM55 (Apple's
// library called in a Darling guest, arm64 only).
//
// Results are Apple's except as listed below. As in Apple's library, the end of a row is computed differently from
// the rest: Planar8 divides exactly after the last multiple of 16 (the probe allows any power of two from 8 to 64),
// ARGB8888 divides the last pixel of an odd row exactly (and writes 0 there for a divisor of 0 or below), and
// ARGBFFFF adds the last width % 4 pixels in another order. Elsewhere a divisor of 0 (which stands for 1) or 1 goes
// through the reciprocal estimate, which gives one less than the exact quotient for many sums.
//
// Not copied from Apple's library:
// - Planar16S writes zeros for a negative divisor, and ignores pre_bias[1] when there are exactly 2 source planes;
// - Planar16S and PlanarF form the bias from matrix[i * src_planes + d] instead of matrix[i * dest_planes + d];
// - for a divisor of 0 Planar8 appears to divide the end of a row by 0, so that any positive sum gives 255; here 0
//   stands for 1 there too;
// - PlanarF writes nothing for 5 source and 5 destination planes; here it computes them;
// - for destinations of different sizes together with NULL srcs, Planar16S and PlanarF return
//   kvImageBufferSizeMismatch; here kvImageNullPointerArgument;
// - when the second destination is too large, Planar8 writes the first plane before failing; here nothing is
//   written;
// - NULL arguments that crash give kvImageNullPointerArgument.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

typedef enum { PLANAR_16S, PLANAR_8, PLANAR_F, ARGB_8888, ARGB_FFFF, TO_PLANAR_8, TO_PLANAR_F } Form;

// One channel of an image: a whole plane, or one of the four interleaved channels.
typedef struct {
    uint8_t *data;
    size_t rowBytes, step;
    vImagePixelCount width, height;
} Plane;

typedef struct {
    Form form;
    uint32_t sources, destinations;
    const int16_t *matrix, *preBias;
    const int32_t *postBias; // NULL: half the divisor, except in TO_PLANAR_8
    int32_t divisor;
    float reciprocal;
    const float *matrixF, *preBiasF, *postBiasF;
} Multiply;

// Arm's FRECPE for a nonzero integer value, from the pseudocode of the architecture reference manual, then one
// FRECPS step.
static float reciprocal_of(int32_t divisor) {
    float value = (float)divisor;
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    uint32_t scaled = (256 | ((bits >> 15) & 0xff)) * 2 + 1;
    uint32_t estimate = ((1u << 19) / scaled + 1) / 2;
    bits = (bits & 0x80000000u) | (253 - ((bits >> 23) & 0xff)) << 23 | (estimate & 0xff) << 15;
    float result;
    memcpy(&result, &bits, sizeof(result));
    return result * fmaf(-value, result, 2.0f);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM55). Tests of this file: tests/src/vimage_convolve_matrix.c.
// The pixels after the last full vector of a row. Apple's library computes them differently.
static bool at_row_end(Form form, vImagePixelCount x, vImagePixelCount width) {
    vImagePixelCount step = form == PLANAR_8 ? 16 : form == ARGB_FFFF ? 4 : form == ARGB_8888 ? 2 : 1;
    return x >= width - width % step;
}

static int32_t integer_element(const Multiply *m, const int32_t *in, uint32_t destination, bool rowEnd) {
    bool single = m->form == TO_PLANAR_8;
    uint32_t sum = 0; // wraps, as Apple's does
    for (uint32_t i = 0; i < m->sources; i++) {
        int32_t sample = in[i] + (m->preBias ? m->preBias[i] : 0);
        int32_t k = m->matrix[single ? i : (size_t)i * m->destinations + destination];
        sum += (uint32_t)sample * (uint32_t)k;
    }
    if (rowEnd && m->form == ARGB_8888 && m->divisor <= 0)
        return 0;
    int32_t divisor = m->divisor ? m->divisor : 1;
    sum += (uint32_t)(m->postBias ? m->postBias[destination] : single ? 0 : divisor / 2);

    int32_t total = (int32_t)sum;
    bool powerOfTwo = divisor >= 2 && !(divisor & (divisor - 1));
    int64_t value;
    if (m->form == PLANAR_16S) {
        value = (int64_t)total / divisor;
        if (powerOfTwo && total % divisor < 0)
            value--;
        return value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : (int32_t)value;
    }
    if (single || powerOfTwo || rowEnd)
        value = (int64_t)total / divisor;
    else
        value = (int64_t)((float)total * m->reciprocal);
    return value < 0 ? 0 : value > 255 ? 255 : (int32_t)value;
}

// The products of values and column added up, the second one first, then one fused multiply-add for each other one.
static float second_first(const float *values, const float *column, size_t stride, uint32_t count) {
    float sum = values[1] * column[stride];
    sum = fmaf(values[0], column[0], sum);
    for (uint32_t i = 2; i < count; i++)
        sum = fmaf(values[i], column[i * stride], sum);
    return sum;
}

static float float_element(const Multiply *m, const float *in, uint32_t destination, bool rowEnd) {
    const float *column = m->matrixF + (m->form == TO_PLANAR_F ? 0 : destination);
    size_t stride = m->form == TO_PLANAR_F ? 1 : m->destinations;
    float post = m->postBiasF ? m->postBiasF[destination] : 0;

    if (m->form == ARGB_FFFF) {
        float bias = m->preBiasF ? second_first(m->preBiasF, column, stride, 4) + post : post;
        if (rowEnd)
            return second_first(in, column, stride, 4) + bias;
        float sum = bias;
        for (uint32_t i = 0; i < 4; i++)
            sum = fmaf(in[i], column[i * stride], sum);
        return sum;
    }

    float bias = m->form == TO_PLANAR_F ? 0 : post;
    if (m->preBiasF) {
        for (uint32_t i = 0; i < m->sources; i++)
            bias = fmaf(m->preBiasF[i], column[i * stride], bias);
    }
    if (m->form == TO_PLANAR_F) {
        bias += post;
        float first = in[0] * column[0] + in[1] * column[1];
        float second = in[2] * column[2] + in[3] * column[3];
        return first + second + bias;
    }
    if (m->sources == 1)
        return fmaf(in[0], column[0], bias);
    return second_first(in, column, stride, m->sources) + bias;
}

// planes holds the sources, then the destinations. Every source is at least as large as every destination.
static vImage_Error multiply(const Multiply *m, const Plane *planes) {
    const Plane *destinations = planes + m->sources;
    vImagePixelCount width = 0, height = 0;
    for (uint32_t d = 0; d < m->destinations; d++) {
        if (!destinations[d].width || !destinations[d].height)
            continue;
        if (destinations[d].width > width)
            width = destinations[d].width;
        if (destinations[d].height > height)
            height = destinations[d].height;
    }
    if (!width)
        return kvImageNoError;

    bool floats = m->form == PLANAR_F || m->form == ARGB_FFFF || m->form == TO_PLANAR_F;
    if (floats ? !m->matrixF : !m->matrix)
        return kvImageNullPointerArgument;
    for (uint32_t i = 0; i < m->sources + m->destinations; i++) {
        if (!planes[i].data && (i < m->sources || (planes[i].width && planes[i].height)))
            return kvImageNullPointerArgument;
    }

    // A pixel is read and computed completely before it is written, so that dest may be a source.
    union { int32_t i; float f; } *in = calloc(m->sources, sizeof(*in)), *out = calloc(m->destinations, sizeof(*out));
    if (!in || !out) {
        free(in);
        free(out);
        return kvImageMemoryAllocationError;
    }
    for (vImagePixelCount y = 0; y < height; y++) {
        for (vImagePixelCount x = 0; x < width; x++) {
            for (uint32_t i = 0; i < m->sources; i++) {
                const uint8_t *at = planes[i].data + y * planes[i].rowBytes + x * planes[i].step;
                if (floats) {
                    memcpy(&in[i].f, at, sizeof(float));
                } else if (m->form == PLANAR_16S) {
                    int16_t sample;
                    memcpy(&sample, at, sizeof(sample));
                    in[i].i = sample;
                } else {
                    in[i].i = *at;
                }
            }
            for (uint32_t d = 0; d < m->destinations; d++) {
                bool rowEnd = at_row_end(m->form, x, destinations[d].width);
                if (floats)
                    out[d].f = float_element(m, &in[0].f, d, rowEnd);
                else
                    out[d].i = integer_element(m, &in[0].i, d, rowEnd);
            }
            for (uint32_t d = 0; d < m->destinations; d++) {
                if (x >= destinations[d].width || y >= destinations[d].height)
                    continue;
                uint8_t *at = destinations[d].data + y * destinations[d].rowBytes + x * destinations[d].step;
                if (floats) {
                    memcpy(at, &out[d].f, sizeof(float));
                } else if (m->form == PLANAR_16S) {
                    int16_t sample = (int16_t)out[d].i;
                    memcpy(at, &sample, sizeof(sample));
                } else {
                    *at = (uint8_t)out[d].i;
                }
            }
        }
    }
    free(in);
    free(out);
    return kvImageNoError;
}

static Plane plane_of(const vImage_Buffer *buffer, size_t channel, size_t channels, size_t sample) {
    uint8_t *data = buffer->data ? (uint8_t *)buffer->data + channel * sample : NULL;
    return (Plane){ data, buffer->rowBytes, channels * sample, buffer->width, buffer->height };
}

static bool covers(const vImage_Buffer *src, const vImage_Buffer *dest) {
    return dest->width <= src->width && dest->height <= src->height;
}

static vImage_Error planar_multiply(Multiply *m, const vImage_Buffer *srcs[], const vImage_Buffer *dests[],
        vImage_Flags flags) {
    if (!m->sources || !m->destinations)
        return kvImageInvalidKernelSize;
    if (!srcs || !dests)
        return kvImageNullPointerArgument;
    for (uint32_t i = 0; i < m->sources; i++) {
        if (!srcs[i])
            return kvImageNullPointerArgument;
    }
    for (uint32_t d = 0; d < m->destinations; d++) {
        if (!dests[d])
            return kvImageNullPointerArgument;
    }
    // Planar8 takes destinations of different sizes and ignores every flag; Planar16S and PlanarF do neither.
    if (m->form != PLANAR_8) {
        for (uint32_t d = 1; d < m->destinations; d++) {
            if (dests[d]->width != dests[0]->width || dests[d]->height != dests[0]->height)
                return kvImageBufferSizeMismatch;
        }
    }
    for (uint32_t i = 0; i < m->sources; i++) {
        for (uint32_t d = 0; d < m->destinations; d++) {
            if (!covers(srcs[i], dests[d]))
                return kvImageRoiLargerThanInputBuffer;
        }
    }
    if (m->form != PLANAR_8 && (flags & ~(vImage_Flags)kvImageDoNotTile))
        return kvImageUnknownFlagsBit;

    size_t sample = m->form == PLANAR_F ? 4 : m->form == PLANAR_16S ? 2 : 1;
    Plane *planes = calloc((size_t)m->sources + m->destinations, sizeof(*planes));
    if (!planes)
        return kvImageMemoryAllocationError;
    for (uint32_t i = 0; i < m->sources; i++)
        planes[i] = plane_of(srcs[i], 0, 1, sample);
    for (uint32_t d = 0; d < m->destinations; d++)
        planes[m->sources + d] = plane_of(dests[d], 0, 1, sample);
    vImage_Error result = multiply(m, planes);
    free(planes);
    return result;
}

static vImage_Error interleaved_multiply(Multiply *m, const vImage_Buffer *src, const vImage_Buffer *dest,
        vImage_Flags flags) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (!covers(src, dest))
        return kvImageRoiLargerThanInputBuffer;
    bool toPlanar = m->form == TO_PLANAR_8 || m->form == TO_PLANAR_F;
    if (toPlanar) {
        vImage_Flags known = kvImageDoNotTile | kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole;
        if (flags & ~known)
            return kvImageUnknownFlagsBit;
        if (flags & kvImageGetTempBufferSize)
            return 0;
    }

    size_t sample = m->form == ARGB_FFFF || m->form == TO_PLANAR_F ? 4 : 1;
    Plane planes[8];
    for (size_t channel = 0; channel < 4; channel++)
        planes[channel] = plane_of(src, channel, 4, sample);
    for (size_t channel = 0; channel < m->destinations; channel++)
        planes[4 + channel] = plane_of(dest, channel, toPlanar ? 1 : 4, sample);
    return multiply(m, planes);
}

vImage_Error vImageMatrixMultiply_Planar16S(const vImage_Buffer *srcs[], const vImage_Buffer *dests[],
        uint32_t src_planes, uint32_t dest_planes, const int16_t matrix[], int32_t divisor,
        const int16_t *pre_bias, const int32_t *post_bias, vImage_Flags flags) {
    Multiply m = { .form = PLANAR_16S, .sources = src_planes, .destinations = dest_planes, .matrix = matrix,
        .divisor = divisor, .preBias = pre_bias, .postBias = post_bias };
    return planar_multiply(&m, srcs, dests, flags);
}

vImage_Error vImageMatrixMultiply_Planar8(const vImage_Buffer *srcs[], const vImage_Buffer *dests[],
        uint32_t src_planes, uint32_t dest_planes, const int16_t matrix[], int32_t divisor,
        const int16_t *pre_bias, const int32_t *post_bias, vImage_Flags flags) {
    Multiply m = { .form = PLANAR_8, .sources = src_planes, .destinations = dest_planes, .matrix = matrix,
        .divisor = divisor, .reciprocal = reciprocal_of(divisor ? divisor : 1), .preBias = pre_bias,
        .postBias = post_bias };
    return planar_multiply(&m, srcs, dests, flags);
}

vImage_Error vImageMatrixMultiply_PlanarF(const vImage_Buffer *srcs[], const vImage_Buffer *dests[],
        uint32_t src_planes, uint32_t dest_planes, const float matrix[], const float *pre_bias,
        const float *post_bias, vImage_Flags flags) {
    Multiply m = { .form = PLANAR_F, .sources = src_planes, .destinations = dest_planes, .matrixF = matrix,
        .preBiasF = pre_bias, .postBiasF = post_bias };
    return planar_multiply(&m, srcs, dests, flags);
}

vImage_Error vImageMatrixMultiply_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
        const int16_t matrix[4 * 4], int32_t divisor, const int16_t *pre_bias, const int32_t *post_bias,
        vImage_Flags flags) {
    Multiply m = { .form = ARGB_8888, .sources = 4, .destinations = 4, .matrix = matrix, .divisor = divisor,
        .reciprocal = reciprocal_of(divisor ? divisor : 1), .preBias = pre_bias, .postBias = post_bias };
    return interleaved_multiply(&m, src, dest, flags);
}

vImage_Error vImageMatrixMultiply_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
        const float matrix[4 * 4], const float *pre_bias, const float *post_bias, vImage_Flags flags) {
    Multiply m = { .form = ARGB_FFFF, .sources = 4, .destinations = 4, .matrixF = matrix, .preBiasF = pre_bias,
        .postBiasF = post_bias };
    return interleaved_multiply(&m, src, dest, flags);
}

vImage_Error vImageMatrixMultiply_ARGB8888ToPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
        const int16_t matrix[4], int32_t divisor, const int16_t pre_bias[4], int32_t post_bias,
        vImage_Flags flags) {
    Multiply m = { .form = TO_PLANAR_8, .sources = 4, .destinations = 1, .matrix = matrix, .divisor = divisor,
        .preBias = pre_bias, .postBias = &post_bias };
    return interleaved_multiply(&m, src, dest, flags);
}

vImage_Error vImageMatrixMultiply_ARGBFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
        const float matrix[4], const float pre_bias[4], float post_bias, vImage_Flags flags) {
    Multiply m = { .form = TO_PLANAR_F, .sources = 4, .destinations = 1, .matrixF = matrix, .preBiasF = pre_bias,
        .postBiasF = &post_bias };
    return interleaved_multiply(&m, src, dest, flags);
}
