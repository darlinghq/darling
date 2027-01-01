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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
// vImage gamma functions, piecewise gamma, polynomials and rationals (Transform.h). The rounding and the order of the
// checks are inferred from the results of Apple's functions.
//
// The power function is not Apple's: float input uses exp2f(y * log2f(x)), integer input pow(). For piecewise gamma,
// float output differs from Apple's by at most 2 ulp on every value that could be compared, 8 bit and Q12 output not at
// all except in 2 of 65536 elements of one Q12 to Q12 image, by 1 unit. Elements known only through a hash could not be
// measured; for 8 bit input and float output, every element of the sampled inputs is within 9 ulp.
// Apple's power also reads inf as 2^128 and 0 as 2^-127, gives inf or NaN from 2^128 on and 0 below 2^-126; that is
// not copied.
// The gamma function object's user exponent differs by at most 1 ulp on float output and not at all on 8 bit output,
// except where destination rows overlap, which mixes the bytes of two elements. Its half precision types are computed
// to full precision: they differ from Apple's by up to 1/4096 (0.000244), and by 1 unit for 8 bit output.
// Nor is one row tail rule: in the last width % 16 elements of a row, Apple's symmetric polynomial of order 2 with 8
// segments does not fold a negative input to |x|.
// In PlanarF to Planar8 gamma, Apple treats the last width % 8 elements of a row unlike the others (some NaN results,
// and a table for the half precision exponent type); ours are all alike.

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "vImageInternal.h"

#pragma STDC FP_CONTRACT OFF

typedef enum { U8, Q12, F32 } Type;
static const size_t SIZE[] = { 1, 2, 4 };

typedef struct {
    int type;
    float gamma;
} Gamma;

typedef struct Op Op;
struct Op {
    // the output element for one input element; both as the bits in memory
    uint32_t (*eval)(const Op *op, uint32_t in, bool tail);
    Type in, out;
    const float **top, **bottom;
    const float *bounds;
    uint32_t order, bottomOrder, log2segments;
    bool symmetric;
    const float *exponential, *linear;
    float gamma, boundary;
    int intBoundary;
    const Gamma *curve;
};

static float load(Type type, uint32_t bits)
{
    if (type == U8)
        return (float)bits / 255.0f;
    if (type == Q12)
        return (float)(int16_t)bits / 4096.0f;
    float x;
    memcpy(&x, &bits, 4);
    return x;
}

static uint32_t float_bits(float x)
{
    uint32_t bits;
    memcpy(&bits, &x, 4);
    return bits;
}

static void apply(const Op *op, const vImage_Buffer *src, const vImage_Buffer *dest)
{
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // results that are wider than 8 bit input are made from blocks of 8, 4 or 1 pixels read first; this shows in place
    bool blocks = op->in == U8 && op->out != U8 && !op->top;
    // 8 bit input has only 256 results, which do not depend on the position
    uint32_t table[256];
    bool lut = op->in == U8 && dest->width >= 256 / dest->height;
    for (uint32_t i = 0; lut && i < 256; i++)
        table[i] = op->eval(op, i, false);
    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0, n; x < dest->width; x += n) {
            size_t left = dest->width - x;
            n = !blocks ? 1 : left >= 8 ? 8 : left >= 4 ? 4 : 1;
            uint8_t block[8 * sizeof(float)];
            memcpy(block, s + x * SIZE[op->in], n * SIZE[op->in]);
            for (size_t i = 0; i < n; i++) {
                uint32_t in = 0;
                memcpy(VI_LOW_BYTES(in, SIZE[op->in]), block + i * SIZE[op->in], SIZE[op->in]);
                uint32_t out = lut ? table[in] : op->eval(op, in, x + i >= dest->width - dest->width % 16);
                memcpy(d + (x + i) * SIZE[op->out], VI_LOW_BYTES(out, SIZE[op->out]), SIZE[op->out]);
            }
        }
    }
}

static float horner(const float *c, uint32_t order, float x)
{
    float r = c[order];
    while (order--)
        r = fmaf(r, x, c[order]);
    return r;
}

