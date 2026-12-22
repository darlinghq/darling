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
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
// The one-dimensional lookup tables of the SDK's vImage Transform.h. The arithmetic, the flags and the order of the errors
// follow guest probe G-XM69 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match). Where
// Apple's library crashes on NULL, the error is kvImageNullPointerArgument.
//
// Differences from Apple: a NaN that InterpolatedLookupTable_PlanarF makes for an infinite or NaN minFloat or maxFloat
// is 0x7fc00000, where Apple's sign or payload can differ.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
// An integer lookup: the source element indexes entries of `stride` bytes, of which `size` bytes from `skip` on are copied.
typedef struct {
    uint8_t srcSize, stride, skip, size;
    bool blocks;            // reads 8 or 4 sources before writing them, which shows in place
    vImage_Flags extra;     // flags accepted beyond kvImageDoNotTile
} Form;

static vImage_Error lookup(const vImage_Buffer *src, const vImage_Buffer *dest, const void *table, vImage_Flags flags, Form f) {
    if (!src || !dest || !table)
        return kvImageNullPointerArgument;
    if (src->width < dest->width || src->height < dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | f.extra))
        return kvImageUnknownFlagsBit;
    if ((flags & kvImageGetTempBufferSize) || !dest->width || !dest->height)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0, n; x < dest->width; x += n) {
            const vImagePixelCount left = dest->width - x;
            n = !f.blocks || left < 4 ? 1 : left < 8 ? 4 : 8;
            uint8_t block[8];
            memcpy(block, s + x * f.srcSize, n * f.srcSize);
            for (vImagePixelCount i = 0; i < n; i++) {
                uint16_t index = block[i];
                if (f.srcSize == 2)
                    memcpy(&index, block + 2 * i, 2);
                memcpy(d + (x + i) * f.size, (const uint8_t *)table + (size_t)index * f.stride + f.skip, f.size);
            }
        }
    }
    return kvImageNoError;
}

vImage_Error vImageLookupTable_Planar8toPlanar16(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_16U table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 2, 0, 2, true, kvImageGetTempBufferSize });
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
// Planar8toPlanar24, 48 and 96 copy the bytes after the low ones of each entry.
vImage_Error vImageLookupTable_Planar8toPlanar24(const vImage_Buffer *src, const vImage_Buffer *dest, const uint32_t table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 4, 1, 3, false, 0 });
}

vImage_Error vImageLookupTable_Planar8toPlanar48(const vImage_Buffer *src, const vImage_Buffer *dest, const uint64_t table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 8, 2, 6, false, 0 });
}

vImage_Error vImageLookupTable_Planar8toPlanar96(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 16, 4, 12, false, 0 });
}

vImage_Error vImageLookupTable_Planar8toPlanar128(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 16, 0, 16, false, 0 });
}

vImage_Error vImageLookupTable_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_F table[256], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 1, 4, 0, 4, true, 0 });
}

vImage_Error vImageLookupTable_8to64U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint64_t LUT[256], vImage_Flags flags) {
    if (!src || !dest || !LUT)
        return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
    // unlike its siblings it wants equal sizes, and accepts any flag for an empty image
    if (src->width != dest->width || src->height != dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    return lookup(src, dest, LUT, flags, (Form){ 1, 8, 0, 8, true, 0 });
}

vImage_Error vImageLookupTable_Planar16(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_16U table[0x10000], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 2, 2, 0, 2, false, kvImageGetTempBufferSize });
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
// The two functions of float sources check the table after the sizes.
static vImage_Error check_float(const vImage_Buffer *src, const vImage_Buffer *dest, const void *table) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (src->width < dest->width || src->height < dest->height)
        return kvImageRoiLargerThanInputBuffer;
    return table ? kvImageNoError : kvImageNullPointerArgument;
}

vImage_Error vImageLookupTable_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8 table[4096], vImage_Flags flags) {
    const vImage_Error error = check_float(src, dest, table);
    if (error)
        return error;
    if (flags & ~(vImage_Flags)kvImageDoNotTile)
        return kvImageUnknownFlagsBit;
    if (dest->width && dest->height && (!src->data || !dest->data))
        return kvImageNullPointerArgument;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            float v;
            memcpy(&v, s + 4 * x, 4);
            v *= 4096.0f;
            // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
            // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
            // only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
            d[x] = table[v > 0 ? (v < 4095 ? (int)v : 4095) : 0];     // NaN gives entry 0
        }
    }
    return kvImageNoError;
}

vImage_Error vImageInterpolatedLookupTable_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_F *table,
                                                   vImagePixelCount tableEntries, float maxFloat, float minFloat, vImage_Flags flags) {
    const vImage_Error error = check_float(src, dest, table);
    if (error)
        return error;
    if (!tableEntries || maxFloat < minFloat)
        return kvImageInvalidParameter;
    if (flags & ~(vImage_Flags)kvImageDoNotTile)
        return kvImageUnknownFlagsBit;
    if (dest->width && dest->height && (!src->data || !dest->data))
        return kvImageNullPointerArgument;

    const float scale = (float)(tableEntries - 1) / (maxFloat - minFloat);
    const float bias = -minFloat * scale;
    const vImagePixelCount lastSegment = tableEntries > 1 ? tableEntries - 2 : 0;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            float v, result;
            memcpy(&v, s + 4 * x, 4);
            // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
            // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
            // only (guest probe G-XM69). Tests of this file: tests/src/vimage_lookup_tables.c.
            if (isnan(v) && x < (dest->width & ~(vImagePixelCount)3)) {
                result = v + v;     // groups of four pass the NaN on, the pixels after them read maxFloat
            } else {
                if (isnan(v))
                    v = maxFloat;
                v = v < minFloat ? minFloat : v;
                v = v > maxFloat ? maxFloat : v;
                const float position = fmaf(v, scale, bias);
                if (isnan(position)) {
                    result = NAN;
                } else {
                    // position can be +inf, which has no integer value
                    const vImagePixelCount i = position >= (float)lastSegment ? lastSegment
                        : position > 0 ? (vImagePixelCount)position : 0;
                    const float a = table[i], b = tableEntries > 1 ? table[i + 1] : a;
                    result = fmaf(position - (float)i, b - a, a);
                }
            }
            memcpy(d + 4 * x, &result, 4);
        }
    }
    return kvImageNoError;
}
