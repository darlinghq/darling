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

// The multidimensional lookup tables of the SDK's vImage Transform.h.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The pinned results need these exact operations on every architecture.
#pragma STDC FP_CONTRACT OFF

// Every further dimension at least doubles the table, so no table that fits in memory has more.
#define MAX_DIMENSIONS (8 * sizeof(size_t))

struct vImage_MultidimensionalTableData {
    size_t references;
    uint32_t sources, destinations;
    size_t size[MAX_DIMENSIONS], stride[MAX_DIMENSIONS];
    uint16_t data[];
};

static vImage_MultidimensionalTable fail(vImage_Error *err, vImage_Error code) {
    if (err)
        *err = code;
    return NULL;
}

vImage_MultidimensionalTable vImageMultidimensionalTable_Create(const uint16_t *tableData, uint32_t numSrcChannels,
    uint32_t numDestChannels, const uint8_t table_entries_per_dimension[], vImageMDTableUsageHint hint, vImage_Flags flags,
    vImage_Error *err) {
    if (flags & ~(vImage_Flags)kvImageDoNotTile)
        return fail(err, kvImageUnknownFlagsBit);
    if (!tableData || !table_entries_per_dimension)
        return fail(err, kvImageNullPointerArgument);
    if (!numSrcChannels || !numDestChannels || hint < kvImageMDTableHint_16Q12
        || hint > (kvImageMDTableHint_16Q12 | kvImageMDTableHint_Float))
        return fail(err, kvImageInvalidParameter);

    // Bounds the table, and with it the scratch space of a lookup, well below SIZE_MAX bytes.
    const size_t limit = SIZE_MAX / 16;
    size_t words = numDestChannels;
    for (uint32_t i = 0; i < numSrcChannels; i++) {
        const size_t entries = table_entries_per_dimension[i];
        if (entries < 2)
            return fail(err, kvImageInvalidParameter);
        if (words > limit / entries)
            return fail(err, kvImageMemoryAllocationError);
        words *= entries;
    }

    vImage_MultidimensionalTable table = malloc(sizeof(*table) + words * sizeof(uint16_t));
    if (!table)
        return fail(err, kvImageMemoryAllocationError);
    table->references = 1;
    table->sources = numSrcChannels;
    table->destinations = numDestChannels;
    size_t stride = numDestChannels;
    for (uint32_t d = numSrcChannels; d-- > 0;) {
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
        // only (guest probe G-XM69). Tests of this file: tests/src/vimage_multidim_tables.c.
        // The entry counts are applied in reverse: source channel d indexes a dimension of
        // table_entries_per_dimension[numSrcChannels - 1 - d] entries. The header says they are in channel order.
        // Counts other than 2^K + 1, which the header requires, work; a count below 2 (rejected above) is
        // kvImageInvalidParameter.
        table->size[d] = table_entries_per_dimension[numSrcChannels - 1 - d];
        table->stride[d] = stride;
        stride *= table->size[d];
    }
    memcpy(table->data, tableData, words * sizeof(uint16_t));
    if (err)
        *err = kvImageNoError;
    return table;
}

vImage_Error vImageMultidimensionalTable_Retain(vImage_MultidimensionalTable table) {
    if (table)
        __atomic_add_fetch(&table->references, 1, __ATOMIC_RELAXED);
    return kvImageNoError;
}

vImage_Error vImageMultidimensionalTable_Release(vImage_MultidimensionalTable table) {
    if (table && __atomic_sub_fetch(&table->references, 1, __ATOMIC_ACQ_REL) == 0)
        free(table);
    return kvImageNoError;
}

// One corner of a cell: the integer difference first, then the scaled coefficient.
typedef union {
    int64_t difference;
    float value;
} Term;

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_multidim_tables.c.
// The multilinear interpolation of one destination channel is evaluated as a polynomial in the fractions: the mixed
// differences of the cell's corners are taken on the table's integers, scaled by 1/65535, and folded with a fused
// multiply-add, source channel 0 first.
static float interpolate(const uint16_t *cell, const size_t *stride, const float *fraction, uint32_t dimensions,
                         Term *terms) {
    const size_t corners = (size_t)1 << dimensions;
    for (size_t m = 0; m < corners; m++) {
        size_t offset = 0;
        for (uint32_t d = 0; d < dimensions; d++)
            offset += (m >> d & 1) ? stride[d] : 0;
        terms[m].difference = cell[offset];
    }
    for (uint32_t d = 0; d < dimensions; d++)
        for (size_t m = 0; m < corners; m++)
            if (m >> d & 1)
                terms[m].difference -= terms[m ^ ((size_t)1 << d)].difference;
    for (size_t m = 0; m < corners; m++)
        terms[m].value = (float)terms[m].difference * (1.0f / 65535.0f);
    size_t count = corners;
    for (uint32_t d = 0; d < dimensions; d++) {
        count >>= 1;
        for (size_t m = 0; m < count; m++)
            terms[m].value = fmaf(fraction[d], terms[2 * m + 1].value, terms[2 * m].value);
    }
    return terms[0].value;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM69). Tests of this file: tests/src/vimage_multidim_tables.c.
