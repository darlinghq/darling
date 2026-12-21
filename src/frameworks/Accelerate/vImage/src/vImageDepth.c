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

// Depth and layout conversions. The formulae are those of the SDK's vImage Conversion.h. Comments marked
// GUESS note results that neither the header nor the documentation specifies.

#include <Accelerate/vImage.h>
#include <math.h>
#include <string.h>
#include "vImageInternal.h"

// The documented formulae are evaluated as written, without fusing a multiply and an add.
#pragma STDC FP_CONTRACT OFF

typedef union { uint8_t u8; uint16_t u16; int16_t s16; float f; } Sample;

// One channel: a plane, one component of an interleaved buffer, or a constant value used for every pixel.
typedef struct {
    const vImage_Buffer *buf;
    size_t offset, step;
    const void *constant;
} Port;

#define PLANE(b, size)          { (b), 0, (size), NULL }
#define PART(b, k, n, size)     { (b), (k) * (size), (n) * (size), NULL }
#define CONSTANT(p)             { NULL, 0, 0, (p) }

// Computes one output pixel from one input pixel; every input channel is read before any output is written.
typedef void (*Kernel)(const Sample in[4], Sample out[4], const void *ctx);

// Flags accepted where the header does not restrict them (LENIENT, as for the other planar converters, see
// vImageLegacy.c), and where it names the only ones and documents kvImageUnknownFlagsBit for the rest:
// kvImageDoNotTile with kvImageGetTempBufferSize (STRICT), or alone (TILE).
#define LENIENT_FLAGS ((vImage_Flags)(0xfff & ~(kvImageLeaveAlphaUnchanged | kvImageHighQualityResampling)))
#define STRICT_FLAGS  ((vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
#define TILE_FLAGS    ((vImage_Flags)kvImageDoNotTile)

// *work is set when there are pixels to convert. The destinations must agree in size and no source may be
// smaller than them. rowBytes is not validated: macOS accepts a short one in its planar converters (observed,
// see vImageLegacy.c), which valid_buffer_bounds of vImageOps.c would refuse.
static vImage_Error check(const Port *src, int nsrc, const Port *dst, int ndst, vImage_Flags flags,
                          vImage_Flags allowed, int *work) {
    *work = 0;
    for (int i = 0; i < nsrc; i++) {
        if (!src[i].buf && !src[i].constant)
            return kvImageNullPointerArgument;
    }
    for (int i = 0; i < ndst; i++) {
        if (!dst[i].buf)
            return kvImageNullPointerArgument;
    }
    if (flags & ~allowed)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;

    vImagePixelCount width = dst[0].buf->width, height = dst[0].buf->height;
    for (int i = 1; i < ndst; i++) {
        if (dst[i].buf->width != width || dst[i].buf->height != height)
            return kvImageBufferSizeMismatch;
    }
    for (int i = 0; i < nsrc; i++) {
        if (src[i].buf && (width > src[i].buf->width || height > src[i].buf->height))
            return kvImageRoiLargerThanInputBuffer;
    }
    if (width == 0 || height == 0)
        return kvImageNoError;
    for (int i = 0; i < nsrc; i++) {
        if (src[i].buf && !src[i].buf->data)
            return kvImageNullPointerArgument;
    }
    for (int i = 0; i < ndst; i++) {
        if (!dst[i].buf->data)
            return kvImageNullPointerArgument;
    }
    *work = 1;
    return kvImageNoError;
}

static void run(const Port *src, int nsrc, size_t srcSize, const Port *dst, int ndst, size_t dstSize,
                Kernel kernel, const void *ctx) {
    vImagePixelCount width = dst[0].buf->width, height = dst[0].buf->height;
    // An in-place conversion to wider pixels has to walk each row backwards.
    int reverse = 0;
    for (int i = 0; i < nsrc; i++) {
        for (int j = 0; j < ndst; j++) {
            if (src[i].buf && src[i].buf->data == dst[j].buf->data && dst[j].step > src[i].step)
                reverse = 1;
        }
    }
    for (vImagePixelCount y = 0; y < height; y++) {
        for (vImagePixelCount n = 0; n < width; n++) {
            vImagePixelCount x = reverse ? width - 1 - n : n;
            Sample in[4] = {{0}}, out[4] = {{0}};
            for (int i = 0; i < nsrc; i++) {
                const uint8_t *p = src[i].constant ? src[i].constant
                    : (const uint8_t *)src[i].buf->data + y * src[i].buf->rowBytes + src[i].offset + x * src[i].step;
                memcpy(&in[i], p, srcSize);
            }
            kernel(in, out, ctx);
            for (int i = 0; i < ndst; i++) {
                uint8_t *p = (uint8_t *)dst[i].buf->data + y * dst[i].buf->rowBytes + dst[i].offset + x * dst[i].step;
                memcpy(p, &out[i], dstSize);
            }
        }
    }
}

