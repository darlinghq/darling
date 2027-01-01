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
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_alpha_blend.c.
// Alpha blending, as declared in the SDK's vImage Alpha.h. The arithmetic, the flags and the errors follow guest probe
// G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library
// crashes on NULL, the error is kvImageNullPointerArgument.
//
// Where Apple differs from the header, this follows Apple:
// - the float premultiplied blends and NonpremultipliedToPremultiplied are fused;
// - PremultipliedAlphaBlend_Planar8 keeps the low 8 bits, without saturating, in the last width % 16 pixels of a row;
// - PremultipliedConstAlphaBlend_ARGB8888 rounds down, except in the last width % 4 pixels of a row;
// - PremultipliedConstAlphaBlend_PlanarF and ARGBFFFF are fused, except in the last width % 4 pixels of a row;
// - the 8-bit AlphaBlend divides by multiplying with Arm's reciprocal estimate after two Newton steps;
// - PremultipliedAlphaBlendWithPermute_RGBA8888 takes destination channel c from top channel permuteMap[(c + 1) % 4],
//   and both forms copy the bottom pixel when a group of 4 pixels, or a pixel of the row's tail, has top alpha 0;
// - the SVG blend modes first limit each colour to its own alpha;
// - a zero composite alpha gives 0 in the 8-bit AlphaBlend;
// - AlphaBlend_PlanarF and ARGBFFFF multiply by the same estimate in groups of 4 pixels, but divide in the last
//   width % 4 pixels of a row, and the two round differently. A zero composite alpha gives, in a group, 0 times the
//   numerator (NaN for an infinite or NaN numerator) and, in the tail, the alpha itself.
//
// Inferred, not settled by the probe:
// - that the size check covers every source buffer (the probe shrank the first one only, or all of them together);
// - the exact-integer tail of AlphaBlend_Planar8: width % 4 is taken by analogy with the float functions, and
//   width % 2, 8 and 16 also fit; AlphaBlend_ARGB8888 has none here, though one is not contradicted either;
// - a NULL argument or NULL data with other faults.
// When two operands are NaN, which payload and sign come back is the compiler's choice (C does not define it), so they
// can differ from Apple's on any architecture. Which results are NaN does not depend on that choice: on the probe's
// inputs they are the same ones as Apple's.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

#define IGNORES_FLAGS (~(vImage_Flags)0)
#define PERMUTE_FLAGS ((vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
#define MODE_FLAGS (PERMUTE_FLAGS | kvImagePrintDiagnosticsToConsole)

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_alpha_blend.c.
// Errors in Apple's order. *work is set when there are pixels to write.
static vImage_Error check(const vImage_Buffer *const src[], int sources, const vImage_Buffer *dest,
                          vImage_Flags flags, vImage_Flags allowed, bool *work) {
    *work = false;
    if (!dest)
        return kvImageNullPointerArgument;
    for (int i = 0; i < sources; i++)
        if (!src[i])
            return kvImageNullPointerArgument;
    for (int i = 0; i < sources; i++) {
        // Buffers that are all empty are not an error.
        if (dest->width > src[i]->width || dest->height > src[i]->height)
            return kvImageRoiLargerThanInputBuffer;
    }
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (flags & ~allowed)
        return kvImageUnknownFlagsBit;
    if (allowed != IGNORES_FLAGS && (flags & kvImageGetTempBufferSize))
        return 0;
    if (!dest->data)
        return kvImageNullPointerArgument;
    for (int i = 0; i < sources; i++)
        if (!src[i]->data)
            return kvImageNullPointerArgument;
    *work = true;
    return kvImageNoError;
}

#define CHECK_SOURCES(allowed, ...)                                                                   \
    const vImage_Buffer *const sources[] = { __VA_ARGS__ };                                           \
    bool work;                                                                                        \
    vImage_Error error = check(sources, sizeof(sources) / sizeof(*sources), dest, flags, allowed, &work); \
    if (!work)                                                                                        \
        return error

static inline void *row(const vImage_Buffer *buffer, vImagePixelCount y) {
    return (uint8_t *)buffer->data + y * buffer->rowBytes;
}

// n / 255, rounded to nearest
static inline uint32_t div255(uint32_t n) {
    return (n + 127) / 255;
}

static inline uint32_t min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

