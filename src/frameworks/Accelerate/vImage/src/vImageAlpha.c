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
// only (guest probe G-XM45). Tests of this file: tests/src/vimage_premultiply.c.
// Premultiply, unpremultiply and clip-to-alpha, as declared in the SDK's vImage Alpha.h. The arithmetic, the NaN
// operand orders and the errors follow guest probe G-XM45 (Apple's library called in a Darling guest, arm64 only;
// x86_64 is assumed to match). Flags are accepted and ignored, kvImageGetTempBufferSize included. Where Apple's
// library crashes on NULL, the error is kvImageNullPointerArgument.
//
// Not copied, seen with NaN inputs:
// - RGBA16F unpremultiply: sign flips of some results when alpha is NaN;
// - RGBA16F after the last whole group: a signalling NaN alpha wins over a quiet NaN colour;
// - float premultiply: another NaN in some calls one pixel wide, and in place;
// - RGBA16F premultiply: the other NaNs that kvImageUseFP16Accumulator gives.

#include <Accelerate/vImage.h>
#include <stdbool.h>
#include <string.h>
#include "vImageInternal.h"
#if defined(__arm64__)
#include <arm_neon.h>
#endif

typedef enum { TYPE_8, TYPE_16U, TYPE_16Q12, TYPE_F, TYPE_16F } Type;
typedef enum { PREMULTIPLY, UNPREMULTIPLY, CLIP } Op;
// The value of an interleaved layout is the index of its alpha channel.
typedef enum { PLANAR = -1, ALPHA_FIRST = 0, ALPHA_LAST = 3 } Layout;

