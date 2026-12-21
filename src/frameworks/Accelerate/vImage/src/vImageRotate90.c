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

// vImage Horizontal/VerticalReflect and Rotate90, from the descriptions in the SDK's vImage Geometry.h.
// Every function is one call into transform(): dest pixel (x, y) is a copy of source pixel
// (ix0 + x * ixStepX + y * ixStepY, iy0 + x * iyStepX + y * iyStepY), or of backColor outside the source.
// Marked GUESS where the header leaves the result open; Mac probe XM2-30 is to settle each of those.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include "vImageInternal.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int64_t ix0, ixStepX, ixStepY;
    int64_t iy0, iyStepX, iyStepY;
} PixelMap;

static inline __attribute__((always_inline)) void copy_pixels(const uint8_t *src, size_t srcRowBytes, int64_t srcWidth,
                                                             int64_t srcHeight, const vImage_Buffer *dest,
                                                             const PixelMap *m, const void *backColor, size_t bpp) {
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
        int64_t ix = m->ix0 + (int64_t)y * m->ixStepY;
        int64_t iy = m->iy0 + (int64_t)y * m->iyStepY;
        for (vImagePixelCount x = 0; x < dest->width; x++, d += bpp, ix += m->ixStepX, iy += m->iyStepX) {
            const void *pixel = backColor;
            if (ix >= 0 && ix < srcWidth && iy >= 0 && iy < srcHeight)
                pixel = src + (size_t)iy * srcRowBytes + (size_t)ix * bpp;
            memcpy(d, pixel, bpp);
        }
    }
}

// The checks shared by every function. *done is set when there is nothing left to do.
// GUESS (XM2-30): the order of the checks, hence which error wins, and GetTempBufferSize returning before the rest.
static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags,
                          vImage_Flags validFlags, bool *done) {
    *done = true;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (flags & ~validFlags)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return 0;   // no temporary buffer
    *done = false;
    return kvImageNoError;
}

static vImage_Error transform(const vImage_Buffer *src, const vImage_Buffer *dest, const PixelMap *m,
                              const void *backColor, size_t bpp) {
    // GUESS (XM2-30): short rowBytes, empty buffers and NULL data.
    if (!valid_buffer_bounds(src, bpp) || !valid_buffer_bounds(dest, bpp))
        return kvImageInvalidRowBytes;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    bool srcEmpty = src->width == 0 || src->height == 0;
    if (!dest->data || (!srcEmpty && !src->data))
        return kvImageNullPointerArgument;

    // The header says these functions do not work in place. GUESS (XM2-30): overlapping buffers are read from a copy.
    const uint8_t *base = (const uint8_t *)src->data;
    size_t stride = src->rowBytes;
    uint8_t *copy = NULL;
    if (buffers_overlap(src, bpp, dest, bpp) &&
        !stage_buffer_copy(src, src->height, src->width, bpp, &copy, &base, &stride))
        return kvImageMemoryAllocationError;

    int64_t w = (int64_t)src->width, h = (int64_t)src->height;
    // Constant pixel sizes let the compiler turn memcpy into plain loads and stores.
    switch (bpp) {
    case 1: copy_pixels(base, stride, w, h, dest, m, backColor, 1); break;
    case 2: copy_pixels(base, stride, w, h, dest, m, backColor, 2); break;
    case 4: copy_pixels(base, stride, w, h, dest, m, backColor, 4); break;
    case 8: copy_pixels(base, stride, w, h, dest, m, backColor, 8); break;
    default: copy_pixels(base, stride, w, h, dest, m, backColor, 16); break;
    }
    free(copy);
    return kvImageNoError;
}

static bool dimensions_supported(const vImage_Buffer *src, const vImage_Buffer *dest) {
    return src->width <= INT_MAX && src->height <= INT_MAX && dest->width <= INT_MAX && dest->height <= INT_MAX;
}

// GUESS (XM2-30): the header lists kvImageDoNotTile and kvImageNoFlags as acceptable and says LeaveAlphaUnchanged is ignored.
#define REFLECT_FLAGS (kvImageDoNotTile | kvImageGetTempBufferSize | kvImageLeaveAlphaUnchanged)
// GUESS (XM2-30): callers commonly pass BackgroundColorFill along with backColor, so it is accepted and changes nothing.
#define ROTATE_FLAGS (REFLECT_FLAGS | kvImageBackgroundColorFill)

