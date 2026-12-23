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

// The one-dimensional lookup tables of the SDK's vImage Transform.h. What the header does not say is marked QUIRK
// below; each mark gives its evidence. "Black-box" means Apple's vImage called through its public API: macOS 26.7.3
// on x86_64, and, for arm64, the shared cache library run in a Darling guest.
//
// Differences from macOS: where it crashes on NULL image data, the error is kvImageNullPointerArgument; a NaN made
// for an infinite, NaN or equal minFloat and maxFloat can differ in sign or payload; with a single table entry macOS can
// give unrelated values, and this gives that entry; the functions the header says will not work in place may give other
// bytes there.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

// An integer lookup: the source element indexes entries of `stride` bytes, of which `size` bytes from `skip` on are copied.
// QUIRK: the flags each function takes beyond kvImageDoNotTile (kvImageGetTempBufferSize for Planar8toPlanar16 and
// Planar16 only) and the order of the errors: NULL buffer or table, then sizes, then flags, then an empty image or a
// temp-size query (both no error), then NULL data. Not documented. Evidence: black-box, tier 2, macOS 26.7.3 x86_64
// and arm64. Test: tests/src/vimage_lookup_tables.c (testArguments).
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
    // QUIRK: the header says this will not work in place. There arm64 reads 8 or 4 pixels before writing them, as this
    // does; x86_64 gives other bytes, which vary with the width, and they are not reproduced. Evidence: black-box,
    // tier 2, macOS 26.7.3 x86_64 and arm64. Test: tests/src/vimage_lookup_tables.c (testInPlace, arm64 only).
    return lookup(src, dest, table, flags, (Form){ 1, 2, 0, 2, true, kvImageGetTempBufferSize });
}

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
    // QUIRK: unlike its siblings this one wants equal sizes (otherwise kvImageRoiLargerThanInputBuffer) and accepts
    // any flag for an empty image. Not documented. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
    // Test: tests/src/vimage_lookup_tables.c (testInterpolation, "8to64U sizes").
    if (src->width != dest->width || src->height != dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    return lookup(src, dest, LUT, flags, (Form){ 1, 8, 0, 8, true, 0 });
}

vImage_Error vImageLookupTable_Planar16(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_16U table[0x10000], vImage_Flags flags) {
    return lookup(src, dest, table, flags, (Form){ 2, 2, 0, 2, false, kvImageGetTempBufferSize });
}

// QUIRK: PlanarFtoPlanar8 and the interpolated lookup check the table after the sizes, and NULL data only for a
// non-empty image; the interpolated one also rejects no entries or maxFloat < minFloat (kvImageInvalidParameter)
// before the flags. Not documented. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
// Test: tests/src/vimage_lookup_tables.c (testArguments).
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
            // QUIRK: the entry is (int)(value * 4096), limited to 0..4095; NaN reads entry 0. The header does not give
            // the mapping. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
            // Test: tests/src/vimage_lookup_tables.c (testData, "PlanarFtoPlanar8").
            d[x] = table[v > 0 ? (v < 4095 ? (int)v : 4095) : 0];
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
            // QUIRK: a NaN pixel depends on the architecture. x86_64 reads it as maxFloat; arm64 passes it on in whole
            // groups of four pixels and reads maxFloat after them. The position is fma(value, scale, -minFloat * scale)
            // with a rounded scale, and the segment stops at tableEntries - 2. Not documented. Evidence: black-box,
            // tier 2, macOS 26.7.3 x86_64 and arm64. Test: tests/src/vimage_lookup_tables.c (testData "InterpolatedF",
            // testInterpolation).
#ifdef __aarch64__
            const bool passed = isnan(v) && x < (dest->width & ~(vImagePixelCount)3);
#else
            const bool passed = false;
#endif
            if (passed) {
                result = v + v;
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
