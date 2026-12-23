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

// Conversions between Planar8 and the 1, 2 and 4 bit planar formats of the SDK's vImage Conversion.h, the first pixel
// in the high bits. What the header does not say is marked QUIRK below; each mark gives its evidence. "Black-box"
// means Apple's vImage called through its public API: macOS 26.7.3 on x86_64, and, for arm64, the shared cache
// library run in a Darling guest.
// Where this differs from macOS:
// - ordered dithering: Apple's noise pattern is not reproduced (and changes from call to call for
//   kvImageConvert_DitherOrdered);
// - 1 bit Floyd-Steinberg: about one pixel in 200 by one level;
// - 4 bit Atkinson, odd width: macOS stores the last pixel's error, (uint8_t)(value - 17 * q), as the row's last byte,
//   a bug; this stores the pixel;
// - ordered and undithered 2 and 4 bit: macOS steps the destination by src->rowBytes, writing outside its rows when
//   the two differ; this uses dest->rowBytes.

#include <Accelerate/vImage.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// QUIRK: the accepted flags are kvImageDoNotTile and kvImageGetTempBufferSize, and the errors come in the order NULL
// buffer, sizes, flags, then (empty image or temp-size query: no error), NULL data. Not documented for the packing
// forms' order. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
// Test: tests/src/vimage_lookup_tables.c (testArguments).
static vImage_Error unpack(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags, unsigned bits) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (src->width < dest->width || src->height < dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
        return kvImageUnknownFlagsBit;
    if ((flags & kvImageGetTempBufferSize) || !dest->width || !dest->height)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    const unsigned max = (1u << bits) - 1, per = 8 / bits;
    const vImagePixelCount group = bits == 1 ? 8 : 64;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x += group) {
            const size_t n = dest->width - x < group ? dest->width - x : group;
            uint8_t block[16];
            memcpy(block, s + x / per, (n * bits + 7) / 8);
            for (size_t i = 0; i < n; i++)
                d[x + i] = (block[i / per] >> (8 - bits - i % per * bits) & max) * (255 / max);
        }
    }
    return kvImageNoError;
}