static uint32_t eval_polynomial(const Op *op, uint32_t in, bool tail)
{
    float x = load(op->in, in), sign = 1.0f;
    if (op->symmetric) {
        sign = copysignf(1.0f, x);
        x = fabsf(x);
    }
    size_t segments = (size_t)1 << op->log2segments;
    float lo = op->bounds[0], hi = op->bounds[segments];
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // the two orders differ only for reversed bounds; the row tail of the symmetric form is like the 8 bit input
    if (op->in == F32 && !(op->symmetric && tail)) {
        if (x < lo) x = lo;
        if (x > hi) x = hi;
    } else {
        if (x > hi) x = hi;
        if (x < lo) x = lo;
    }
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // binary search, so that unsorted and NaN bounds give the segment they give Apple
    size_t i = 0;
    for (size_t step = segments / 2; step; step /= 2)
        if (op->in == F32 ? x >= op->bounds[i + step] : !(x < op->bounds[i + step]))
            i += step;
    float r = horner(op->top[i], op->order, x);
    if (op->bottom)
        r /= horner(op->bottom[i], op->bottomOrder, x);
    r *= sign;
    if (op->out == F32)
        return float_bits(r);
    return r > 0 ? (uint32_t)(r < 255 ? r : 255) : 0;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
// The order of the checks.
static vImage_Error polynomial(const vImage_Buffer *src, const vImage_Buffer *dest, const Op *op, bool rational,
                               vImage_Flags flags)
{
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (src->height < dest->height || src->width < dest->width)
        return kvImageRoiLargerThanInputBuffer;
    if (!op->top || !op->bounds || (rational && !op->bottom))
        return kvImageNullPointerArgument;
    for (size_t i = 0; i < (size_t)1 << op->log2segments; i++)
        if (!op->top[i] || (rational && !op->bottom[i]))
            return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)kvImageDoNotTile)
        return kvImageUnknownFlagsBit;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    apply(op, src, dest);
    return kvImageNoError;
}

#define POLYNOMIAL(name, inType, outType, isSymmetric) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, const float **coefficients, \
                      const float *boundaries, uint32_t order, uint32_t log2segments, vImage_Flags flags) \
    { \
        Op op = { .eval = eval_polynomial, .in = inType, .out = outType, .top = coefficients, .bounds = boundaries, \
                  .order = order, .log2segments = log2segments, .symmetric = isSymmetric }; \
        return polynomial(src, dest, &op, false, flags); \
    }

POLYNOMIAL(vImagePiecewisePolynomial_PlanarF, F32, F32, false)
POLYNOMIAL(vImagePiecewisePolynomial_Planar8toPlanarF, U8, F32, false)
POLYNOMIAL(vImagePiecewisePolynomial_PlanarFtoPlanar8, F32, U8, false)
POLYNOMIAL(vImageSymmetricPiecewisePolynomial_PlanarF, F32, F32, true)

vImage_Error vImagePiecewiseRational_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                             const float **topCoefficients, const float **bottomCoefficients,
                                             const float *boundaries, uint32_t topOrder, uint32_t bottomOrder,
                                             uint32_t log2segments, vImage_Flags flags)
{
    Op op = { .eval = eval_polynomial, .in = F32, .out = F32, .top = topCoefficients, .bottom = bottomCoefficients,
              .bounds = boundaries, .order = topOrder, .bottomOrder = bottomOrder, .log2segments = log2segments };
    return polynomial(src, dest, &op, true, flags);
}

