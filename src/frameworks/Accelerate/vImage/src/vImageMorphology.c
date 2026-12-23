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
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_morphology.c.
// Dilate, erode, max and min, as declared in the SDK's vImage Morphology.h. The arithmetic, edges, flags and errors
// follow guest probe G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match).
// Only pixels inside the source take part. Where Apple's library crashes on NULL, the error is
// kvImageNullPointerArgument.
//
// Where Apple differs from the header's text, this follows Apple:
// - the integer dilate starts below every value, not at 0;
// - Max and Min filter the first channel too with kvImageLeaveAlphaUnchanged;
// - the float dilate and erode use Arm FMAX and FMIN in the pixels of a row that have the whole kernel width inside the
//   source (PlanarF: in groups of 4), and the header's MAX and MIN macros elsewhere, which drop a NaN that a later
//   element follows;
// - Dilate and Erode_ARGBFFFF, in a window that passes the right edge but not the left one: the first source pixel of
//   the window takes the first kernel element, also when rows of the window lie above the source.
//
// Where this differs from Apple:
// - Max and Min_PlanarF: Apple drops a NaN from some of the windows that hold it (5 and 3 of the 9 pixels of one probe
//   image). Here every such window gives NaN, which is what Apple's ARGBFFFF forms do.
// - Max and Min of floats with NaN, infinities and -0 mixed: Apple's results for random data are not reproduced.
//   Excluded for these two items: in each pass FMAX, FMAXNM or either order of compare and select (and their minimum
//   forms), folded from either end or the centre or by van Herk blocks, rows or columns first, and a separate tail of
//   width % 4 (also 8 and 16 for PlanarF). Groups of rows were not tried. Whether the ARGBFFFF difference is in NaN
//   payloads only is not known.
// - Max_Planar8 in place: the header allows it with kvImageDoNotTile. Apple's library does not keep that promise (its
//   result differs from its own out of place, with that flag and without it). This one does.
// - Dilate and Erode do not work in place, as the header says. Of Apple's in-place results only those of the ARGBFFFF
//   forms and of two small Planar8 cases are what this code gives.
//
// Inferred, not settled by the probe: the ARGBFFFF right edge rule in a window that passes both edges; the values at a
// negative offset (only its result code was probed) and the leave-alpha copy there; where the groups of 4 start when
// there is an offset or the source is wider than the destination; kvImageGetTempBufferSize with other faults or with a
// destination other than the source's size; a temp buffer size that does not fit in ssize_t.
// Which payload a NaN result has is not defined by C, so it can differ from Apple's on any architecture.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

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

