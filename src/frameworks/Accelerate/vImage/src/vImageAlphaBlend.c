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

// Alpha blending, as declared in the SDK's vImage Alpha.h. The arithmetic, the flags and the errors follow guest probe
// G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library
// crashes on NULL, the error is kvImageNullPointerArgument.
//
// Where Apple differs from the header, this follows Apple:
// - the float premultiplied blends are fused;
// - PremultipliedAlphaBlend_Planar8 keeps the low 8 bits, without saturating, in the last width % 16 pixels of a row;
// - PremultipliedConstAlphaBlend_ARGB8888 rounds down, except in the last width % 4 pixels of a row;
// - PremultipliedConstAlphaBlend_PlanarF and ARGBFFFF are fused, except in the last width % 4 pixels of a row.
//
// Inferred, not settled by the probe:
// - that the size check covers every source buffer (the probe shrank the first one only, or all of them together);
// - a NULL argument or NULL data with other faults.
// When two operands are NaN, which payload and sign come back is the compiler's choice (C does not define it), so they
// can differ from Apple's on any architecture. Which results are NaN does not.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

#define IGNORES_FLAGS (~(vImage_Flags)0)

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