static float power(float x, float y)
{
    return (float)pow(x, y);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
// float input: Apple's results follow single precision exp2(y * log2(x)), not a correctly rounded power
static float power_float(float x, float y)
{
    if (y == 0)
        return 1;
    if (x < 0 && y == y)
        return 0;
    return exp2f(y * log2f(x));
}

// v scaled and clamped to the integer range, or nan for NaN
static float clamp_scaled(float v, float scale, float lo, float hi, float nan)
{
    v *= scale;
    return v != v ? nan : v < lo ? lo : v > hi ? hi : v;
}

static uint32_t eval_piecewise(const Op *op, uint32_t in, bool tail)
{
    (void)tail;
    float y = load(op->in, in), sign = 1.0f;
    int value = op->in == Q12 ? (int16_t)in : (int)in;
    if (op->symmetric) {
        sign = copysignf(1.0f, y);
        y = fabsf(y);
        value = value < 0 ? -value : value;
    }
    bool upper = op->in == F32 ? y >= op->boundary : value >= op->intBoundary;
    float a = upper ? op->exponential[0] : op->linear[0];
    float b = upper ? op->exponential[1] : op->linear[1];
    float t;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // Which forms fuse the multiply and add.
    if (op->in == U8 && op->out == F32)
        t = a * (float)in / 255.0f + b;
    else if (op->in == F32 || (op->in == Q12 && op->out == Q12))
        t = fmaf(a, y, b);
    else
        t = a * y + b;
    float r = t;
    if (upper)
        r = (op->in == F32 ? power_float : power)(t, op->gamma) + op->exponential[2];
    if (op->symmetric)
        r = (r <= 0 ? 0 : r) * sign;
    if (op->out == F32)
        return float_bits(r);
    if (op->out == Q12)
        return (uint16_t)lrintf(clamp_scaled(r, 4096.0f, -32768, 32767, op->in == U8 ? 32767 : 0));
    return (uint32_t)floorf(clamp_scaled(r, 255.0f, 0, 255, op->in == F32 ? 0 : 255) + 0.5f);
}

static vImage_Error piecewise(const vImage_Buffer *src, const vImage_Buffer *dest, const Op *op, vImage_Flags flags)
{
    if (!src || !dest || !op->exponential || !op->linear)
        return kvImageNullPointerArgument;
    if (src->height < dest->height || src->width < dest->width)
        return kvImageRoiLargerThanInputBuffer;
    bool empty = !dest->width || !dest->height;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // only the float input forms accept an empty destination before looking at the flags
    if (empty && op->in == F32)
        return kvImageNoError;
    if (flags & ~(vImage_Flags)kvImageDoNotTile)
        return kvImageUnknownFlagsBit;
    if (empty)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    apply(op, src, dest);
    return kvImageNoError;
}

#define PIECEWISE(name, inType, outType, Boundary, field, isSymmetric) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, const float exponentialCoeffs[3], \
                      const float gamma, const float linearCoeffs[2], const Boundary boundary, vImage_Flags flags) \
    { \
        Op op = { .eval = eval_piecewise, .in = inType, .out = outType, .symmetric = isSymmetric, \
                  .exponential = exponentialCoeffs, .linear = linearCoeffs, .gamma = gamma, .field = boundary }; \
        return piecewise(src, dest, &op, flags); \
    }

PIECEWISE(vImagePiecewiseGamma_Planar8, U8, U8, Pixel_8, intBoundary, false)
PIECEWISE(vImagePiecewiseGamma_Planar8toPlanar16Q12, U8, Q12, Pixel_8, intBoundary, false)
PIECEWISE(vImagePiecewiseGamma_Planar16Q12, Q12, Q12, Pixel_16S, intBoundary, false)
PIECEWISE(vImagePiecewiseGamma_Planar16Q12toPlanar8, Q12, U8, Pixel_16S, intBoundary, false)
PIECEWISE(vImagePiecewiseGamma_Planar8toPlanarF, U8, F32, Pixel_8, intBoundary, false)
PIECEWISE(vImagePiecewiseGamma_PlanarF, F32, F32, float, boundary, false)
PIECEWISE(vImagePiecewiseGamma_PlanarFtoPlanar8, F32, U8, float, boundary, false)
PIECEWISE(vImageSymmetricPiecewiseGamma_Planar16Q12, Q12, Q12, Pixel_16S, intBoundary, true)
PIECEWISE(vImageSymmetricPiecewiseGamma_PlanarF, F32, F32, float, boundary, true)

GammaFunction vImageCreateGammaFunction(float gamma, int gamma_type, vImage_Flags flags)
{
    (void)flags;
    if (gamma_type < kvImageGamma_UseGammaValue || gamma_type > kvImageGamma_BT709_reverse_half_precision)
        return NULL;
    Gamma *g = malloc(sizeof(*g));
    if (g)
        *g = (Gamma){ gamma_type, gamma };
    return g;
}