// Arm's FRECPE estimate of 1 / d, as the Arm Architecture Reference Manual defines it with the default FPCR
static inline float reciprocal_estimate(float d) {
    if (isnan(d))
        return d + d;
    uint32_t bits;
    memcpy(&bits, &d, sizeof(bits));
    uint32_t sign = bits & 0x80000000, magnitude = bits & 0x7fffffff;
    if (magnitude == 0x7f800000) {
        bits = sign;
    } else if (magnitude < 0x00200000) {
        // below 2^-128 the reciprocal overflows
        bits = sign | 0x7f800000;
    } else {
        int exponent = magnitude >> 23;
        uint32_t fraction = magnitude & 0x7fffff;
        if (!exponent) {
            if (!(fraction & 0x400000)) {
                exponent = -1;
                fraction <<= 1;
            }
            fraction = (fraction << 1) & 0x7fffff;
        }
        uint32_t a = (256 + (fraction >> 15)) * 2 + 1;
        uint32_t estimate = ((1u << 19) / a + 1) / 2;
        int result = 253 - exponent;
        fraction = (estimate & 0xff) << 15;
        if (result == 0) {
            fraction = 0x400000 | (fraction >> 1);
        } else if (result == -1) {
            fraction = 0x200000 | (fraction >> 2);
            result = 0;
        }
        bits = sign | ((uint32_t)result << 23) | fraction;
    }
    memcpy(&d, &bits, sizeof(d));
    return d;
}

// The estimate of 1 / d after two Newton steps (FRECPS: 2 - d * r, which is 2 for infinity times 0). d is not 0.
static inline float reciprocal(float d) {
    float r = reciprocal_estimate(d);
    for (int i = 0; i < 2; i++)
        r *= isinf(d) && r == 0 ? 2.0f : fmaf(-d, r, 2.0f);
    return r;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_alpha_blend.c.
// num / den rounded to nearest, the way Apple's vector code gets it
static inline uint32_t estimated_quotient(uint32_t num, uint32_t den) {
    return (uint32_t)((float)(num + den / 2) * reciprocal(den));
}

// Unpremultiplied over premultiplied: den is the composite alpha times 255.
static inline uint8_t blend_8(uint32_t top, uint32_t topAlpha, uint32_t bottom, uint32_t bottomAlpha, uint32_t den,
                              bool exact) {
    if (!den)
        return 0;
    uint32_t num = top * topAlpha * 255 + (255 - topAlpha) * bottomAlpha * bottom;
    return min_u32(exact ? (num + den / 2) / den : estimated_quotient(num, den), 255);
}

// In a group of 4 pixels the float AlphaBlend multiplies by this, 0 for a zero composite alpha.
static inline float group_reciprocal(float alpha) {
    return alpha == 0 ? 0 : reciprocal(alpha);
}

static inline float blend_group_f(float top, float topAlpha, float bottom, float bottomAlpha, float inverse) {
    return fmaf((1 - topAlpha) * bottom, bottomAlpha, top * topAlpha) * inverse;
}

vImage_Error vImageAlphaBlend_Planar8(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha,
                                      const vImage_Buffer *srcBottom, const vImage_Buffer *srcBottomAlpha,
                                      const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom, srcBottomAlpha, alpha);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y),
                      *ba = row(srcBottomAlpha, y), *a = row(alpha, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width; x++)
            d[x] = blend_8(t[x], ta[x], b[x], ba[x], a[x] * 255u, x >= body);
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_PlanarF(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha,
                                      const vImage_Buffer *srcBottom, const vImage_Buffer *srcBottomAlpha,
                                      const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom, srcBottomAlpha, alpha);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y),
                    *ba = row(srcBottomAlpha, y), *a = row(alpha, y);
        float *d = row(dest, y);
        vImagePixelCount x = 0;
        for (; x < body; x++)
            d[x] = blend_group_f(t[x], ta[x], b[x], ba[x], group_reciprocal(a[x]));
        for (; x < width; x++)
            d[x] = a[x] == 0 ? a[x] : (t[x] * ta[x] + ((1 - ta[x]) * b[x]) * ba[x]) / a[x];
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                       const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            uint32_t a = t[0], ba = b[0], den = a * 255 + (255 - a) * ba;
            d[0] = a + div255((255 - a) * ba);
            for (int c = 1; c < 4; c++)
                d[c] = blend_8(t[c], a, b[c], ba, den, false);
        }
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                       const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        vImagePixelCount x = 0;
        for (; x < body; x++, t += 4, b += 4, d += 4) {
            float a = t[0], ba = b[0], alpha = a + (1 - a) * ba, inverse = group_reciprocal(alpha);
            d[0] = alpha;
            for (int c = 1; c < 4; c++)
                d[c] = blend_group_f(t[c], a, b[c], ba, inverse);
        }
        for (; x < width; x++, t += 4, b += 4, d += 4) {
            float a = t[0], ba = b[0], alpha = fmaf(1 - a, ba, a);
            d[0] = alpha;
            for (int c = 1; c < 4; c++)
                d[c] = alpha == 0 ? alpha : fmaf(t[c], a, ((1 - a) * ba) * b[c]) / alpha;
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlend_Planar8(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha,
                                                   const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                   vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    vImagePixelCount width = dest->width, body = width - width % 16;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width; x++) {
            uint32_t v = t[x] + div255((255 - ta[x]) * b[x]);
            d[x] = x < body ? min_u32(v, 255) : v;
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlend_PlanarF(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha,
                                                   const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                   vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++)
            d[x] = fmaf(1 - ta[x], b[x], t[x]);
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                    const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            uint32_t a = t[0];
            for (int c = 0; c < 4; c++)
                d[c] = min_u32(t[c] + div255((255 - a) * b[c]), 255);
        }
    }
    return kvImageNoError;
}