static vImage_Error convert(const Port *src, int nsrc, size_t srcSize, const Port *dst, int ndst, size_t dstSize,
                            vImage_Flags flags, vImage_Flags allowed, Kernel kernel, const void *ctx) {
    int work;
    vImage_Error error = check(src, nsrc, dst, ndst, flags, allowed, &work);
    if (work)
        run(src, nsrc, srcSize, dst, ndst, dstSize, kernel, ctx);
    return error;
}

// Defines a kernel that applies the same operation to each channel c.
#define EACH_CHANNEL(name, ...) \
    static void name(const Sample in[4], Sample out[4], const void *ctx) { \
        (void)ctx; \
        for (int c = 0; c < 4; c++) { __VA_ARGS__; } \
    }

// Moving channels without changing their depth; the ports give the order.
EACH_CHANNEL(copy_kernel, out[c] = in[c])

// ---- floating point layouts ----

vImage_Error vImageConvert_ARGBFFFFtoPlanarF(const vImage_Buffer *srcARGB, const vImage_Buffer *destA,
        const vImage_Buffer *destR, const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags) {
    const Port src[] = { PART(srcARGB, 0, 4, 4), PART(srcARGB, 1, 4, 4), PART(srcARGB, 2, 4, 4), PART(srcARGB, 3, 4, 4) };
    const Port dst[] = { PLANE(destA, 4), PLANE(destR, 4), PLANE(destG, 4), PLANE(destB, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, LENIENT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFtoARGBFFFF(const vImage_Buffer *srcA, const vImage_Buffer *srcR,
        const vImage_Buffer *srcG, const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port src[] = { PLANE(srcA, 4), PLANE(srcR, 4), PLANE(srcG, 4), PLANE(srcB, 4) };
    const Port dst[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, LENIENT_FLAGS, copy_kernel, NULL);
}

// The colour channels of an XRGB (first = 1) or BGRX (red = 2, green = 1, blue = 0) buffer.
static vImage_Error four_to_planes(const vImage_Buffer *src4, int r, int g, int b, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags) {
    const Port src[] = { PART(src4, r, 4, 4), PART(src4, g, 4, 4), PART(src4, b, 4, 4) };
    const Port dst[] = { PLANE(red, 4), PLANE(green, 4), PLANE(blue, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_XRGBFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags) {
    return four_to_planes(src, 1, 2, 3, red, green, blue, flags);
}

vImage_Error vImageConvert_BGRXFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *blue,
        const vImage_Buffer *green, const vImage_Buffer *red, vImage_Flags flags) {
    return four_to_planes(src, 2, 1, 0, red, green, blue, flags);
}

vImage_Error vImageConvert_PlanarFToXRGBFFFF(Pixel_F alpha, const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port src[] = { CONSTANT(&alpha), PLANE(red, 4), PLANE(green, 4), PLANE(blue, 4) };
    const Port dst[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFToBGRXFFFF(const vImage_Buffer *blue, const vImage_Buffer *green,
        const vImage_Buffer *red, Pixel_F alpha, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port src[] = { PLANE(blue, 4), PLANE(green, 4), PLANE(red, 4), CONSTANT(&alpha) };
    const Port dst[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFtoRGBFFF(const vImage_Buffer *planarRed, const vImage_Buffer *planarGreen,
        const vImage_Buffer *planarBlue, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    const Port src[] = { PLANE(planarRed, 4), PLANE(planarGreen, 4), PLANE(planarBlue, 4) };
    const Port dst[] = { PART(rgbDest, 0, 3, 4), PART(rgbDest, 1, 3, 4), PART(rgbDest, 2, 3, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, LENIENT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_RGBFFFtoPlanarF(const vImage_Buffer *rgbSrc, const vImage_Buffer *redDest,
        const vImage_Buffer *greenDest, const vImage_Buffer *blueDest, vImage_Flags flags) {
    const Port src[] = { PART(rgbSrc, 0, 3, 4), PART(rgbSrc, 1, 3, 4), PART(rgbSrc, 2, 3, 4) };
    const Port dst[] = { PLANE(redDest, 4), PLANE(greenDest, 4), PLANE(blueDest, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, LENIENT_FLAGS, copy_kernel, NULL);
}

// Drops the fourth channel; r, g and b are the positions of the colours in the source pixel.
static vImage_Error four_to_three_f(const vImage_Buffer *src4, int r, int g, int b, const vImage_Buffer *dest,
        vImage_Flags flags) {
    const Port src[] = { PART(src4, r, 4, 4), PART(src4, g, 4, 4), PART(src4, b, 4, 4) };
    const Port dst[] = { PART(dest, 0, 3, 4), PART(dest, 1, 3, 4), PART(dest, 2, 3, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, LENIENT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_ARGBFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return four_to_three_f(src, 1, 2, 3, dest, flags);
}

vImage_Error vImageConvert_RGBAFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return four_to_three_f(src, 0, 1, 2, dest, flags);
}

vImage_Error vImageConvert_BGRAFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return four_to_three_f(src, 2, 1, 0, dest, flags);
}

// in = { alpha, red, green, blue }
EACH_CHANNEL(premultiply_f_kernel, out[c].f = c == 0 ? in[0].f : in[c].f * in[0].f)

// Adds an alpha channel; a, r, g and b are the positions in the destination pixel.
static vImage_Error rgb_to_four_f(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha,
        const vImage_Buffer *dest, int a, int r, int g, int b, bool premultiply, vImage_Flags flags) {
    Port src[] = { CONSTANT(&alpha), PART(rgbSrc, 0, 3, 4), PART(rgbSrc, 1, 3, 4), PART(rgbSrc, 2, 3, 4) };
    if (aSrc)
        src[0] = (Port)PLANE(aSrc, 4);
    const Port dst[] = { PART(dest, a, 4, 4), PART(dest, r, 4, 4), PART(dest, g, 4, 4), PART(dest, b, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, TILE_FLAGS, premultiply ? premultiply_f_kernel : copy_kernel, NULL);
}

vImage_Error vImageConvert_RGBFFFtoARGBFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha,
        const vImage_Buffer *argbDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_f(rgbSrc, aSrc, alpha, argbDest, 0, 1, 2, 3, premultiply, flags);
}

vImage_Error vImageConvert_RGBFFFtoRGBAFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha,
        const vImage_Buffer *rgbaDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_f(rgbSrc, aSrc, alpha, rgbaDest, 3, 0, 1, 2, premultiply, flags);
}

vImage_Error vImageConvert_RGBFFFtoBGRAFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha,
        const vImage_Buffer *bgraDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_f(rgbSrc, aSrc, alpha, bgraDest, 3, 2, 1, 0, premultiply, flags);
}

vImage_Error vImageConvert_ChunkyToPlanarF(const void *srcChannels[], const vImage_Buffer *destPlanarBuffers[],
        unsigned int channelCount, size_t srcStrideBytes, vImagePixelCount srcWidth, vImagePixelCount srcHeight,
        size_t srcRowBytes, vImage_Flags flags) {
    if (!srcChannels || !destPlanarBuffers)
        return kvImageNullPointerArgument;
    // Every channel is checked before the first one is written.
    for (int pass = 0; pass < 2; pass++) {
        for (unsigned int i = 0; i < channelCount; i++) {
            const vImage_Buffer channel = { (void *)srcChannels[i], srcHeight, srcWidth, srcRowBytes };
            const Port src = { &channel, 0, srcStrideBytes, NULL };
            const Port dst = PLANE(destPlanarBuffers[i], 4);
            int work;
            vImage_Error error = check(&src, 1, &dst, 1, flags, LENIENT_FLAGS, &work);
            if (error != kvImageNoError)
                return error;
            if (i > 0 && !(flags & kvImageGetTempBufferSize) &&
                (dst.buf->width != destPlanarBuffers[0]->width || dst.buf->height != destPlanarBuffers[0]->height))
                return kvImageBufferSizeMismatch;
            if (pass == 1 && work)
                run(&src, 1, 4, &dst, 1, 4, copy_kernel, NULL);
        }
    }
    return kvImageNoError;
}

// ---- 16-bit layouts ----

vImage_Error vImageConvert_ARGB16UtoPlanar16U(const vImage_Buffer *argbSrc, const vImage_Buffer *aDest,
        const vImage_Buffer *rDest, const vImage_Buffer *gDest, const vImage_Buffer *bDest, vImage_Flags flags) {
    const Port src[] = { PART(argbSrc, 0, 4, 2), PART(argbSrc, 1, 4, 2), PART(argbSrc, 2, 4, 2), PART(argbSrc, 3, 4, 2) };
    const Port dst[] = { PLANE(aDest, 2), PLANE(rDest, 2), PLANE(gDest, 2), PLANE(bDest, 2) };
    return convert(src, 4, 2, dst, 4, 2, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_Planar16UtoARGB16U(const vImage_Buffer *aSrc, const vImage_Buffer *rSrc,
        const vImage_Buffer *gSrc, const vImage_Buffer *bSrc, const vImage_Buffer *argbDest, vImage_Flags flags) {
    const Port src[] = { PLANE(aSrc, 2), PLANE(rSrc, 2), PLANE(gSrc, 2), PLANE(bSrc, 2) };
    const Port dst[] = { PART(argbDest, 0, 4, 2), PART(argbDest, 1, 4, 2), PART(argbDest, 2, 4, 2), PART(argbDest, 3, 4, 2) };
    return convert(src, 4, 2, dst, 4, 2, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_RGB16UtoPlanar16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *rDest,
        const vImage_Buffer *gDest, const vImage_Buffer *bDest, vImage_Flags flags) {
    const Port src[] = { PART(rgbSrc, 0, 3, 2), PART(rgbSrc, 1, 3, 2), PART(rgbSrc, 2, 3, 2) };
    const Port dst[] = { PLANE(rDest, 2), PLANE(gDest, 2), PLANE(bDest, 2) };
    return convert(src, 3, 2, dst, 3, 2, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_Planar16UtoRGB16U(const vImage_Buffer *rSrc, const vImage_Buffer *gSrc,
        const vImage_Buffer *bSrc, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    const Port src[] = { PLANE(rSrc, 2), PLANE(gSrc, 2), PLANE(bSrc, 2) };
    const Port dst[] = { PART(rgbDest, 0, 3, 2), PART(rgbDest, 1, 3, 2), PART(rgbDest, 2, 3, 2) };
    return convert(src, 3, 2, dst, 3, 2, flags, STRICT_FLAGS, copy_kernel, NULL);
}

static vImage_Error four_to_three_u16(const vImage_Buffer *src4, int r, int g, int b, const vImage_Buffer *dest,
        vImage_Flags flags) {
    const Port src[] = { PART(src4, r, 4, 2), PART(src4, g, 4, 2), PART(src4, b, 4, 2) };
    const Port dst[] = { PART(dest, 0, 3, 2), PART(dest, 1, 3, 2), PART(dest, 2, 3, 2) };
    return convert(src, 3, 2, dst, 3, 2, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_ARGB16UtoRGB16U(const vImage_Buffer *argbSrc, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    return four_to_three_u16(argbSrc, 1, 2, 3, rgbDest, flags);
}

// The header repeats the ARGB pseudocode for these two; the channel order follows their names.
vImage_Error vImageConvert_RGBA16UtoRGB16U(const vImage_Buffer *rgbaSrc, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    return four_to_three_u16(rgbaSrc, 0, 1, 2, rgbDest, flags);
}

vImage_Error vImageConvert_BGRA16UtoRGB16U(const vImage_Buffer *bgraSrc, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    return four_to_three_u16(bgraSrc, 2, 1, 0, rgbDest, flags);
}

// in = { alpha, red, green, blue }
EACH_CHANNEL(premultiply_u16_kernel,
    out[c].u16 = c == 0 ? in[0].u16 : (uint16_t)(((uint32_t)in[0].u16 * in[c].u16 + 32767u) / 65535u))

static vImage_Error rgb_to_four_u16(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha,
        const vImage_Buffer *dest, int a, int r, int g, int b, bool premultiply, vImage_Flags flags) {
    Port src[] = { CONSTANT(&alpha), PART(rgbSrc, 0, 3, 2), PART(rgbSrc, 1, 3, 2), PART(rgbSrc, 2, 3, 2) };
    if (aSrc)
        src[0] = (Port)PLANE(aSrc, 2);
    const Port dst[] = { PART(dest, a, 4, 2), PART(dest, r, 4, 2), PART(dest, g, 4, 2), PART(dest, b, 4, 2) };
    return convert(src, 4, 2, dst, 4, 2, flags, STRICT_FLAGS, premultiply ? premultiply_u16_kernel : copy_kernel, NULL);
}

vImage_Error vImageConvert_RGB16UtoARGB16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha,
        const vImage_Buffer *argbDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_u16(rgbSrc, aSrc, alpha, argbDest, 0, 1, 2, 3, premultiply, flags);
}

vImage_Error vImageConvert_RGB16UtoRGBA16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha,
        const vImage_Buffer *rgbaDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_u16(rgbSrc, aSrc, alpha, rgbaDest, 3, 0, 1, 2, premultiply, flags);
}

vImage_Error vImageConvert_RGB16UtoBGRA16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha,
        const vImage_Buffer *bgraDest, bool premultiply, vImage_Flags flags) {
    return rgb_to_four_u16(rgbSrc, aSrc, alpha, bgraDest, 3, 2, 1, 0, premultiply, flags);
}
