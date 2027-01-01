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
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_flatten.c.
// Flatten against a background colour and clip, as declared in the SDK's vImage Conversion.h. The arithmetic, the
// flags and the errors follow guest probe G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is
// assumed to match). Where Apple's library crashes on NULL, the error is kvImageNullPointerArgument.
//
// Where Apple differs from the header's formulas, this follows Apple:
// - the functions with a 3-channel destination limit a premultiplied colour to its alpha;
// - the 16Q12 results keep their low 16 bits, they are not saturated;
// - the float results are fused in some pixels of a row and not in others;
// - Clip_PlanarF of 8 or more pixels per row follows Arm FMIN and FMAX: -0 is below +0, a NaN pixel stays a NaN
//   (quieted) and a NaN limit propagates; a narrower one follows the header's comparisons.
//
// Inferred, not settled by the probe:
// - the choice of the fused 4-channel float path by the source width: one case had a source wider than 16 pixels and
//   a narrower destination, so the width could also be the source's row bytes;
// - the choice of the clip path by the destination width (source and destination were both narrow or both wide);
// - NaN limits in rows under 8 pixels: the probe gave them wider rows only;
// - a NULL background or NULL data with other faults, and kvImageGetTempBufferSize with other faults.
// When two operands are NaN, which payload comes back is the compiler's choice (C does not define it), so it can
// differ from Apple's on any architecture. Which results are NaN does not.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "vImageInternal.h"

#pragma STDC FP_CONTRACT OFF

typedef enum { TYPE_8, TYPE_16U, TYPE_16Q12, TYPE_F } Type;
// The source channels of a destination pixel.
typedef enum { KEEP_ALPHA_FIRST, KEEP_ALPHA_LAST, RGB_OF_ARGB, RGB_OF_RGBA, RGB_OF_BGRA } Layout;
// Which of the three float formulas a pixel takes: x + t rounded twice, x + t fused, or as compiled from the header.
typedef enum { PLAIN, FUSED, SCALAR } Rounding;

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_flatten.c.
// Errors in Apple's order. *work is set when there are pixels to write.
static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags,
                          vImage_Flags allowed, bool flagsBeforeEmpty, bool *work) {
    *work = false;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    const bool empty = dest->width == 0 || dest->height == 0;
    if (empty && !flagsBeforeEmpty)
        return kvImageNoError;
    if (flags & ~allowed)
        return kvImageUnknownFlagsBit;
    if (empty || (flags & kvImageGetTempBufferSize))
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    *work = true;
    return kvImageNoError;
}

// Arm FMIN and FMAX, not fminf and fmaxf: a NaN wins over a number, and -0 is smaller than +0.
static inline float minimum(float x, float y) {
    if (x != x || y != y)
        return x + y;
    if (x == y)
        return signbit(x) ? x : y;
    return x < y ? x : y;
}

static inline float maximum(float x, float y) {
    if (x != x || y != y)
        return x + y;
    if (x == y)
        return signbit(x) ? y : x;
    return x > y ? x : y;
}

static inline float float_colour(float c, float a, float b, bool premultiplied, Rounding rounding) {
    if (rounding == SCALAR && !premultiplied)
        return fmaf(c, a, (1 - a) * b);
    const float x = premultiplied ? c : c * a;
    return rounding == PLAIN ? x + (1 - a) * b : fmaf(1 - a, b, x);
}

// One colour channel of the integer types; c, a and b are the raw bits of the elements.
static inline uint32_t integer_colour(Type type, uint32_t c, uint32_t a, uint32_t b, bool premultiplied) {
    if (type == TYPE_16Q12) {
        const int64_t alpha = (int16_t)a < 0 ? 0 : (int16_t)a > 4096 ? 4096 : (int16_t)a;
        const int64_t sum = (int16_t)c * (premultiplied ? 4096 : alpha) + (4096 - alpha) * (int16_t)b;
        return (uint16_t)((sum + 2048) >> 12);
    }
    const uint64_t one = type == TYPE_8 ? 0xff : 0xffff;
    const uint64_t value = (c * (premultiplied ? one : a) + (one - a) * b + one / 2) / one;
    return value < one ? (uint32_t)value : (uint32_t)one;
}

