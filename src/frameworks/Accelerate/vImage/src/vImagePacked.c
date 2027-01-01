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
// only (guest probe G-XM50). Tests of this file: tests/src/vimage_packed_formats.c.
// Conversions between planar, interleaved and 16-bit packed pixels, as described in the SDK's vImage Conversion.h.
// What the header leaves open follows guest probe G-XM50 (Apple's library called in a Darling guest, arm64 only;
// x86_64 is assumed to match). Where Apple's library crashes on NULL, the error is kvImageNullPointerArgument.
// Where it writes past a destination smaller than the source, only the destination's pixels are written.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include "vImageInternal.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// ---- argument checks

// How a function treats its arguments. Without FLAGS_CHECKED any flags are accepted, kvImageGetTempBufferSize included.
enum {
    FLAGS_CHECKED      = 1 << 0,  // only kvImageDoNotTile and kvImageGetTempBufferSize
    SIZE_QUERY_WINS    = 1 << 1,  // kvImageGetTempBufferSize is answered despite unknown flags
    DIAGNOSTICS_FLAG   = 1 << 2,  // kvImagePrintDiagnosticsToConsole is accepted too
    EMPTY_BEFORE_FLAGS = 1 << 3,
    SAME_SIZE_DESTS    = 1 << 4,  // destinations that differ in size are kvImageBufferSizeMismatch
    SOURCE_SIZED       = 1 << 5,  // the source gives the size; the first destination is not looked at
    EMPTY_NO_SOURCE    = 1 << 6,  // nothing to write: a NULL source is not reported
    DITHER_FIRST       = 1 << 7,  // a bad dither is reported even when there is nothing to do
};

static bool is_empty(const vImage_Buffer *buf) {
    return !buf->width || !buf->height;
}

// NULL structures, then sizes, then flags. NULL data is left to has_data, after the empty case. rowBytes is not checked.
static vImage_Error check(const vImage_Buffer *const src[], unsigned nsrc, const vImage_Buffer *const dst[],
                          unsigned ndst, unsigned rules, vImage_Flags flags) {
    unsigned first = (rules & SOURCE_SIZED) ? 1 : 0;
    for (unsigned d = first; d < ndst; d++) {
        if (!dst[d])
            return kvImageNullPointerArgument;
        if ((rules & SAME_SIZE_DESTS) && (dst[d]->width != dst[0]->width || dst[d]->height != dst[0]->height))
            return kvImageBufferSizeMismatch;
    }
    if ((rules & EMPTY_NO_SOURCE) && !src[0] && is_empty(dst[0]))
        return kvImageNoError;
    for (unsigned s = 0; s < nsrc; s++) {
        if (!src[s])
            return kvImageNullPointerArgument;
        for (unsigned d = first; d < ndst; d++) {
            if (dst[d]->width > src[s]->width || dst[d]->height > src[s]->height)
                return kvImageRoiLargerThanInputBuffer;
        }
    }
    if ((rules & EMPTY_BEFORE_FLAGS) && is_empty((rules & SOURCE_SIZED) ? src[0] : dst[0]))
        return kvImageNoError;
    if (rules & FLAGS_CHECKED) {
        vImage_Flags known = kvImageDoNotTile | kvImageGetTempBufferSize;
        if (rules & DIAGNOSTICS_FLAG)
            known |= kvImagePrintDiagnosticsToConsole;
        if ((flags & ~known) && !((rules & SIZE_QUERY_WINS) && (flags & kvImageGetTempBufferSize)))
            return kvImageUnknownFlagsBit;
    }
    return kvImageNoError;
}

static bool has_data(const vImage_Buffer *const buf[], unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        if (!buf[i] || !buf[i]->data)
            return false;
    }
    return true;
}

// ---- pixel formats

enum { A, R, G, B, CHANNELS };

// One buffer's pixel: an integer of `bytes` bytes, host-endian for the 16-bit formats (as the header says) and with the
// first channel in the first byte for the others. A channel of width 0 is not in it.
typedef struct {
    uint8_t bytes;
    uint8_t shift[CHANNELS], width[CHANNELS];
} Format;