// GUESS (XM2-30): dest sets the size of the region processed (the top left of src), as with other vImage ROI functions,
// and a larger dest is an error.
static vImage_Error reflect(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags, size_t bpp,
                            bool horizontal) {
    bool done;
    vImage_Error error = check(src, dest, flags, REFLECT_FLAGS, &done);
    if (done)
        return error;
    if (!dimensions_supported(src, dest))
        return kvImageInvalidParameter;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    PixelMap m = { 0, 1, 0, 0, 0, 1 };
    if (horizontal) {
        m.ix0 = (int64_t)dest->width - 1;
        m.ixStepX = -1;
    } else {
        m.iy0 = (int64_t)dest->height - 1;
        m.iyStepY = -1;
    }
    return transform(src, dest, &m, NULL, bpp);
}

// Rotation about the common centre, counterclockwise by rotation * 90 degrees. Offsets from a centre are doubled so
// that they stay integers. GUESS (XM2-30): when the parities do not allow exact centring, the source index rounds down.
static vImage_Error rotate90(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotation,
                             const void *backColor, vImage_Flags flags, size_t bpp) {
    bool done;
    vImage_Error error = check(src, dest, flags, ROTATE_FLAGS, &done);
    if (done)
        return error;
    // The header marks backColor nonnull for ARGB8888, 16U, 16S and FFFF. GUESS (XM2-30): rejecting NULL for CbCr16F
    // and ARGB16F too, whose declarations do not.
    if (!backColor)
        return kvImageNullPointerArgument;
    // GUESS (XM2-30): constants above 3 are rejected.
    if (rotation > 3 || !dimensions_supported(src, dest))
        return kvImageInvalidParameter;

    // Source offset = matrix * destination offset (y grows downwards).
    static const int8_t matrix[4][4] = {
        {  1,  0,  0,  1 },     // 0
        {  0, -1,  1,  0 },     // 90 counterclockwise
        { -1,  0,  0, -1 },     // 180
        {  0,  1, -1,  0 },     // 270 counterclockwise
    };
    const int8_t *r = matrix[rotation];
    int64_t dx = 1 - (int64_t)dest->width, dy = 1 - (int64_t)dest->height;   // twice the offset of pixel (0, 0)
    PixelMap m = {
        (r[0] * dx + r[1] * dy + (int64_t)src->width - 1) >> 1, r[0], r[1],
        (r[2] * dx + r[3] * dy + (int64_t)src->height - 1) >> 1, r[2], r[3],
    };
    return transform(src, dest, &m, backColor, bpp);
}

#define REFLECT(format, bpp) \
    vImage_Error vImageHorizontalReflect_##format(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) { \
        return reflect(src, dest, flags, bpp, true); \
    } \
    vImage_Error vImageVerticalReflect_##format(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) { \
        return reflect(src, dest, flags, bpp, false); \
    }

// backColor is a value for the planar functions and an array (passed as a pointer) for the others.
#define ROTATE(format, type, pointer, bpp) \
    vImage_Error vImageRotate90_##format(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant, \
                                         type backColor, vImage_Flags flags) { \
        return rotate90(src, dest, rotationConstant, pointer, flags, bpp); \
    }

REFLECT(Planar8, 1)
REFLECT(Planar16U, 2)
REFLECT(PlanarF, 4)
REFLECT(Planar16F, 2)
REFLECT(CbCr16F, 4)
REFLECT(ARGB8888, 4)
REFLECT(ARGB16U, 8)
REFLECT(ARGB16S, 8)
REFLECT(ARGB16F, 8)
REFLECT(ARGBFFFF, 16)

ROTATE(Planar8, Pixel_8, &backColor, 1)
ROTATE(Planar16U, Pixel_16U, &backColor, 2)
ROTATE(PlanarF, Pixel_F, &backColor, 4)
ROTATE(Planar16F, const Pixel_16F, &backColor, 2)
ROTATE(CbCr16F, const Pixel_16F16F, backColor, 4)
ROTATE(ARGB8888, const Pixel_8888, backColor, 4)
ROTATE(ARGB16U, const Pixel_ARGB_16U, backColor, 8)
ROTATE(ARGB16S, const Pixel_ARGB_16S, backColor, 8)
ROTATE(ARGB16F, const Pixel_ARGB_16F, backColor, 8)
ROTATE(ARGBFFFF, const Pixel_FFFF, backColor, 16)