static vImage_Error premultiplied_blend_ffff(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                             const vImage_Buffer *dest, vImage_Flags flags, int alphaIndex) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            float a = t[alphaIndex];
            for (int c = 0; c < 4; c++)
                d[c] = t[c] + fmaf(-a, b[c], b[c]);
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                    const vImage_Buffer *dest, vImage_Flags flags) {
    return premultiplied_blend_ffff(srcTop, srcBottom, dest, flags, 0);
}

vImage_Error vImagePremultipliedAlphaBlend_BGRAFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                    const vImage_Buffer *dest, vImage_Flags flags) {
    return premultiplied_blend_ffff(srcTop, srcBottom, dest, flags, 3);
}

// ---- premultiplied over, with a constant alpha on the top image

static inline uint8_t const_blend_8(uint32_t top, uint32_t topAlpha, uint32_t constAlpha, uint32_t bottom,
                                    uint32_t bias) {
    return min_u32((top * constAlpha * 255 + (65025 - topAlpha * constAlpha) * bottom + bias) / 65025, 255);
}

static inline float const_blend_f(float top, float topAlpha, float constAlpha, float bottom, bool fused) {
    if (fused)
        return fmaf(fmaf(-topAlpha, bottom, top), constAlpha, bottom);
    return bottom + (top - topAlpha * bottom) * constAlpha;
}

vImage_Error vImagePremultipliedConstAlphaBlend_Planar8(const vImage_Buffer *srcTop, Pixel_8 constAlpha,
                                                        const vImage_Buffer *srcTopAlpha,
                                                        const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                        vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++)
            d[x] = const_blend_8(t[x], ta[x], constAlpha, b[x], 127 * 255);
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedConstAlphaBlend_PlanarF(const vImage_Buffer *srcTop, Pixel_F constAlpha,
                                                        const vImage_Buffer *srcTopAlpha,
                                                        const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                        vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width; x++)
            d[x] = const_blend_f(t[x], ta[x], constAlpha, b[x], x < body);
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedConstAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, Pixel_8 constAlpha,
                                                         const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                         vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width; x++, t += 4, b += 4, d += 4) {
            uint32_t a = t[0], bias = x < body ? 0 : 127 * 255;
            for (int c = 0; c < 4; c++)
                d[c] = const_blend_8(t[c], a, constAlpha, b[c], bias);
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedConstAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, Pixel_F constAlpha,
                                                         const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                                                         vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width; x++, t += 4, b += 4, d += 4) {
            float a = t[0];
            for (int c = 0; c < 4; c++)
                d[c] = const_blend_f(t[c], a, constAlpha, b[c], x < body);
        }
    }
    return kvImageNoError;
}

// ---- unpremultiplied over premultiplied

vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_Planar8(const vImage_Buffer *srcTop,
                                                                      const vImage_Buffer *srcTopAlpha,
                                                                      const vImage_Buffer *srcBottom,
                                                                      const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++)
            d[x] = div255(t[x] * ta[x] + (255 - ta[x]) * b[x]);
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_PlanarF(const vImage_Buffer *srcTop,
                                                                      const vImage_Buffer *srcTopAlpha,
                                                                      const vImage_Buffer *srcBottom,
                                                                      const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcTopAlpha, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *ta = row(srcTopAlpha, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++)
            d[x] = fmaf(t[x], ta[x], fmaf(-ta[x], b[x], b[x]));
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGB8888(const vImage_Buffer *srcTop,
                                                                       const vImage_Buffer *srcBottom,
                                                                       const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            uint32_t a = t[0];
            for (int c = 0; c < 4; c++)
                d[c] = div255((c ? t[c] : 255) * a + (255 - a) * b[c]);
        }
    }
    return kvImageNoError;
}

vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGBFFFF(const vImage_Buffer *srcTop,
                                                                       const vImage_Buffer *srcBottom,
                                                                       const vImage_Buffer *dest, vImage_Flags flags) {
    CHECK_SOURCES(IGNORES_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const float *t = row(srcTop, y), *b = row(srcBottom, y);
        float *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            float a = t[0];
            d[0] = a + fmaf(-a, b[0], b[0]);
            for (int c = 1; c < 4; c++)
                d[c] = fmaf(t[c], a, fmaf(-a, b[c], b[c]));
        }
    }
    return kvImageNoError;
}

// ---- premultiplied over, with the top channels reordered