static const Format planeA   = { 1, { 0 }, { 8 } };
static const Format planeR   = { 1, { 0 }, { 0, 8 } };
static const Format planeG   = { 1, { 0 }, { 0, 0, 8 } };
static const Format planeB   = { 1, { 0 }, { 0, 0, 0, 8 } };
static const Format argb8888 = { 4, { 0, 8, 16, 24 }, { 8, 8, 8, 8 } };
static const Format rgba8888 = { 4, { 24, 0, 8, 16 }, { 8, 8, 8, 8 } };
static const Format bgra8888 = { 4, { 24, 16, 8, 0 }, { 8, 8, 8, 8 } };
static const Format xrgb8888 = { 4, { 0, 8, 16, 24 }, { 0, 8, 8, 8 } };
static const Format bgrx8888 = { 4, { 0, 16, 8, 0 }, { 0, 8, 8, 8 } };
static const Format rgb888   = { 3, { 0, 0, 8, 16 }, { 0, 8, 8, 8 } };

// The 8x8 Bayer matrix, the noise of the ordered dithers.
static const uint8_t bayer[8][8] = {
    {  0, 32,  8, 40,  2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 },
    { 12, 44,  4, 36, 14, 46,  6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
    {  3, 35, 11, 43,  1, 33,  9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 },
    { 15, 47,  7, 39, 13, 45,  5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 },
};

// The position in the pixel's integer of its byte i in memory.
static inline unsigned byte_shift(const Format *f, unsigned i) {
    return 8 * (f->bytes == 2 && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? 1 - i : i);
}

// ---- the general conversion

typedef struct {
    const vImage_Buffer *src[CHANNELS];
    const Format *in[CHANNELS];
    const vImage_Buffer *dst[CHANNELS];
    const Format *out[CHANNELS];
    uint8_t alpha;     // the alpha of a source without one
    bool premultiply;
    int dither;        // the caller's ordered dither, or 0 to round to nearest
    bool bad_dither;
} Conversion;

// Gaussian noise with a standard deviation of 1/8 step, in 128ths, by Bayer rank: ranks 0 to 31, the others mirror them.
// It leaves round-to-nearest -11% to +8% as often as Apple's default noise does in G-XM50, depending on the function.
static const uint8_t gaussian[32] = {
    25, 32, 36, 38, 40, 42, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53,
    54, 54, 55, 56, 57, 57, 58, 59, 59, 60, 61, 61, 62, 62, 63, 64,
};

// The noise an ordered dither adds to a pixel before rounding down, in 128ths of a step. Uniform noise leaves
// round-to-nearest 8% to 13% more often than Apple's does (measured on #4673; on the 1, 2 and 4 bit packing 9%, 15%
// and 11%).
VI_PRIVATE unsigned dither_noise(int dither, vImagePixelCount x, vImagePixelCount y) {
    unsigned rank = bayer[y & 7][x & 7];
    if ((dither & kvImageConvert_OrderedNoiseShapeMask) == kvImageConvert_OrderedUniformBlue)
        return 2 * rank + 1;
    return rank < 32 ? gaussian[rank] : 128 - gaussian[63 - rank];
}

static unsigned planes(const Format *const format[]) {
    unsigned n = 0;
    while (n < CHANNELS && format[n])
        n++;
    return n;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM50). Tests of this file: tests/src/vimage_packed_formats.c.
// Channel values are rescaled as (v * newMax + oldMax / 2) / oldMax. A dither replaces the rounding term with noise,
// which gives the value below or above and keeps exact values. Apple's noise pattern is not reproduced. A pixel is
// read from every source before any destination is written.
static void convert_pixels(const Conversion *c, const vImage_Buffer *region, unsigned nsrc, unsigned ndst) {
    uint8_t width[CHANNELS] = { 8, 8, 8, 8 };
    for (unsigned s = 0; s < nsrc; s++) {
        for (unsigned ch = 0; ch < CHANNELS; ch++) {
            if (c->in[s]->width[ch])
                width[ch] = c->in[s]->width[ch];
        }
    }
    for (vImagePixelCount y = 0; y < region->height; y++) {
        for (vImagePixelCount x = 0; x < region->width; x++) {
            uint32_t v[CHANNELS] = { c->alpha };
            for (unsigned s = 0; s < nsrc; s++) {
                const Format *f = c->in[s];
                const uint8_t *p = (const uint8_t *)c->src[s]->data + y * c->src[s]->rowBytes + x * f->bytes;
                uint32_t word = 0;
                for (unsigned i = 0; i < f->bytes; i++)
                    word |= (uint32_t)p[i] << byte_shift(f, i);
                for (unsigned ch = 0; ch < CHANNELS; ch++) {
                    if (f->width[ch])
                        v[ch] = (word >> f->shift[ch]) & ((1u << f->width[ch]) - 1);
                }
            }
            if (c->premultiply) {
                for (unsigned ch = R; ch < CHANNELS; ch++)
                    v[ch] = (v[ch] * v[A] + 127) / 255;
            }
            for (unsigned d = 0; d < ndst; d++) {
                const Format *f = c->out[d];
                const vImage_Buffer *dest = c->dst[d];
                if (x >= dest->width || y >= dest->height)
                    continue;
                uint32_t word = 0;
                for (unsigned ch = 0; ch < CHANNELS; ch++) {
                    if (!f->width[ch])
                        continue;
                    uint32_t value = v[ch];
                    if (f->width[ch] != width[ch]) {
                        uint32_t from = (1u << width[ch]) - 1, to = (1u << f->width[ch]) - 1;
                        uint32_t noise = c->dither ? dither_noise(c->dither, x, y) * from / 128 : from / 2;
                        value = (value * to + noise) / from;
                    }
                    word |= value << f->shift[ch];
                }
                uint8_t *p = (uint8_t *)dest->data + y * dest->rowBytes + x * f->bytes;
                for (unsigned i = 0; i < f->bytes; i++)
                    p[i] = (uint8_t)(word >> byte_shift(f, i));
            }
        }
    }
}

static vImage_Error convert(const Conversion *c, unsigned rules, vImage_Flags flags) {
    unsigned nsrc = planes(c->in), ndst = planes(c->out);
    vImage_Error error = check(c->src, nsrc, c->dst, ndst, rules, flags);
    if (error)
        return error;
    if (c->bad_dither && (rules & DITHER_FIRST))
        return kvImageInvalidParameter;
    if ((rules & FLAGS_CHECKED) && (flags & kvImageGetTempBufferSize))
        return kvImageNoError;
    // check has returned an error for every NULL structure that is read here, except an empty conversion without source
    const vImage_Buffer *region = (rules & SOURCE_SIZED) ? c->src[0] : c->dst[0];
    if (is_empty(region))
        return kvImageNoError;
    if (c->bad_dither)
        return kvImageInvalidParameter;
    if (!has_data(c->src, nsrc) || !has_data(c->dst, ndst))
        return kvImageNullPointerArgument;
    convert_pixels(c, region, nsrc, ndst);
    return kvImageNoError;
}

#define LIST(...) { __VA_ARGS__ }
// Runs convert with the sources and destinations given as LIST(buffers), LIST(formats).
#define CONVERT(rules, flags, src_, in_, dst_, out_, ...) \
    convert(&(Conversion){ .src = src_, .in = in_, .dst = dst_, .out = out_, __VA_ARGS__ }, rules, flags)

#define ONE_TO_ONE(name, in, out, rules) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) { \
        return CONVERT(rules, flags, LIST(src), LIST(&in), LIST(dest), LIST(&out), .alpha = 255); \
    }