static inline float load_float(const uint8_t *p) {
    float value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static inline void store_float(uint8_t *p, float value) {
    memcpy(p, &value, sizeof(value));
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_morphology.c.
// Errors in Apple's order. *work is set when there is something to filter or to size. An offset is added without a
// range check of its own, so a "negative" one that wraps around is accepted, as Apple's library accepts -1.
static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount offsetX,
                          vImagePixelCount offsetY, vImagePixelCount kernelHeight, vImagePixelCount kernelWidth,
                          bool emptyFirst, bool *work) {
    *work = false;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    const bool empty = dest->width == 0 || dest->height == 0;
    if (empty && emptyFirst)
        return kvImageNoError;
    if (!(kernelHeight & 1) || !(kernelWidth & 1))
        return kvImageInvalidKernelSize;
    if (empty)
        return kvImageNoError;
    if (dest->width > src->width || dest->height > src->height ||
        offsetX + dest->width > src->width || offsetY + dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    *work = true;
    return kvImageNoError;
}

// The part [*from, *to) of a source dimension of size pixels that a window of the given radius around centre covers.
static inline void window(ptrdiff_t centre, size_t radius, ptrdiff_t size, ptrdiff_t *from, ptrdiff_t *to) {
    *from = centre > (ptrdiff_t)radius ? centre - (ptrdiff_t)radius : 0;
    *to = (ptrdiff_t)radius >= size - centre ? size : centre + (ptrdiff_t)radius + 1;
}

// ---- dilate and erode

static inline __attribute__((always_inline)) vImage_Error
morphology(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount offsetX, vImagePixelCount offsetY,
           const void *kernel, vImagePixelCount kernelHeight, vImagePixelCount kernelWidth, vImage_Flags flags,
           bool isFloat, unsigned channels, bool dilate) {
    if (!kernel)
        return kvImageNullPointerArgument;
    bool work;
    // Only the Planar8 forms look at the kernel size of an empty destination.
    const vImage_Error error = check(src, dest, offsetX, offsetY, kernelHeight, kernelWidth, isFloat || channels == 4,
                                     &work);
    if (!work)
        return error;
    const size_t size = isFloat ? sizeof(float) : 1;
    // such a kernel cannot exist in memory
    if (kernelHeight > SIZE_MAX / 2 / size / kernelWidth)
        return kvImageInvalidKernelSize;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    const size_t radiusY = kernelHeight / 2, radiusX = kernelWidth / 2;
    const size_t centre = radiusY * kernelWidth + radiusX;
    const ptrdiff_t width = (ptrdiff_t)dest->width, height = (ptrdiff_t)dest->height;
    const ptrdiff_t srcWidth = (ptrdiff_t)src->width, srcHeight = (ptrdiff_t)src->height;
    const ptrdiff_t left = (ptrdiff_t)offsetX, top = (ptrdiff_t)offsetY;
    const bool keepAlpha = channels == 4 && (flags & kvImageLeaveAlphaUnchanged);
    const uint8_t *elements = kernel;

    // the destination columns [fused, scalar) use FMAX and FMIN
    ptrdiff_t fused = (ptrdiff_t)radiusX - left, scalar = srcWidth - (ptrdiff_t)radiusX - left;
    if (fused < 0)
        fused = 0;
    if (scalar > width)
        scalar = width;
    if (scalar < fused)
        scalar = fused;
    else if (channels == 1)
        scalar -= (scalar - fused) % 4;

    for (ptrdiff_t y = 0; y < height; y++) {
        const ptrdiff_t cy = y + top;
        ptrdiff_t y0, y1;
        window(cy, radiusY, srcHeight, &y0, &y1);
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (ptrdiff_t x = 0; x < width; x++) {
            const ptrdiff_t cx = x + left;
            ptrdiff_t x0, x1;
            window(cx, radiusX, srcWidth, &x0, &x1);
            const bool arm = x >= fused && x < scalar;
            // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
            // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
            // only (guest probe G-XM65). Tests of this file: tests/src/vimage_morphology.c.
            // Apple's right edge of the ARGBFFFF forms
            const bool rightEdge = isFloat && channels == 4 && cx >= (ptrdiff_t)radiusX &&
                                   (ptrdiff_t)radiusX >= srcWidth - cx;
            for (unsigned c = 0; c < channels; c++) {
                const size_t at = ((size_t)x * channels + c) * size;
                if (keepAlpha && c == 0) {
                    if (cx >= 0 && cx < srcWidth && cy >= 0 && cy < srcHeight)
                        memcpy(out + at, (const uint8_t *)src->data + cy * src->rowBytes +
                                         (size_t)cx * channels * size, size);
                    continue;
                }
                float best = dilate ? -INFINITY : INFINITY;
                int integer = dilate ? -256 : 256;
                for (ptrdiff_t sy = y0; sy < y1; sy++) {
                    const uint8_t *row = (const uint8_t *)src->data + sy * src->rowBytes;
                    // the kernel element over the first source pixel of this row of the window
                    size_t k = (size_t)(sy - cy + (ptrdiff_t)radiusY) * kernelWidth +
                               (size_t)(x0 - cx + (ptrdiff_t)radiusX);
                    for (ptrdiff_t sx = x0; sx < x1; sx++, k++) {
                        const size_t from = ((size_t)sx * channels + c) * size;
                        if (isFloat) {
                            const size_t element = rightEdge && sy == y0 && sx == x0 ? 0 : k;
                            const float v = load_float(row + from) - load_float(elements + element * size);
                            if (arm)
                                best = dilate ? maximum(best, v) : minimum(best, v);
                            else if (dilate)
                                best = best > v ? best : v;
                            else
                                best = best < v ? best : v;
                        } else {
                            const int v = row[from] - elements[k];
                            if (dilate ? v > integer : v < integer)
                                integer = v;
                        }
                    }
                }
                if (isFloat) {
                    store_float(out + at, best + load_float(elements + centre * size));
                } else {
                    const int v = integer + elements[centre];
                    out[at] = v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
                }
            }
        }
    }
    return kvImageNoError;
}

// ---- max and min

// The maximum or minimum of count elements, step bytes apart.
static inline __attribute__((always_inline)) void
extremum(uint8_t *to, const uint8_t *from, ptrdiff_t count, size_t step, bool isFloat, bool isMax) {
    if (isFloat) {
        float best = isMax ? -INFINITY : INFINITY;
        if (count > 0)
            best = load_float(from);
        for (ptrdiff_t i = 1; i < count; i++) {
            const float v = load_float(from + i * step);
            best = isMax ? maximum(best, v) : minimum(best, v);
        }
        store_float(to, best);
    } else {
        uint8_t best = isMax ? 0 : 255;
        for (ptrdiff_t i = 0; i < count; i++) {
            const uint8_t v = from[i * step];
            if (isMax ? v > best : v < best)
                best = v;
        }
        *to = best;
    }
}

// Rows first, into the temp buffer, then columns. All of the source is read before dest is written.
static inline __attribute__((always_inline)) vImage_Error
extrema(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount offsetX,
        vImagePixelCount offsetY, vImagePixelCount kernelHeight, vImagePixelCount kernelWidth, vImage_Flags flags,
        bool isFloat, unsigned channels, bool isMax) {
    bool work;
    const vImage_Error error = check(src, dest, offsetX, offsetY, kernelHeight, kernelWidth, false, &work);
    if (!work)
        return error;
    const size_t pixel = channels * (isFloat ? sizeof(float) : 1), size = isFloat ? sizeof(float) : 1;
    if (flags & kvImageGetTempBufferSize) {
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
        // only (guest probe G-XM65). Tests of this file: tests/src/vimage_morphology.c.
        // Apple's size: (height + 8 * kernel height) rows of (width + kernel width) pixels, and 16 bytes.
        size_t rows, columns, bytes;
        if (__builtin_mul_overflow(kernelHeight, 8, &rows) || __builtin_add_overflow(rows, dest->height, &rows) ||
            __builtin_add_overflow(dest->width, kernelWidth, &columns) ||
            __builtin_mul_overflow(rows, columns, &bytes) || __builtin_mul_overflow(bytes, pixel, &bytes) ||
            __builtin_add_overflow(bytes, 16, &bytes) || bytes > SIZE_MAX / 2)
            return kvImageMemoryAllocationError;
        return (vImage_Error)bytes;
    }
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    const ptrdiff_t width = (ptrdiff_t)dest->width, height = (ptrdiff_t)dest->height;
    const ptrdiff_t srcWidth = (ptrdiff_t)src->width, srcHeight = (ptrdiff_t)src->height;
    const ptrdiff_t left = (ptrdiff_t)offsetX, top = (ptrdiff_t)offsetY;
    // A radius beyond twice the image covers all of it from every accepted position.
    const size_t radiusY = kernelHeight / 2 < 2 * src->height ? kernelHeight / 2 : 2 * src->height;
    const size_t radiusX = kernelWidth / 2 < 2 * src->width ? kernelWidth / 2 : 2 * src->width;

    // the source rows that the windows cover
    ptrdiff_t first, last, unused;
    window(top, radiusY, srcHeight, &first, &unused);
    window(top + height - 1, radiusY, srcHeight, &unused, &last);
    const size_t stride = (size_t)width * pixel;
    const size_t needed = last > first ? (size_t)(last - first) * stride : 0;
    uint8_t *temp = tempBuffer;
    if (!temp && needed && !(temp = malloc(needed)))
        return kvImageMemoryAllocationError;

    for (ptrdiff_t sy = first; sy < last; sy++) {
        const uint8_t *row = (const uint8_t *)src->data + sy * src->rowBytes;
        uint8_t *out = temp + (size_t)(sy - first) * stride;
        for (ptrdiff_t x = 0; x < width; x++) {
            ptrdiff_t x0, x1;
            window(x + left, radiusX, srcWidth, &x0, &x1);
            for (unsigned c = 0; c < channels; c++)
                extremum(out + (size_t)x * pixel + c * size, row + (size_t)x0 * pixel + c * size, x1 - x0, pixel,
                         isFloat, isMax);
        }
    }
    for (ptrdiff_t y = 0; y < height; y++) {
        ptrdiff_t y0, y1;
        window(y + top, radiusY, srcHeight, &y0, &y1);
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t at = 0; at < stride; at += size)
            extremum(out + at, y1 > y0 ? temp + (size_t)(y0 - first) * stride + at : NULL, y1 - y0, stride, isFloat,
                     isMax);
    }
    if (temp != tempBuffer)
        free(temp);
    return kvImageNoError;
}

#define MORPHOLOGY(name, element, isFloat, channels, dilate) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, \
                      vImagePixelCount srcOffsetToROI_Y, const element *kernel, vImagePixelCount kernel_height, \
                      vImagePixelCount kernel_width, vImage_Flags flags) { \
        return morphology(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, kernel, kernel_height, kernel_width, flags, \
                          isFloat, channels, dilate); \
    }