static inline float float_of(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline uint32_t bits_of(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// When both operands are NaN the order decides which one comes back, and the compiler treats * as commutative.
static inline float multiply(float x, float y) {
#if defined(__arm64__)
    float result;
    __asm__("fmul %s0, %s1, %s2" : "=w"(result) : "w"(x), "w"(y));
    return result;
#else
    return x * y;
#endif
}

// Arm FMIN, not fminf: a NaN wins over a number, and -0 is smaller than +0.
static inline float minimum(float x, float y) {
#if defined(__arm64__)
    float result;
    __asm__("fmin %s0, %s1, %s2" : "=w"(result) : "w"(x), "w"(y));
    return result;
#else
    if (x != x || y != y)
        return x + y;
    if (x == y)
        return __builtin_signbit(x) ? x : y;
    return x < y ? x : y;
#endif
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM45). Tests of this file: tests/src/vimage_premultiply.c.
// Apple computes the pixels after the last whole group of a row another way (`tail`): groups of 4, of 8 for 16F.
static inline float unpremultiply_float(float c, float a, bool tail) {
#if defined(__arm64__)
    // A zero alpha comes back as it is, sign included.
    if (tail)
        return a == 0 ? a : c / a;
    float reciprocal = 0;
    if (a != 0) {
        reciprocal = vrecpes_f32(a);
        reciprocal *= vrecpss_f32(a, reciprocal);
        reciprocal *= vrecpss_f32(a, reciprocal);
    }
    return multiply(c, reciprocal);
#else
    // No probe evidence for x86_64: the exact reciprocal with the same zero rule.
    return multiply(c, a == 0 ? 0 : 1 / a);
#endif
}

// One colour channel. c and a are the raw bits of the elements.
static inline __attribute__((always_inline)) uint32_t colour(Type type, Op op, Layout layout, uint32_t c, uint32_t a,
                                                             bool tail) {
    switch (type) {
        case TYPE_8:
        case TYPE_16U: {
            uint32_t one = type == TYPE_8 ? 0xff : 0xffff;
            if (op == PREMULTIPLY)
                return (c * a + one / 2) / one;
            uint32_t clipped = c < a ? c : a;
            if (op == CLIP)
                return clipped;
            // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
            // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
            // only (guest probe G-XM45). Tests of this file: tests/src/vimage_premultiply.c.
            // Apple's vector code for Planar8 gives 0x7f for this one pair.
            if (type == TYPE_8 && layout == PLANAR && !tail && c == 0x81 && a == 1)
                return 0x7f;
            return a ? (clipped * one + a / 2) / a : 0;
        }
        case TYPE_16Q12: {
            int32_t value = (int16_t)c, alpha = (int16_t)a;
            alpha = alpha < 0 ? 0 : alpha > 4096 ? 4096 : alpha;
            // The results keep their low 16 bits: no saturation.
            if (op == PREMULTIPLY)
                return (uint16_t)((value * alpha + 2048) >> 12);
            if (!alpha)
                return 0;
            int64_t reciprocal = ((1 << 27) + alpha / 2) / alpha;
            return (uint16_t)((value * reciprocal + (1 << 14)) >> 15);
        }
        case TYPE_F: {
            float value = float_of(c), alpha = float_of(a);
            if (op == UNPREMULTIPLY)
                return bits_of(unpremultiply_float(value, alpha, tail));
            if (op == CLIP && layout == PLANAR && tail)
                return alpha < value ? a : c;
            // The planar functions take alpha as the first operand, the interleaved ones the colour.
            float x = layout == PLANAR ? alpha : value, y = layout == PLANAR ? value : alpha;
            return bits_of(op == PREMULTIPLY ? multiply(x, y) : minimum(x, y));
        }
        default: {
            float value = half_to_float((uint16_t)c), alpha = half_to_float((uint16_t)a);
            if (op == PREMULTIPLY)
                return float_to_half(multiply(value, alpha));
            if (alpha == 0)
                return tail ? 0 : float_to_half(multiply(value, 0));
            return float_to_half(value / alpha);
        }
    }
}

// The alpha channel of an interleaved destination: 16Q12 is clamped, a signalling NaN is quietened except by
// premultiply and unpremultiply after the last whole group.
static inline __attribute__((always_inline)) uint32_t alpha_out(Type type, Op op, uint32_t a, bool tail) {
    if (type == TYPE_16Q12) {
        int16_t alpha = (int16_t)a;
        return alpha < 0 ? 0 : alpha > 4096 ? 4096 : a;
    }
    if (tail && op != CLIP)
        return a;
    if (type == TYPE_F && (a & 0x7fffffff) > 0x7f800000)
        return a | 0x400000;
    if (type == TYPE_16F && (a & 0x7fff) > 0x7c00)
        return a | 0x200;
    return a;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM45). Tests of this file: tests/src/vimage_premultiply.c.
// Errors in Apple's order. *work is set when there are pixels to write.
static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest,
                          Layout layout, vImage_Error nullData, bool *work) {
    *work = false;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (layout == PLANAR) {
        if (!alpha)
            return kvImageNullPointerArgument;
        if (dest->width > alpha->width || dest->height > alpha->height)
            return kvImageRoiLargerThanInputBuffer;
    }
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!src->data || !dest->data || (layout == PLANAR && !alpha->data))
        return nullData;
    *work = true;
    return kvImageNoError;
}

// Each pixel is read before it is written, so dest may be src or alpha.
static inline __attribute__((always_inline)) vImage_Error convert(const vImage_Buffer *src, const vImage_Buffer *alpha,
                                                                  const vImage_Buffer *dest, Type type, Op op,
                                                                  Layout layout, vImage_Error nullData) {
    bool work;
    vImage_Error error = check(src, alpha, dest, layout, nullData, &work);
    if (!work)
        return error;
    const size_t size = type == TYPE_8 ? 1 : type == TYPE_F ? 4 : 2;
    const unsigned channels = layout == PLANAR ? 1 : 4;
    const vImagePixelCount tailStart = dest->width - dest->width % (type == TYPE_16F ? 8 : 4);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        const uint8_t *plane = layout == PLANAR ? (const uint8_t *)alpha->data + y * alpha->rowBytes : NULL;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            uint32_t pixel[4] = { 0 }, a = 0;
            for (unsigned c = 0; c < channels; c++)
                memcpy(VI_LOW_BYTES(pixel[c], size), in + (x * channels + c) * size, size);
            if (layout == PLANAR)
                memcpy(VI_LOW_BYTES(a, size), plane + x * size, size);
            else
                a = pixel[layout];
            for (unsigned c = 0; c < channels; c++) {
                uint32_t value = layout != PLANAR && c == (unsigned)layout
                                     ? alpha_out(type, op, a, x >= tailStart)
                                     : colour(type, op, layout, pixel[c], a, x >= tailStart);
                memcpy(out + (x * channels + c) * size, VI_LOW_BYTES(value, size), size);
            }
        }
    }
    return kvImageNoError;
}