#define TO_THREE_PLANES(name, in, p0, p1, p2, rules) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *d0, const vImage_Buffer *d1, \
                      const vImage_Buffer *d2, vImage_Flags flags) { \
        return CONVERT(rules, flags, LIST(src), LIST(&in), LIST(d0, d1, d2), LIST(&p0, &p1, &p2)); \
    }

#define TO_FOUR_PLANES(name, in, rules) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *destA, const vImage_Buffer *destR, \
                      const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags) { \
        return CONVERT(rules, flags, LIST(src), LIST(&in), LIST(destA, destR, destG, destB), \
                       LIST(&planeA, &planeR, &planeG, &planeB)); \
    }

#define THREE_PLANES_TO_ONE(name, p0, p1, p2, out) \
    vImage_Error name(const vImage_Buffer *s0, const vImage_Buffer *s1, const vImage_Buffer *s2, \
                      const vImage_Buffer *dest, vImage_Flags flags) { \
        return CONVERT(0, flags, LIST(s0, s1, s2), LIST(&p0, &p1, &p2), LIST(dest), LIST(&out), .alpha = 255); \
    }

#define FOUR_PLANES_TO_ONE(name, out, rules) \
    vImage_Error name(const vImage_Buffer *srcA, const vImage_Buffer *srcR, const vImage_Buffer *srcG, \
                      const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags) { \
        return CONVERT(rules, flags, LIST(srcA, srcR, srcG, srcB), LIST(&planeA, &planeR, &planeG, &planeB), \
                       LIST(dest), LIST(&out)); \
    }