MORPHOLOGY(vImageDilate_Planar8, unsigned char, false, 1, true)
MORPHOLOGY(vImageDilate_PlanarF, float, true, 1, true)
MORPHOLOGY(vImageDilate_ARGB8888, unsigned char, false, 4, true)
MORPHOLOGY(vImageDilate_ARGBFFFF, float, true, 4, true)
MORPHOLOGY(vImageErode_Planar8, unsigned char, false, 1, false)
MORPHOLOGY(vImageErode_PlanarF, float, true, 1, false)
MORPHOLOGY(vImageErode_ARGB8888, unsigned char, false, 4, false)
MORPHOLOGY(vImageErode_ARGBFFFF, float, true, 4, false)

#define EXTREMA(name, isFloat, channels, isMax) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
                      vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, \
                      vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags) { \
        return extrema(src, dest, tempBuffer, srcOffsetToROI_X, srcOffsetToROI_Y, kernel_height, kernel_width, flags, \
                       isFloat, channels, isMax); \
    }

EXTREMA(vImageMax_Planar8, false, 1, true)
EXTREMA(vImageMax_PlanarF, true, 1, true)
EXTREMA(vImageMax_ARGB8888, false, 4, true)
EXTREMA(vImageMax_ARGBFFFF, true, 4, true)
EXTREMA(vImageMin_Planar8, false, 1, false)
EXTREMA(vImageMin_PlanarF, true, 1, false)
EXTREMA(vImageMin_ARGB8888, false, 4, false)
EXTREMA(vImageMin_ARGBFFFF, true, 4, false)