void vImageDestroyGammaFunction(GammaFunction f)
{
    free(f);
}

static float gamma_curve(const Gamma *g, float x)
{
    static const float FIXED[] = {
        [kvImageGamma_5_over_9_half_precision] = 5.0f / 9, [kvImageGamma_9_over_5_half_precision] = 9.0f / 5,
        [kvImageGamma_5_over_11_half_precision] = 5.0f / 11, [kvImageGamma_11_over_5_half_precision] = 11.0f / 5,
        [kvImageGamma_11_over_9_half_precision] = 11.0f / 9, [kvImageGamma_9_over_11_half_precision] = 9.0f / 11,
    };
    switch (g->type) {
    case kvImageGamma_sRGB_forward_half_precision:
        return x < 0.03928f ? x / 12.92f : power((x + 0.055f) / 1.055f, 2.4f);
    case kvImageGamma_sRGB_reverse_half_precision:
        return x < 0.00304f ? 12.92f * x : 1.055f * power(x, 1 / 2.4f) - 0.055f;
    case kvImageGamma_BT709_forward_half_precision:
        return x < 0.081f ? x / 4.5f : power((x + 0.099f) / 1.099f, 1 / 0.45f);
    case kvImageGamma_BT709_reverse_half_precision:
        return x < 0.018f ? 4.5f * x : 1.099f * power(x, 0.45f) - 0.099f;
    default: {
        bool fixed = g->type > kvImageGamma_UseGammaValue_half_precision;
        return copysignf(power(fabsf(x), fixed ? FIXED[g->type] : g->gamma), x);
    }
    }
}

static uint32_t eval_gamma(const Op *op, uint32_t in, bool tail)
{
    (void)tail;
    const Gamma *g = op->curve;
    float x = load(op->in, in);
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // The header clamps the half precision types to 0 ... 1; for float output the user exponent type is not clamped.
    bool half = g->type >= (op->out == F32 ? kvImageGamma_5_over_9_half_precision
                                           : kvImageGamma_UseGammaValue_half_precision);
    if (half) {
        if (x != x && op->out == F32)
            return float_bits(x + x);
        x = x > 0 ? fminf(x, 1.0f) : 0.0f; // NaN is 0
    }
    bool user = g->type <= kvImageGamma_UseGammaValue_half_precision;
    float r;
    if (user && !isfinite(g->gamma) && (op->in == U8 || (half && op->out == U8))) {
        r = x == 0 ? 0 : NAN;
    } else if (user && op->in == U8 && fabsf(g->gamma) == 12) {
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
        // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
        // Apple multiplies for these exponents; only 1, -1, 12 and -12 were sampled
        float x4 = x * x * (x * x), x12 = x4 * x4 * x4;
        r = g->gamma > 0 ? x12 : 1 / x12;
    } else {
        r = gamma_curve(g, x);
    }
    if (op->out == F32)
        return float_bits(r);
    return (uint32_t)lrintf(clamp_scaled(r, 255.0f, 0, 255, 0));
}

static vImage_Error apply_gamma(const vImage_Buffer *src, const vImage_Buffer *dest, GammaFunction gamma, Type in, Type out,
                                vImage_Flags flags)
{
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (src->height < dest->height || src->width < dest->width)
        return kvImageRoiLargerThanInputBuffer;
    if (!gamma)
        return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_gamma.c.
    // only the 8 bit input form looks at the flags
    if (in == U8 && (flags & ~(vImage_Flags)kvImageDoNotTile))
        return kvImageUnknownFlagsBit;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    Op op = { .eval = eval_gamma, .in = in, .out = out, .curve = gamma };
    apply(&op, src, dest);
    return kvImageNoError;
}

vImage_Error vImageGamma_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags)
{
    return apply_gamma(src, dest, gamma, U8, F32, flags);
}

vImage_Error vImageGamma_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags)
{
    return apply_gamma(src, dest, gamma, F32, U8, flags);
}

vImage_Error vImageGamma_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags)
{
    return apply_gamma(src, dest, gamma, F32, F32, flags);
}