// A NULL aSrc means the constant alpha.
#define RGB888_TO_8888(name, out) \
    vImage_Error name(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_8 alpha, \
                      const vImage_Buffer *dest, bool premultiply, vImage_Flags flags) { \
        return CONVERT(0, flags, LIST(rgbSrc, aSrc), LIST(&rgb888, aSrc ? &planeA : NULL), LIST(dest), LIST(&out), \
                       .alpha = alpha, .premultiply = premultiply); \
    }

// ---- planar, 888 and 8888

TO_FOUR_PLANES(vImageConvert_ARGB8888toPlanar8, argb8888,
               FLAGS_CHECKED | SIZE_QUERY_WINS | EMPTY_BEFORE_FLAGS | SOURCE_SIZED)
TO_THREE_PLANES(vImageConvert_BGRX8888ToPlanar8, bgrx8888, planeB, planeG, planeR,
                FLAGS_CHECKED | SIZE_QUERY_WINS | SAME_SIZE_DESTS)
TO_THREE_PLANES(vImageConvert_XRGB8888ToPlanar8, xrgb8888, planeR, planeG, planeB,
                FLAGS_CHECKED | SIZE_QUERY_WINS | SAME_SIZE_DESTS)
TO_THREE_PLANES(vImageConvert_RGB888toPlanar8, rgb888, planeR, planeG, planeB, SAME_SIZE_DESTS | EMPTY_NO_SOURCE)

FOUR_PLANES_TO_ONE(vImageConvert_Planar8toARGB8888, argb8888, FLAGS_CHECKED | SIZE_QUERY_WINS | EMPTY_BEFORE_FLAGS)
THREE_PLANES_TO_ONE(vImageConvert_Planar8toRGB888, planeR, planeG, planeB, rgb888)

vImage_Error vImageConvert_Planar8ToXRGB8888(Pixel_8 alpha, const vImage_Buffer *red, const vImage_Buffer *green,
                                             const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    return CONVERT(0, flags, LIST(red, green, blue), LIST(&planeR, &planeG, &planeB), LIST(dest), LIST(&argb8888),
                   .alpha = alpha);
}

vImage_Error vImageConvert_Planar8ToBGRX8888(const vImage_Buffer *blue, const vImage_Buffer *green,
                                             const vImage_Buffer *red, Pixel_8 alpha, const vImage_Buffer *dest,
                                             vImage_Flags flags) {
    // red first: with several bad arguments, that decides the error
    return CONVERT(0, flags, LIST(red, green, blue), LIST(&planeR, &planeG, &planeB), LIST(dest), LIST(&bgra8888),
                   .alpha = alpha);
}

RGB888_TO_8888(vImageConvert_RGB888toARGB8888, argb8888)
RGB888_TO_8888(vImageConvert_RGB888toRGBA8888, rgba8888)
RGB888_TO_8888(vImageConvert_RGB888toBGRA8888, bgra8888)

ONE_TO_ONE(vImageConvert_ARGB8888toRGB888, argb8888, rgb888, 0)
ONE_TO_ONE(vImageConvert_RGBA8888toRGB888, rgba8888, rgb888, 0)
ONE_TO_ONE(vImageConvert_BGRA8888toRGB888, bgra8888, rgb888, 0)

// ---- 16-bit packed

// The low 28 bits of a dither name the method; the high four shape the noise.
static int dither_method(int dither) {
    return dither & 0x0fffffff;
}

static const Format argb1555 = { 2, { 15, 10, 5, 0 }, { 1, 5, 5, 5 } };
static const Format rgba5551 = { 2, { 0, 11, 6, 1 }, { 1, 5, 5, 5 } };
static const Format rgb565   = { 2, { 0, 11, 5, 0 }, { 0, 5, 6, 5 } };