// The 8x8 Bayer matrix, the noise of the ordered dithers.
static const uint8_t bayer[8][8] = {
    {  0, 32,  8, 40,  2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 },
    { 12, 44,  4, 36, 14, 46,  6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
    {  3, 35, 11, 43,  1, 33,  9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 },
    { 15, 47,  7, 39, 13, 45,  5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 },
};

// gaussian: noise of standard deviation 1/8 step, in 128ths, by Bayer rank (the upper half mirrors it)
static const uint8_t gaussian[32] = {
    25, 32, 36, 38, 40, 42, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53,
    54, 54, 55, 56, 57, 57, 58, 59, 59, 60, 61, 61, 62, 62, 63, 64,
};

// The noise an ordered dither adds to a pixel before rounding down, in 128ths of a step. Uniform noise here leaves
// round-to-nearest 9%, 15% and 11% more often than Apple's does at 1, 2 and 4 bit (8% to 13% was measured on #4673).
static unsigned dither_noise(int dither, vImagePixelCount x, vImagePixelCount y) {
    unsigned rank = bayer[y & 7][x & 7];
    if ((dither & kvImageConvert_OrderedNoiseShapeMask) == kvImageConvert_OrderedUniformBlue)
        return 2 * rank + 1;
    return rank < 32 ? gaussian[rank] : 128 - gaussian[63 - rank];
}

// QUIRK: only the low 28 bits of `dither` choose the method (negative values with a valid method are accepted); an
// unknown method is kvImageInvalidParameter, even for a temp-size query, but not for an empty image. Not documented.
// Evidence: black-box, tier 2, macOS 26.7.3 x86_64. Test: tests/src/vimage_lookup_tables.c (testDitherArguments).
// QUIRK: without dithering a value is the nearest level, (v * max + 127) / 255. The header only says "nearest".
// Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64. Test: tests/src/vimage_lookup_tables.c (testRawRow).
static vImage_Error pack(const vImage_Buffer *src, const vImage_Buffer *dest, int dither, vImage_Flags flags, unsigned bits) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (src->width < dest->width || src->height < dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
        return kvImageUnknownFlagsBit;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    const int mode = dither & 0x0fffffff;  // the high four bits choose the ordered noise shape
    if (mode > kvImageConvert_DitherAtkinson)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    // errors carried to this row and the two below, with one spare entry left of the image and two right of it
    const size_t line = dest->width + 3;
    int *errors = NULL;
    if (mode == kvImageConvert_DitherFloydSteinberg || mode == kvImageConvert_DitherAtkinson) {
        errors = calloc(3 * line, sizeof(*errors));
        if (!errors)
            return kvImageMemoryAllocationError;
    }

    const int max = (1 << bits) - 1, per = 8 / bits;
    // QUIRK: the error diffusion, not given by the header. Floyd-Steinberg passes 7/16 right and 3, 5, 1/16 below,
    // rounding to the nearest 1/16, keeping 8 extra bits of the value at 1 bit only. The last pixel of a row passes
    // nothing straight down or right of it, and the one before it nothing down and right. Atkinson passes 1/8 to each
    // of its six neighbours, rounding to the nearest 1/8. Evidence: black-box, tier 2: macOS 26.7.3 x86_64 (both), and
    // 10.14.4 (Floyd-Steinberg); arm64 from the pinned hashes only. Test: tests/src/vimage_lookup_tables.c (testData,
    // testConstants, testErrorEdges).
    const int fraction = mode == kvImageConvert_DitherFloydSteinberg && bits == 1 ? 8 : 0;
    const vImagePixelCount width = dest->width;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        int *here = NULL, *below = NULL, *second = NULL;
        if (errors) {
            here = errors + y % 3 * line + 1;
            below = errors + (y + 1) % 3 * line + 1;
            second = errors + (y + 2) % 3 * line + 1;
        }
        unsigned byte = 0;
        for (vImagePixelCount x = 0; x < width; x++) {
            int value = s[x] << fraction, threshold = 127;
            if (mode == kvImageConvert_DitherFloydSteinberg)
                value += (here[x] + 8) >> 4;
            else if (mode == kvImageConvert_DitherAtkinson)
                value += (here[x] + 4) >> 3;
            else if (mode != kvImageConvert_DitherNone)
                threshold = dither_noise(dither, x, y) * 255 / 128;
            int q = ((value >> fraction) * max + threshold) / 255;
            q = q < 0 ? 0 : q > max ? max : q;

            const int error = value - (q * (255 / max) << fraction);
            if (mode == kvImageConvert_DitherFloydSteinberg) {
                here[x + 1] += 7 * error;
                below[(ptrdiff_t)x - 1] += 3 * error;
                if (x != width - 1) {
                    below[x] += 5 * error;
                    if (x + 2 != width)
                        below[x + 1] += error;
                }
            } else if (mode == kvImageConvert_DitherAtkinson) {
                here[x + 1] += error;
                here[x + 2] += error;
                below[(ptrdiff_t)x - 1] += error;
                below[x] += error;
                below[x + 1] += error;
                second[x] += error;
            }

            byte = byte << bits | (unsigned)q;
            if (x % per == per - 1)
                d[x / per] = byte;
            else if (x == width - 1)
                d[x / per] = byte << bits * (per - 1 - x % per);
        }
        if (errors)
            memset(here - 1, 0, line * sizeof(*errors));
    }
    free(errors);
    return kvImageNoError;
}

vImage_Error vImageConvert_Planar1toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return unpack(src, dest, flags, 1);
}

vImage_Error vImageConvert_Planar2toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return unpack(src, dest, flags, 2);
}

vImage_Error vImageConvert_Planar8toPlanar1(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                            int dither, vImage_Flags flags) {
    return pack(src, dest, dither, flags, 1);
}

vImage_Error vImageConvert_Planar8toPlanar2(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                            int dither, vImage_Flags flags) {
    return pack(src, dest, dither, flags, 2);
}

vImage_Error vImageConvert_Planar8toPlanar4(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                            int dither, vImage_Flags flags) {
    return pack(src, dest, dither, flags, 4);
}
