/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Private interface between the pixel format conversion core (vImageConvertCore.c, no CoreGraphics) and the vImage API
// (vImageConverter.c, vImageUtilities.c).
#ifndef VIMAGE_INTERNAL_H
#define VIMAGE_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>

// The functions shared between the files of the library are not exported.
#define VI_PRIVATE __attribute__((visibility("hidden")))

// Where an element of 1, 2 or 4 bytes goes in (or comes from) a uint32_t variable that holds its value: the low bytes.
#define VI_LOW_BYTES(value, size) \
    ((uint8_t *)&(value) + (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? sizeof(uint32_t) - (size) : 0))

// binary16 (vImageLegacy.c): nearest, ties to even; a NaN comes out quiet with its top payload bits.
VI_PRIVATE float half_to_float(uint16_t half);
VI_PRIVATE uint16_t float_to_half(float value);

// The body of vImageBoxConvolve_ARGB8888 (vImageLegacy.c) for 1 or 4 channels; returns a vImage_Error.
struct vImage_Buffer;
VI_PRIVATE ssize_t vImageBoxConvolveChannels(const struct vImage_Buffer *src, const struct vImage_Buffer *dest,
    unsigned long srcOffsetToROI_X, unsigned long srcOffsetToROI_Y, uint32_t kernel_height, uint32_t kernel_width,
    const uint8_t *backgroundColor, uint32_t flags, size_t channels);

VI_PRIVATE uint16_t float_to_half(float value);

// The ordered dithers' noise at a pixel (vImagePacked.c).
VI_PRIVATE unsigned dither_noise(int dither, unsigned long x, unsigned long y);

// The bits of a YpCbCr type's samples, 0 for a type that does not exist (vImageYpCbCr.c).
VI_PRIVATE int ypcbcr_depth(int type);

// x / 2^bits, to nearest with ties upwards.
static inline int64_t shift_round(int64_t x, int bits) {
    return (x + ((int64_t)1 << (bits - 1))) >> bits;
}

// Colour spaces the converter can convert between (by the exact matrices and curves of the named spaces).
typedef enum {
    VISpaceInvalid = 0,
    VISpaceSRGB,            // also device RGB and NULL
    VISpaceLinearSRGB,
    VISpaceP3,              // Display P3
    VISpaceLinearP3,
    VISpaceAdobeRGB,
    VISpaceGenericRGB,
    VISpaceGenericRGBLinear,
    VISpaceGray22,          // device gray and generic gray gamma 2.2 (the sRGB curve, as the original uses)
    VISpaceGray18,          // generic gray
    VISpaceLinearGray
} VISpace;

// kCGBitmapFloatInfoMask of CGImage.h
#define VI_BITMAP_FLOAT_INFO_MASK 0x0F00u

// CGImageAlphaInfo values
enum { VIAlphaNone = 0, VIAlphaPremultipliedLast = 1, VIAlphaPremultipliedFirst = 2, VIAlphaLast = 3, VIAlphaFirst = 4,
       VIAlphaNoneSkipLast = 5, VIAlphaNoneSkipFirst = 6, VIAlphaOnly = 7 };
// CGBitmapInfo byte order values
enum { VIOrderDefault = 0x0000, VIOrder16Little = 0x1000, VIOrder32Little = 0x2000, VIOrder16Big = 0x3000, VIOrder32Big = 0x4000 };

typedef struct {
    uint32_t bpc, bpp;
    uint32_t alphaInfo;     // VIAlpha*
    uint32_t order;         // VIOrder*
    bool isFloat;
    VISpace space;
    bool hasDecode;
    double decode[6];       // min, max per colour component
} VIFormat;

static inline bool VIFormatHasAlpha(const VIFormat *f) {
    return f->alphaInfo == VIAlphaPremultipliedLast || f->alphaInfo == VIAlphaPremultipliedFirst || f->alphaInfo == VIAlphaLast || f->alphaInfo == VIAlphaFirst;
}
static inline bool VIFormatIsGray(const VIFormat *f) { return f->space == VISpaceGray22 || f->space == VISpaceGray18 || f->space == VISpaceLinearGray; }

static inline uint8_t clamp_round_u8(float val) {
    if (!(val > 0.0f))     // also NaN
        return 0;
    if (val >= 255.0f)
        return 255;
    return (uint8_t)(val + 0.5f);
}

// The error code for a format that cannot be described (kvImageInvalidImageFormat) or 0.
VI_PRIVATE int VIFormatCheck(const VIFormat *f);

typedef struct VIColorPlan VIColorPlan;
// A conversion between two formats; bg holds the background colour (in the destination space, one value per colour component) or NULL.
VI_PRIVATE VIColorPlan *VIPlanCreate(const VIFormat *src, const VIFormat *dst, const double *bg);
VI_PRIVATE void VIPlanDestroy(VIColorPlan *plan);
// Converts width x height pixels. The rows of src and dst may alias exactly.
VI_PRIVATE void VIPlanRun(const VIColorPlan *plan, const void *src, size_t srcRowBytes, void *dst, size_t dstRowBytes, size_t width, size_t height);

// Buffer checks shared by the pixel functions (vImageOps.c).
struct vImage_Buffer;
VI_PRIVATE bool buffers_overlap(const struct vImage_Buffer *a, size_t a_bpp, const struct vImage_Buffer *b, size_t b_bpp);
VI_PRIVATE bool stage_buffer_copy(const struct vImage_Buffer *src, unsigned long rows, unsigned long cols, size_t bpp,
                                  uint8_t **alloc_out, const uint8_t **base_out, size_t *stride_out);

#endif