TO_FOUR_PLANES(vImageConvert_ARGB1555toPlanar8, argb1555, SAME_SIZE_DESTS)
TO_THREE_PLANES(vImageConvert_RGB565toPlanar8, rgb565, planeR, planeG, planeB, SAME_SIZE_DESTS)
FOUR_PLANES_TO_ONE(vImageConvert_Planar8toARGB1555, argb1555, 0)
THREE_PLANES_TO_ONE(vImageConvert_Planar8toRGB565, planeR, planeG, planeB, rgb565)

ONE_TO_ONE(vImageConvert_ARGB8888toRGB565, argb8888, rgb565, 0)
ONE_TO_ONE(vImageConvert_RGBA8888toRGBA5551, rgba8888, rgba5551, 0)
ONE_TO_ONE(vImageConvert_ARGB1555toRGB565, argb1555, rgb565, FLAGS_CHECKED)
ONE_TO_ONE(vImageConvert_RGBA5551toRGB565, rgba5551, rgb565, FLAGS_CHECKED)
ONE_TO_ONE(vImageConvert_RGB565toRGB888, rgb565, rgb888, FLAGS_CHECKED)
ONE_TO_ONE(vImageConvert_RGBA5551toRGBA8888, rgba5551, rgba8888, FLAGS_CHECKED)

vImage_Error vImageConvert_RGB565toRGBA8888(Pixel_8 alpha, const vImage_Buffer *src, const vImage_Buffer *dest,
                                            vImage_Flags flags) {
    return CONVERT(FLAGS_CHECKED, flags, LIST(src), LIST(&rgb565), LIST(dest), LIST(&rgba8888),
                   .alpha = alpha);
}

// kvImageConvert_DitherNone or one of the two ordered methods.
#define RGB565_TO_5551(name, out) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, int dither, vImage_Flags flags) { \
        int method = dither_method(dither); \
        return CONVERT(FLAGS_CHECKED | DIAGNOSTICS_FLAG | DITHER_FIRST, flags, LIST(src), LIST(&rgb565), LIST(dest), \
                       LIST(&out), .alpha = 255, .dither = method != kvImageConvert_DitherNone ? dither : 0, \
                       .bad_dither = method < 0 || method > kvImageConvert_DitherOrderedReproducible); \
    }

RGB565_TO_5551(vImageConvert_RGB565toARGB1555, argb1555)
RGB565_TO_5551(vImageConvert_RGB565toRGBA5551, rgba5551)

// Only the ordered methods, no temp buffer (the size asked for is 0). Both methods give the same, repeatable, noise.
#define DITHERED(name, in, out) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, int dither, \
                      const vImage_Flags flags) { \
        int method = dither_method(dither); \
        return CONVERT(FLAGS_CHECKED, flags, LIST(src), LIST(&in), LIST(dest), LIST(&out), .alpha = 255, \
                       .dither = dither, .bad_dither = method != kvImageConvert_DitherOrdered && \
                                                     method != kvImageConvert_DitherOrderedReproducible); \
    }

DITHERED(vImageConvert_ARGB8888toRGB565_dithered, argb8888, rgb565)
DITHERED(vImageConvert_RGBA8888toRGB565_dithered, rgba8888, rgb565)
DITHERED(vImageConvert_BGRA8888toRGB565_dithered, bgra8888, rgb565)
DITHERED(vImageConvert_RGB888toRGB565_dithered, rgb888, rgb565)
DITHERED(vImageConvert_ARGB8888toARGB1555_dithered, argb8888, argb1555)
DITHERED(vImageConvert_RGBA8888toRGBA5551_dithered, rgba8888, rgba5551)

// ---- indexed

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM50). Tests of this file: tests/src/vimage_packed_formats.c.
// Sub-byte pixels start at the high bits of a byte. A row is expanded from its end, a source byte read once, which
// also works for the small in-place cases that Apple's library handles.
static vImage_Error from_indexed(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8 *colors,
                                 unsigned bits, vImage_Flags flags) {
    vImage_Error error = check(&src, 1, &dest, 1, FLAGS_CHECKED, flags);
    if (error || (flags & kvImageGetTempBufferSize) || is_empty(dest))
        return error;
    if (!src->data || !dest->data || !colors)
        return kvImageNullPointerArgument;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = dest->width; x > 0;) {
            unsigned packed = in[(x - 1) * bits / 8];
            do {
                --x;
                out[x] = colors[(packed >> (8 - bits - x * bits % 8)) & ((1u << bits) - 1)];
            } while (x % (8 / bits));
        }
    }
    return kvImageNoError;
}