#define PLANAR_FUNCTION(name, type, op) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, \
                      vImage_Flags flags) { \
        return convert(src, alpha, dest, type, op, PLANAR, kvImageNullPointerArgument); \
    }

#define INTERLEAVED(name, type, op, layout, nullData) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) { \
        return convert(src, NULL, dest, type, op, layout, nullData); \
    }

// The same function for both channel orders.
#define BOTH_ORDERS(prefix, first, last, type, op) \
    INTERLEAVED(prefix##_##first, type, op, ALPHA_FIRST, kvImageNullPointerArgument) \
    INTERLEAVED(prefix##_##last, type, op, ALPHA_LAST, kvImageNullPointerArgument)

PLANAR_FUNCTION(vImagePremultiplyData_Planar8, TYPE_8, PREMULTIPLY)
PLANAR_FUNCTION(vImagePremultiplyData_PlanarF, TYPE_F, PREMULTIPLY)
BOTH_ORDERS(vImagePremultiplyData, ARGB8888, RGBA8888, TYPE_8, PREMULTIPLY)
BOTH_ORDERS(vImagePremultiplyData, ARGBFFFF, RGBAFFFF, TYPE_F, PREMULTIPLY)
BOTH_ORDERS(vImagePremultiplyData, ARGB16U, RGBA16U, TYPE_16U, PREMULTIPLY)
BOTH_ORDERS(vImagePremultiplyData, ARGB16Q12, RGBA16Q12, TYPE_16Q12, PREMULTIPLY)
INTERLEAVED(vImagePremultiplyData_RGBA16F, TYPE_16F, PREMULTIPLY, ALPHA_LAST, kvImageNullPointerArgument)

PLANAR_FUNCTION(vImageUnpremultiplyData_Planar8, TYPE_8, UNPREMULTIPLY)
PLANAR_FUNCTION(vImageUnpremultiplyData_PlanarF, TYPE_F, UNPREMULTIPLY)
// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM45). Tests of this file: tests/src/vimage_premultiply.c.
// Only these two report NULL data instead of crashing on Apple's side.
INTERLEAVED(vImageUnpremultiplyData_ARGB8888, TYPE_8, UNPREMULTIPLY, ALPHA_FIRST, kvImageInternalError)
INTERLEAVED(vImageUnpremultiplyData_RGBA8888, TYPE_8, UNPREMULTIPLY, ALPHA_LAST, kvImageInternalError)
BOTH_ORDERS(vImageUnpremultiplyData, ARGBFFFF, RGBAFFFF, TYPE_F, UNPREMULTIPLY)
BOTH_ORDERS(vImageUnpremultiplyData, ARGB16U, RGBA16U, TYPE_16U, UNPREMULTIPLY)
BOTH_ORDERS(vImageUnpremultiplyData, ARGB16Q12, RGBA16Q12, TYPE_16Q12, UNPREMULTIPLY)
INTERLEAVED(vImageUnpremultiplyData_RGBA16F, TYPE_16F, UNPREMULTIPLY, ALPHA_LAST, kvImageNullPointerArgument)

PLANAR_FUNCTION(vImageClipToAlpha_Planar8, TYPE_8, CLIP)
PLANAR_FUNCTION(vImageClipToAlpha_PlanarF, TYPE_F, CLIP)
BOTH_ORDERS(vImageClipToAlpha, ARGB8888, RGBA8888, TYPE_8, CLIP)
BOTH_ORDERS(vImageClipToAlpha, ARGBFFFF, RGBAFFFF, TYPE_F, CLIP)
