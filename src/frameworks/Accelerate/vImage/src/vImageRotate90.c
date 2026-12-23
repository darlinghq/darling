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
// only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
// vImage Horizontal/VerticalReflect and Rotate90, from the descriptions in the SDK's vImage Geometry.h.
// Every function is one call into transform(): dest pixel (x, y) is a copy of source pixel
// (ix0 + x * ixStepX + y * ixStepY, iy0 + x * iyStepX + y * iyStepY), or of backColor outside the source.
// What the header leaves open follows guest probe G-XM30 (the exported functions called in a Darling guest, results
// only). It called the Planar8 reflections and Planar8 and ARGB8888 rotation; the other pixel types are assumed to agree.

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

static vImage_Error transform(const vImage_Buffer *src, const vImage_Buffer *dest, const PixelMap *m,
                              const void *backColor, size_t bpp) {
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
    // rowBytes is not checked: the probe got 0 for short rows, and for rowBytes 0. The return code and the stride
    // match macOS; bytes of overlapping rows can differ, because macOS writes rows in another order.
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    bool srcEmpty = src->width == 0 || src->height == 0;
    if (!dest->data || (!srcEmpty && !src->data))
        return kvImageNullPointerArgument;

    // The header says these functions do not work in place. The probe's overlapping results depended on the order in
    // which macOS walks the buffers, so overlapping buffers are read from a copy instead.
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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
// dest sets the size of the region processed (the top left of src), and a larger dest is an error. The horizontal
// reflection ignores every flag bit. The vertical one refuses all but DoNotTile, unless GetTempBufferSize is set.
static vImage_Error reflect(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags, size_t bpp,
                            bool horizontal) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (!dimensions_supported(src, dest))
        return kvImageInvalidParameter;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    PixelMap m = { 0, 1, 0, 0, 0, 1 };
    if (horizontal) {
        m.ix0 = (int64_t)dest->width - 1;
        m.ixStepX = -1;
    } else {
        if (flags & kvImageGetTempBufferSize)
            return 0;   // no temporary buffer, and no complaint about other flags
        if (flags & ~(vImage_Flags)kvImageDoNotTile)
            return kvImageUnknownFlagsBit;
        m.iy0 = (int64_t)dest->height - 1;
        m.iyStepY = -1;
    }
    // macOS crashes on NULL data here; transform() returns an error.
    return transform(src, dest, &m, NULL, bpp);
}

static bool covered(const PixelMap *m, const vImage_Buffer *src, int64_t x, int64_t y) {
    int64_t ix = m->ix0 + x * m->ixStepX + y * m->ixStepY, iy = m->iy0 + x * m->iyStepX + y * m->iyStepY;
    return ix >= 0 && ix < (int64_t)src->width && iy >= 0 && iy < (int64_t)src->height;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
// Rotation about the common centre, counterclockwise by rotation * 90 degrees. Offsets from a centre are doubled so
// that they stay integers. When the parities do not allow exact centring, the rotated image is placed with its offset
// rounded down in dest coordinates. Every flag bit is ignored, GetTempBufferSize included.
// defaultColor is used when backColor is NULL, and is itself NULL for the types the header declares nonnull.
static vImage_Error rotate90(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotation,
                             const void *backColor, const void *defaultColor, size_t bpp) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
    // NULL data is reported before a bad rotationConstant.
    // Checked even when dest is empty. Assumption, not probed: an empty src needs no data.
    if (!dest->data || (!src->data && src->width != 0 && src->height != 0))
        return kvImageNullPointerArgument;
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
    // The size of the rotated image. Its parity against dest decides the rounding of each offset.
    int64_t rw = (int64_t)(rotation & 1 ? src->height : src->width);
    int64_t rh = (int64_t)(rotation & 1 ? src->width : src->height);
    int64_t ox = (rw - (int64_t)dest->width) & 1, oy = (rh - (int64_t)dest->height) & 1;
    int64_t dx = rw - (int64_t)dest->width - ox, dy = rh - (int64_t)dest->height - oy;    // twice the offsets
    // Source position of rotated pixel (0, 0).
    PixelMap m = {
        rotation == 1 || rotation == 2 ? (int64_t)src->width - 1 : 0, r[0], r[1],
        rotation >= 2 ? (int64_t)src->height - 1 : 0, r[2], r[3],
    };
    m.ix0 += (r[0] * dx + r[1] * dy) / 2;
    m.iy0 += (r[2] * dx + r[3] * dy) / 2;
    if (!backColor) {
        backColor = defaultColor;
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
        // only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
        // macOS returns 0 when the source covers dest, the only case probed for the nonnull types.
        if (!backColor && dest->width != 0 && dest->height != 0 &&
            !(covered(&m, src, 0, 0) && covered(&m, src, (int64_t)dest->width - 1, (int64_t)dest->height - 1)))
            return kvImageNullPointerArgument;
    }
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
#define ROTATE(format, type, pointer, fallback, bpp) \
    vImage_Error vImageRotate90_##format(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant, \
                                         type backColor, vImage_Flags flags) { \
        (void)flags; \
        return rotate90(src, dest, rotationConstant, pointer, fallback, bpp); \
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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM30). Tests of this file: tests/src/vimage_rotate_reflect.c.
// The NULL backColor values the probe saw for the two array types that are not declared nonnull. The CbCr16F one
// reads like a byte swapped 1.0, but it is what macOS writes.
static const uint16_t default_cbcr16f[2] = { 0x003c, 0x003c };
static const uint16_t default_argb16f[4] = { 0x3c00, 0x3c00, 0x3c00, 0x3c00 };

ROTATE(Planar8, Pixel_8, &backColor, NULL, 1)
ROTATE(Planar16U, Pixel_16U, &backColor, NULL, 2)
ROTATE(PlanarF, Pixel_F, &backColor, NULL, 4)
ROTATE(Planar16F, const Pixel_16F, &backColor, NULL, 2)
ROTATE(CbCr16F, const Pixel_16F16F, backColor, default_cbcr16f, 4)
ROTATE(ARGB8888, const Pixel_8888, backColor, NULL, 4)
ROTATE(ARGB16U, const Pixel_ARGB_16U, backColor, NULL, 8)
ROTATE(ARGB16S, const Pixel_ARGB_16S, backColor, NULL, 8)
ROTATE(ARGB16F, const Pixel_ARGB_16F, backColor, default_argb16f, 8)
ROTATE(ARGBFFFF, const Pixel_FFFF, backColor, NULL, 16)