// The colour closest to value, the lowest index on a tie.
static unsigned nearest(const Pixel_8 *colors, unsigned count, int value) {
    unsigned best = 0;
    for (unsigned i = 1; i < count; i++) {
        if (abs(value - colors[i]) < abs(value - colors[best]))
            best = i;
    }
    return best;
}

// Ordered dither: the closest colour below or the closest one above, by the noise (see dither_noise).
static unsigned ordered(const Pixel_8 *colors, unsigned count, int value, unsigned noise) {
    int below = -1, above = -1;
    for (unsigned i = 0; i < count; i++) {
        if (colors[i] <= value && (below < 0 || colors[i] > colors[below]))
            below = (int)i;
        if (colors[i] >= value && (above < 0 || colors[i] < colors[above]))
            above = (int)i;
    }
    if (below < 0 || above < 0 || colors[below] == colors[above])
        return nearest(colors, count, value);
    return (value - colors[below]) * 128 > (int)noise * (colors[above] - colors[below]) ? above : below;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM50). Tests of this file: tests/src/vimage_packed_formats.c.
// Fills an all-zero table from the image with the centres of equal ranges between its lowest and highest value. A
// dither then pins the end colours to those two and three times moves each other colour to the mean, rounded down, of
// the pixels nearest to it. That gives Apple's dithered tables for a full ramp; other images were not probed.
static void compute_colors(const vImage_Buffer *src, vImagePixelCount width, vImagePixelCount height,
                           Pixel_8 *colors, unsigned count, bool dithered) {
    size_t histogram[256] = { 0 };
    int low = 255, high = 0;
    for (vImagePixelCount y = 0; y < height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (vImagePixelCount x = 0; x < width; x++) {
            histogram[in[x]]++;
            low = in[x] < low ? in[x] : low;
            high = in[x] > high ? in[x] : high;
        }
    }
    for (unsigned i = 0; i < count; i++)
        colors[i] = (Pixel_8)(low + (high - low) * (2 * i + 1) / (2 * count));
    if (!dithered)
        return;
    colors[0] = (Pixel_8)low;
    colors[count - 1] = (Pixel_8)high;
    for (int pass = 0; pass < 3; pass++) {
        size_t sum[16] = { 0 }, pixels[16] = { 0 };
        for (int value = low; value <= high; value++) {
            unsigned i = nearest(colors, count, value);
            sum[i] += value * histogram[value];
            pixels[i] += histogram[value];
        }
        for (unsigned i = 1; i + 1 < count; i++) {
            if (pixels[i])
                colors[i] = (Pixel_8)(sum[i] / pixels[i]);
        }
    }
}

// Where an error diffusion dither sends a pixel's error, in sixteenths, dx pixels right and dy rows down.
typedef struct { int8_t dx, dy, share; } Diffusion;
static const Diffusion floydSteinberg[] = { { 1, 0, 7 }, { -1, 1, 3 }, { 0, 1, 5 }, { 1, 1, 1 } };
static const Diffusion atkinson[] = { { 1, 0, 2 }, { 2, 0, 2 }, { -1, 1, 2 }, { 0, 1, 2 }, { 1, 1, 2 }, { 0, 2, 2 } };