// - The methods 0, 1 and 2 all give the full interpolation; 3 is accepted too (seen with PlanarF only).
// - A wrong usage hint of the table is accepted, although the header says it is an invalid parameter.
// - A source smaller than the destinations is kvImageRoiLargerThanInputBuffer, where the header names
//   kvImageBufferSizeMismatch, and destinations of different sizes are accepted.
// - A float input is clamped at 0 only: above 1 the last cell is extrapolated, and NaN stays NaN.
// - The 16Q12 result is the float result times 4096, rounded to nearest with ties to even.
//
// Not observed, our choice: the values for method 3 and for a wrong usage hint are those of methods 0 to 2 with the right
// one; a method of 4 or more and kvImagePrintDiagnosticsToConsole are rejected (the latter by Create too); a size query
// is answered before the sizes are checked; larger sources of unequal sizes are accepted, although the header names
// kvImageBufferSizeMismatch; the first destination gives the region, and a smaller later one is written only within its
// own size.
static vImage_Error lookup(const vImage_Buffer *srcs, const vImage_Buffer *dests, vImage_MultidimensionalTable table,
                           vImage_InterpolationMethod method, vImage_Flags flags, bool q12) {
    if (!srcs || !dests || !table)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
        return kvImageUnknownFlagsBit;
    if ((uint32_t)method > 3)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    const size_t width = dests[0].width, height = dests[0].height;
    for (uint32_t i = 0; i < table->sources; i++)
        if (srcs[i].width < width || srcs[i].height < height)
            return kvImageRoiLargerThanInputBuffer;

    Term *terms = malloc(sizeof(Term) << table->sources);
    if (!terms)
        return kvImageMemoryAllocationError;
    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            float fraction[MAX_DIMENSIONS];
            size_t cell = 0;
            for (uint32_t d = 0; d < table->sources; d++) {
                const uint8_t *row = (const uint8_t *)srcs[d].data + y * srcs[d].rowBytes;
                float in;
                if (q12) {
                    const int16_t fixed = ((const int16_t *)row)[x];
                    in = (float)(fixed < 0 ? 0 : fixed > 4096 ? 4096 : fixed) / 4096.0f;
                } else {
                    in = ((const float *)row)[x];
                    if (in < 0.0f)
                        in = 0.0f;
                }
                const size_t last = table->size[d] - 2;
                const float position = in * (float)(table->size[d] - 1);
                const size_t index = position < (float)last ? (size_t)position : last;
                fraction[d] = position - (float)index;
                cell += index * table->stride[d];
            }
            for (uint32_t c = 0; c < table->destinations; c++) {
                if (x >= dests[c].width || y >= dests[c].height)
                    continue;
                const float out = interpolate(table->data + cell + c, table->stride, fraction, table->sources, terms);
                uint8_t *row = (uint8_t *)dests[c].data + y * dests[c].rowBytes;
                if (q12)
                    ((int16_t *)row)[x] = (int16_t)lrintf(out * 4096.0f);
                else
                    ((float *)row)[x] = out;
            }
        }
    }
    free(terms);
    return kvImageNoError;
}

vImage_Error vImageMultiDimensionalInterpolatedLookupTable_PlanarF(const vImage_Buffer srcs[], const vImage_Buffer dests[],
    void *tempBuffer, vImage_MultidimensionalTable table, vImage_InterpolationMethod method, vImage_Flags flags) {
    (void)tempBuffer;
    return lookup(srcs, dests, table, method, flags, false);
}

vImage_Error vImageMultiDimensionalInterpolatedLookupTable_Planar16Q12(const vImage_Buffer srcs[], const vImage_Buffer dests[],
    void *tempBuffer, vImage_MultidimensionalTable table, vImage_InterpolationMethod method, vImage_Flags flags) {
    (void)tempBuffer;
    return lookup(srcs, dests, table, method, flags, true);
}