// Each pixel is read before it is written, so dest may be src.
static inline __attribute__((always_inline)) vImage_Error flatten(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                                  const void *background, bool premultiplied,
                                                                  vImage_Flags flags, Type type, Layout layout) {
    const bool rgb = layout >= RGB_OF_ARGB;
    const vImage_Flags allowed = kvImageDoNotTile | (rgb ? 0 : kvImageGetTempBufferSize);
    bool work;
    if (!background)
        return kvImageNullPointerArgument;
    const vImage_Error error = check(src, dest, flags, allowed, type == TYPE_16Q12, &work);
    if (!work)
        return error;

    const size_t size = type == TYPE_8 ? 1 : type == TYPE_F ? 4 : 2;
    const unsigned channels = rgb ? 3 : 4;
    const unsigned alphaAt = layout == KEEP_ALPHA_FIRST || layout == RGB_OF_ARGB ? 0 : 3;
    const uint32_t one = type == TYPE_8 ? 0xff : type == TYPE_16U ? 0xffff : 4096;
    // Raw elements, so that a signalling NaN is not changed by a conversion.
    uint32_t back[4] = { 0 };
    for (unsigned c = 0; c < 4; c++)
        memcpy(VI_LOW_BYTES(back[c], size), (const uint8_t *)background + c * size, size);

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            Rounding rounding;
            if (rgb)
                rounding = x < dest->width - dest->width % 4 ? FUSED : SCALAR;
            else
                rounding = src->width > 16 ? PLAIN : SCALAR;

            uint32_t pixel[4] = { 0 }, result[4] = { 0 };
            for (unsigned c = 0; c < 4; c++)
                memcpy(VI_LOW_BYTES(pixel[c], size), in + (x * 4 + c) * size, size);
            const uint32_t a = pixel[alphaAt];
            float alpha = 0;
            if (type == TYPE_F)
                memcpy(&alpha, &a, sizeof(alpha));

            for (unsigned k = 0; k < channels; k++) {
                const unsigned c = layout == RGB_OF_ARGB ? k + 1 : layout == RGB_OF_BGRA ? 2 - k : k;
                const bool isAlpha = !rgb && c == alphaAt;
                if (type == TYPE_F) {
                    float colour, b, value;
                    memcpy(&colour, &pixel[c], sizeof(colour));
                    memcpy(&b, &back[c], sizeof(b));
                    if (isAlpha) {
                        value = rounding == PLAIN ? alpha + (1 - alpha) * b : fmaf(1 - alpha, b, alpha);
                    } else {
                        if (rgb && premultiplied)
                            colour = minimum(colour, alpha);
                        value = float_colour(colour, alpha, b, premultiplied, rounding);
                    }
                    memcpy(&result[k], &value, sizeof(value));
                } else if (isAlpha) {
                    // The non-premultiplied formula with a colour of 1.
                    result[k] = integer_colour(type, one, a, back[c], false);
                } else {
                    const uint32_t colour = rgb && premultiplied && pixel[c] > a ? a : pixel[c];
                    result[k] = integer_colour(type, colour, a, back[c], premultiplied);
                }
            }
            for (unsigned k = 0; k < channels; k++)
                memcpy(out + (x * channels + k) * size, VI_LOW_BYTES(result[k], size), size);
        }
    }
    return kvImageNoError;
}

#define FLATTEN(name, element, type, layout) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, const element background, \
                      bool isImagePremultiplied, vImage_Flags flags) { \
        return flatten(src, dest, background, isImagePremultiplied, flags, type, layout); \
    }

FLATTEN(vImageFlatten_ARGB8888, Pixel_8888, TYPE_8, KEEP_ALPHA_FIRST)
FLATTEN(vImageFlatten_RGBA8888, Pixel_8888, TYPE_8, KEEP_ALPHA_LAST)
FLATTEN(vImageFlatten_ARGB16U, Pixel_ARGB_16U, TYPE_16U, KEEP_ALPHA_FIRST)
FLATTEN(vImageFlatten_RGBA16U, Pixel_ARGB_16U, TYPE_16U, KEEP_ALPHA_LAST)
FLATTEN(vImageFlatten_ARGB16Q12, Pixel_ARGB_16S, TYPE_16Q12, KEEP_ALPHA_FIRST)
FLATTEN(vImageFlatten_RGBA16Q12, Pixel_ARGB_16S, TYPE_16Q12, KEEP_ALPHA_LAST)
FLATTEN(vImageFlatten_ARGBFFFF, Pixel_FFFF, TYPE_F, KEEP_ALPHA_FIRST)
FLATTEN(vImageFlatten_RGBAFFFF, Pixel_FFFF, TYPE_F, KEEP_ALPHA_LAST)
FLATTEN(vImageFlatten_ARGB8888ToRGB888, Pixel_8888, TYPE_8, RGB_OF_ARGB)
FLATTEN(vImageFlatten_RGBA8888ToRGB888, Pixel_8888, TYPE_8, RGB_OF_RGBA)
FLATTEN(vImageFlatten_BGRA8888ToRGB888, Pixel_8888, TYPE_8, RGB_OF_BGRA)
FLATTEN(vImageFlatten_ARGBFFFFToRGBFFF, Pixel_FFFF, TYPE_F, RGB_OF_ARGB)
FLATTEN(vImageFlatten_RGBAFFFFToRGBFFF, Pixel_FFFF, TYPE_F, RGB_OF_RGBA)
FLATTEN(vImageFlatten_BGRAFFFFToRGBFFF, Pixel_FFFF, TYPE_F, RGB_OF_BGRA)

vImage_Error vImageClip_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat,
                                Pixel_F minFloat, vImage_Flags flags) {
    const vImage_Flags allowed = kvImageDoNotTile | kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole;
    bool work;
    const vImage_Error error = check(src, dest, flags, allowed, true, &work);
    if (!work)
        return error;

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            float value;
            memcpy(&value, in + x * sizeof(value), sizeof(value));
            if (dest->width >= 8) {
                value = maximum(minimum(value, maxFloat), minFloat);
            } else {
                if (value > maxFloat)
                    value = maxFloat;
                if (value < minFloat)
                    value = minFloat;
            }
            memcpy(out + x * sizeof(value), &value, sizeof(value));
        }
    }
    return kvImageNoError;
}