static vImage_Error to_indexed(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_8 *colors, unsigned bits,
                               int dither, vImage_Flags flags) {
    vImage_Error error = check(&src, 1, &dest, 1, FLAGS_CHECKED, flags);
    if (error || is_empty(dest))
        return error;
    int method = dither_method(dither);
    if (method < kvImageConvert_DitherNone || method > kvImageConvert_DitherAtkinson)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (!src->data || !dest->data || !colors)
        return kvImageNullPointerArgument;

    const Diffusion *kernel = NULL;
    unsigned taps = 0;
    if (method == kvImageConvert_DitherFloydSteinberg)
        kernel = floydSteinberg, taps = sizeof(floydSteinberg) / sizeof(*kernel);
    else if (method == kvImageConvert_DitherAtkinson)
        kernel = atkinson, taps = sizeof(atkinson) / sizeof(*kernel);

    // Errors of this row and the next two, with two spare pixels at each end.
    size_t stride = dest->width + 4;
    int *errors = NULL;
    if (kernel) {
        errors = calloc(3 * stride, sizeof(*errors));
        if (!errors)
            return kvImageMemoryAllocationError;
    }

    unsigned count = 1u << bits;
    static const Pixel_8 zeros[16];
    if (!memcmp(colors, zeros, count))
        compute_colors(src, dest->width, dest->height, colors, count, method != kvImageConvert_DitherNone);

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        unsigned byte = 0;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            int value = in[x];
            unsigned index;
            if (kernel) {
                // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
                // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
                // only (guest probe G-XM50). Tests of this file: tests/src/vimage_packed_formats.c.
                // value + error / 16, rounded half up and not clamped to a pixel's range: this gives Apple's Atkinson
                // results. The wide limit only keeps the error sums of a huge image in an int.
                value += (errors[y % 3 * stride + x + 2] + 8) >> 4;
                value = value < -0x10000 ? -0x10000 : value > 0x10000 ? 0x10000 : value;
                index = nearest(colors, count, value);
                for (unsigned t = 0; t < taps; t++)
                    errors[(y + kernel[t].dy) % 3 * stride + x + 2 + kernel[t].dx] +=
                        (value - colors[index]) * kernel[t].share;
            } else if (method != kvImageConvert_DitherNone) {
                index = ordered(colors, count, value, dither_noise(dither, x, y));
            } else {
                index = nearest(colors, count, value);
            }
            // Unused bits of a last, partial byte are 0.
            byte |= index << (8 - bits - x * bits % 8);
            if ((x + 1) * bits % 8 == 0 || x + 1 == dest->width) {
                out[x * bits / 8] = (uint8_t)byte;
                byte = 0;
            }
        }
        if (errors)
            memset(errors + y % 3 * stride, 0, stride * sizeof(*errors));
    }
    free(errors);
    return kvImageNoError;
}

#define INDEXED(bits, count) \
    vImage_Error vImageConvert_Indexed##bits##toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, \
                                                        const Pixel_8 colors[count], const vImage_Flags flags) { \
        return from_indexed(src, dest, colors, bits, flags); \
    } \
    vImage_Error vImageConvert_Planar8toIndexed##bits(const vImage_Buffer *src, const vImage_Buffer *dest, \
                                                      void *tempBuffer, Pixel_8 colors[count], int dither, \
                                                      const vImage_Flags flags) { \
        return to_indexed(src, dest, colors, bits, dither, flags); \
    }

INDEXED(1, 2)
INDEXED(2, 4)
INDEXED(4, 16)

// ---- chunky

// Flags are ignored and the planar buffers' sizes are not looked at: width and height say what is converted.
vImage_Error vImageConvert_ChunkyToPlanar8(const void *srcChannels[], const vImage_Buffer *destPlanarBuffers[],
                                           unsigned int channelCount, size_t srcStrideBytes, vImagePixelCount srcWidth,
                                           vImagePixelCount srcHeight, size_t srcRowBytes, vImage_Flags flags) {
    if (!srcWidth || !srcHeight || !channelCount)
        return kvImageNoError;
    if (!srcChannels || !destPlanarBuffers)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channelCount; c++) {
        if (!srcChannels[c] || !destPlanarBuffers[c] || !destPlanarBuffers[c]->data)
            return kvImageNullPointerArgument;
    }
    // A pixel's channels are read before any is written, so a plane may share the chunky memory. More than
    // GROUP channels are done in several passes.
    enum { GROUP = 16 };
    for (unsigned first = 0; first < channelCount; first += GROUP) {
        unsigned n = channelCount - first < GROUP ? channelCount - first : GROUP;
        for (vImagePixelCount y = 0; y < srcHeight; y++) {
            for (vImagePixelCount x = 0; x < srcWidth; x++) {
                uint8_t pixel[GROUP];
                for (unsigned c = 0; c < n; c++)
                    pixel[c] = ((const uint8_t *)srcChannels[first + c])[y * srcRowBytes + x * srcStrideBytes];
                for (unsigned c = 0; c < n; c++) {
                    const vImage_Buffer *plane = destPlanarBuffers[first + c];
                    ((uint8_t *)plane->data)[y * plane->rowBytes + x] = pixel[c];
                }
            }
        }
    }
    return kvImageNoError;
}

