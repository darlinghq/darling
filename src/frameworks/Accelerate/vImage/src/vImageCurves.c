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

// vImage piecewise polynomials and rationals (Transform.h). The rounding and the order of the checks are inferred from
// the results of Apple's functions. One row tail rule is not copied: in the last width % 16 elements of a row, Apple's
// symmetric polynomial of order 2 with 8 segments does not fold a negative input to |x|.

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

typedef enum { U8, Q12, F32 } Type;
static const size_t SIZE[] = { 1, 2, 4 };

typedef struct Op Op;
struct Op {
    // the output element for one input element; both as the bits in memory
    uint32_t (*eval)(const Op *op, uint32_t in, bool tail);
    Type in, out;
    const float **top, **bottom;
    const float *bounds;
    uint32_t order, bottomOrder, log2segments;
    bool symmetric;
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
    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0; x < dest->width; x++) {
            uint32_t in = 0;
            memcpy(&in, s + x * SIZE[op->in], SIZE[op->in]);
            uint32_t out = op->eval(op, in, x >= dest->width - dest->width % 16);
            memcpy(d + x * SIZE[op->out], &out, SIZE[op->out]);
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
    // the two orders differ only for reversed bounds; the row tail of the symmetric form is like the 8 bit input
    if (op->in == F32 && !(op->symmetric && tail)) {
        if (x < lo) x = lo;
        if (x > hi) x = hi;
    } else {
        if (x > hi) x = hi;
        if (x < lo) x = lo;
    }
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