// alphaIndex is the destination's: 0 for ARGB, 3 for RGBA.
static vImage_Error blend_with_permute(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                       const vImage_Buffer *dest, const uint8_t permuteMap[4],
                                       bool makeDestAlphaOpaque, vImage_Flags flags, int alphaIndex) {
    if (!permuteMap)
        return kvImageNullPointerArgument;
    CHECK_SOURCES(PERMUTE_FLAGS, srcTop, srcBottom);
    uint8_t from[4];
    for (int c = 0; c < 4; c++) {
        if (permuteMap[c] > 3)
            return kvImageInvalidParameter;
        from[c] = permuteMap[alphaIndex ? (c + 1) % 4 : c];
    }
    vImagePixelCount width = dest->width, body = width - width % 4;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < width;) {
            int count = x < body ? 4 : 1;
            uint32_t anyAlpha = 0;
            for (int i = 0; i < count; i++)
                anyAlpha |= t[4 * i + permuteMap[0]];
            for (int i = 0; i < count; i++, x++, t += 4, b += 4, d += 4) {
                uint32_t a = t[permuteMap[0]];
                uint8_t out[4];
                for (int c = 0; c < 4; c++)
                    out[c] = anyAlpha ? min_u32(t[from[c]] + div255((255 - a) * b[c]), 255) : b[c];
                if (makeDestAlphaOpaque)
                    out[alphaIndex] = 255;
                memcpy(d, out, 4);
            }
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlendWithPermute_ARGB8888(const vImage_Buffer *srcTop,
                                                               const vImage_Buffer *srcBottom,
                                                               const vImage_Buffer *dest,
                                                               const uint8_t permuteMap[4],
                                                               bool makeDestAlphaOpaque, vImage_Flags flags) {
    return blend_with_permute(srcTop, srcBottom, dest, permuteMap, makeDestAlphaOpaque, flags, 0);
}

vImage_Error vImagePremultipliedAlphaBlendWithPermute_RGBA8888(const vImage_Buffer *srcTop,
                                                               const vImage_Buffer *srcBottom,
                                                               const vImage_Buffer *dest,
                                                               const uint8_t permuteMap[4],
                                                               bool makeDestAlphaOpaque, vImage_Flags flags) {
    return blend_with_permute(srcTop, srcBottom, dest, permuteMap, makeDestAlphaOpaque, flags, 3);
}

// ---- premultiplied RGBA with the SVG feBlend modes

typedef enum { MULTIPLY, SCREEN, DARKEN, LIGHTEN } Mode;

static inline uint32_t max_u32(uint32_t a, uint32_t b) {
    return a > b ? a : b;
}

static vImage_Error blend_mode(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest,
                               vImage_Flags flags, Mode mode) {
    CHECK_SOURCES(MODE_FLAGS, srcTop, srcBottom);
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *t = row(srcTop, y), *b = row(srcBottom, y);
        uint8_t *d = row(dest, y);
        for (vImagePixelCount x = 0; x < dest->width; x++, t += 4, b += 4, d += 4) {
            uint32_t a = t[3], ba = b[3];
            for (int c = 0; c < 3; c++) {
                uint32_t ct = min_u32(t[c], a), cb = min_u32(b[c], ba), v;
                if (mode == MULTIPLY) {
                    v = div255((255 - a) * cb + (255 - ba) * ct + ct * cb);
                } else if (mode == SCREEN) {
                    v = ct + cb - div255(ct * cb);
                } else {
                    uint32_t over = ct + div255((255 - a) * cb), under = cb + div255((255 - ba) * ct);
                    v = mode == DARKEN ? min_u32(over, under) : max_u32(over, under);
                }
                d[c] = min_u32(v, 255);
            }
            d[3] = min_u32(a + div255((255 - a) * ba), 255);
        }
    }
    return kvImageNoError;
}

vImage_Error vImagePremultipliedAlphaBlendMultiply_RGBA8888(const vImage_Buffer *srcTop,
                                                            const vImage_Buffer *srcBottom,
                                                            const vImage_Buffer *dest, vImage_Flags flags) {
    return blend_mode(srcTop, srcBottom, dest, flags, MULTIPLY);
}

vImage_Error vImagePremultipliedAlphaBlendScreen_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                          const vImage_Buffer *dest, vImage_Flags flags) {
    return blend_mode(srcTop, srcBottom, dest, flags, SCREEN);
}

vImage_Error vImagePremultipliedAlphaBlendDarken_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                          const vImage_Buffer *dest, vImage_Flags flags) {
    return blend_mode(srcTop, srcBottom, dest, flags, DARKEN);
}

vImage_Error vImagePremultipliedAlphaBlendLighten_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                           const vImage_Buffer *dest, vImage_Flags flags) {
    return blend_mode(srcTop, srcBottom, dest, flags, LIGHTEN);
}