// One channel after the other, which decides the result when the channels of a pixel overlap.
static inline __attribute__((always_inline)) vImage_Error to_chunky(
    const vImage_Buffer *srcPlanarBuffers[], void *destChannels[], unsigned channelCount, size_t destStrideBytes,
    vImagePixelCount width, vImagePixelCount height, size_t destRowBytes, size_t size) {
    if (!width || !height || !channelCount)
        return kvImageNoError;
    if (!srcPlanarBuffers || !destChannels)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channelCount; c++) {
        if (!destChannels[c] || !srcPlanarBuffers[c] || !srcPlanarBuffers[c]->data)
            return kvImageNullPointerArgument;
    }
    for (unsigned c = 0; c < channelCount; c++) {
        const vImage_Buffer *plane = srcPlanarBuffers[c];
        for (vImagePixelCount y = 0; y < height; y++) {
            const uint8_t *in = (const uint8_t *)plane->data + y * plane->rowBytes;
            uint8_t *out = (uint8_t *)destChannels[c] + y * destRowBytes;
            for (vImagePixelCount x = 0; x < width; x++)
                memcpy(out + x * destStrideBytes, in + x * size, size);
        }
    }
    return kvImageNoError;
}

vImage_Error vImageConvert_PlanarToChunky8(const vImage_Buffer *srcPlanarBuffers[], void *destChannels[],
                                           unsigned int channelCount, size_t destStrideBytes,
                                           vImagePixelCount destWidth, vImagePixelCount destHeight,
                                           size_t destRowBytes, vImage_Flags flags) {
    return to_chunky(srcPlanarBuffers, destChannels, channelCount, destStrideBytes, destWidth, destHeight,
                     destRowBytes, sizeof(Pixel_8));
}

vImage_Error vImageConvert_PlanarToChunkyF(const vImage_Buffer *srcPlanarBuffers[], void *destChannels[],
                                           unsigned int channelCount, size_t destStrideBytes,
                                           vImagePixelCount destWidth, vImagePixelCount destHeight,
                                           size_t destRowBytes, vImage_Flags flags) {
    return to_chunky(srcPlanarBuffers, destChannels, channelCount, destStrideBytes, destWidth, destHeight,
                     destRowBytes, sizeof(Pixel_F));
}

// ---- float to 888

// 255 * (x - min) / (max - min), rounded to nearest or, dithered, rounded down after adding the noise.
// NaN gives 0, and so does max == min. A bad dither is reported before anything else.
vImage_Error vImageConvert_RGBFFFtoRGB888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                   const Pixel_F maxFloat[3], const Pixel_F minFloat[3], int dither,
                                                   vImage_Flags flags) {
    int method = dither_method(dither);
    if (method < kvImageConvert_DitherNone || method > kvImageConvert_DitherOrderedReproducible)
        return kvImageInvalidParameter;
    vImage_Error error = check(&src, 1, &dest, 1, FLAGS_CHECKED, flags);
    if (error || (flags & kvImageGetTempBufferSize) || is_empty(dest))
        return error;
    if (!src->data || !dest->data || !maxFloat || !minFloat)
        return kvImageNullPointerArgument;

    float scale[3], minimum[3];
    for (unsigned c = 0; c < 3; c++) {
        minimum[c] = minFloat[c];
        scale[c] = maxFloat[c] != minFloat[c] ? 255.0f / (maxFloat[c] - minFloat[c]) : 0.0f;
    }
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            float pixel[3];
            memcpy(pixel, in + x * sizeof(pixel), sizeof(pixel));
            float noise = method ? dither_noise(dither, x, y) / 128.0f : 0.5f;
            for (unsigned c = 0; c < 3; c++) {
                float scaled = (pixel[c] - minimum[c]) * scale[c];
                float value = floorf(scaled + noise);
                out[x * 3 + c] = value >= 255 ? 255 : value > 0 ? (uint8_t)value : 0;
            }
        }
    }
    return kvImageNoError;
}
