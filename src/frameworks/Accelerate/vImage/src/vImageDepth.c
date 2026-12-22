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
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// Depth and layout conversions. The formulae are those of the SDK's vImage Conversion.h. What neither the header
// nor the documentation specifies follows guest probe G-XM35 (the exported functions called in a Darling guest,
// results only, arm64).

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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// The flags macOS accepts, per function (G-XM35); every other bit gives kvImageUnknownFlagsBit. STRICT is the most
// common set. DIAG adds kvImagePrintDiagnosticsToConsole, NO_TEMP has that instead of GetTempBufferSize, and the
// functions with ANY ignore unknown bits. kvImageGetTempBufferSize returns 0 wherever it is accepted.
#define STRICT_FLAGS  ((vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
#define DIAG_FLAGS    (STRICT_FLAGS | kvImagePrintDiagnosticsToConsole)
#define NO_TEMP_FLAGS ((vImage_Flags)(kvImageDoNotTile | kvImagePrintDiagnosticsToConsole))
#define TILE_FLAGS    ((vImage_Flags)kvImageDoNotTile)
#define ANY_FLAGS     (~(vImage_Flags)0)

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// *work is set when there are pixels to convert. The destinations must agree in size and no source may be
// smaller than them. rowBytes is not validated: macOS accepts a short one (see also vImageLegacy.c), which
// valid_buffer_bounds of vImageOps.c would refuse. A wrong size wins over a bad flag and over
// kvImageGetTempBufferSize. G-XM35 showed that order for Planar8toPlanar16F, ARGB16UToARGB8888 and the dither-mode
// cases, and short rowBytes for Planar8To16U only; for the rest both are extrapolated. macOS crashes on NULL data;
// an error is returned here.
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
    vImagePixelCount width = dst[0].buf->width, height = dst[0].buf->height;
    for (int i = 1; i < ndst; i++) {
        if (dst[i].buf->width != width || dst[i].buf->height != height)
            return kvImageBufferSizeMismatch;
    }
    for (int i = 0; i < nsrc; i++) {
        if (src[i].buf && (width > src[i].buf->width || height > src[i].buf->height))
            return kvImageRoiLargerThanInputBuffer;
    }
    if (flags & ~allowed)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;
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

// For unequal destinations macOS returns 0 from this function and from ChunkyToPlanarF, and writes past the
// narrower plane. Both return kvImageBufferSizeMismatch here.
vImage_Error vImageConvert_ARGBFFFFtoPlanarF(const vImage_Buffer *srcARGB, const vImage_Buffer *destA,
        const vImage_Buffer *destR, const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags) {
    const Port src[] = { PART(srcARGB, 0, 4, 4), PART(srcARGB, 1, 4, 4), PART(srcARGB, 2, 4, 4), PART(srcARGB, 3, 4, 4) };
    const Port dst[] = { PLANE(destA, 4), PLANE(destR, 4), PLANE(destG, 4), PLANE(destB, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, STRICT_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFtoARGBFFFF(const vImage_Buffer *srcA, const vImage_Buffer *srcR,
        const vImage_Buffer *srcG, const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port src[] = { PLANE(srcA, 4), PLANE(srcR, 4), PLANE(srcG, 4), PLANE(srcB, 4) };
    const Port dst[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, ANY_FLAGS, copy_kernel, NULL);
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
    return convert(src, 4, 4, dst, 4, 4, flags, ANY_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFToBGRXFFFF(const vImage_Buffer *blue, const vImage_Buffer *green,
        const vImage_Buffer *red, Pixel_F alpha, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port src[] = { PLANE(blue, 4), PLANE(green, 4), PLANE(red, 4), CONSTANT(&alpha) };
    const Port dst[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    return convert(src, 4, 4, dst, 4, 4, flags, ANY_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_PlanarFtoRGBFFF(const vImage_Buffer *planarRed, const vImage_Buffer *planarGreen,
        const vImage_Buffer *planarBlue, const vImage_Buffer *rgbDest, vImage_Flags flags) {
    const Port src[] = { PLANE(planarRed, 4), PLANE(planarGreen, 4), PLANE(planarBlue, 4) };
    const Port dst[] = { PART(rgbDest, 0, 3, 4), PART(rgbDest, 1, 3, 4), PART(rgbDest, 2, 3, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, ANY_FLAGS, copy_kernel, NULL);
}

vImage_Error vImageConvert_RGBFFFtoPlanarF(const vImage_Buffer *rgbSrc, const vImage_Buffer *redDest,
        const vImage_Buffer *greenDest, const vImage_Buffer *blueDest, vImage_Flags flags) {
    const Port src[] = { PART(rgbSrc, 0, 3, 4), PART(rgbSrc, 1, 3, 4), PART(rgbSrc, 2, 3, 4) };
    const Port dst[] = { PLANE(redDest, 4), PLANE(greenDest, 4), PLANE(blueDest, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, ANY_FLAGS, copy_kernel, NULL);
}

// Drops the fourth channel; r, g and b are the positions of the colours in the source pixel.
static vImage_Error four_to_three_f(const vImage_Buffer *src4, int r, int g, int b, const vImage_Buffer *dest,
        vImage_Flags flags) {
    const Port src[] = { PART(src4, r, 4, 4), PART(src4, g, 4, 4), PART(src4, b, 4, 4) };
    const Port dst[] = { PART(dest, 0, 3, 4), PART(dest, 1, 3, 4), PART(dest, 2, 3, 4) };
    return convert(src, 3, 4, dst, 3, 4, flags, ANY_FLAGS, copy_kernel, NULL);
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
            vImage_Error error = check(&src, 1, &dst, 1, flags, ANY_FLAGS, &work);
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
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
    // macOS takes the width from aDest alone. A wider colour plane is accepted like that; a narrower one, which it
    // would write past, is left to the size check.
    const vImage_Buffer *colour[3] = { rDest, gDest, bDest };
    vImage_Buffer clipped[3];
    for (int i = 0; aDest && i < 3; i++) {
        if (colour[i] && colour[i]->height == aDest->height && colour[i]->width > aDest->width) {
            clipped[i] = *colour[i];
            clipped[i].width = aDest->width;
            colour[i] = &clipped[i];
        }
    }
    const Port src[] = { PART(argbSrc, 0, 4, 2), PART(argbSrc, 1, 4, 2), PART(argbSrc, 2, 4, 2), PART(argbSrc, 3, 4, 2) };
    const Port dst[] = { PLANE(aDest, 2), PLANE(colour[0], 2), PLANE(colour[1], 2), PLANE(colour[2], 2) };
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

// ---- 8-bit and floating point ----

// min and max are indexed by channel in the order of the interleaved pixel. raw is the channel that holds
// a constant already in the destination depth, or -1. For 8-bit to float it is max[raw] (a Pixel_F cannot
// travel as an 8-bit sample).
typedef struct {
    float min[4], max[4];
    int raw;
    uint8_t permute[4];
} Range;

static Range range_of(const float *max, const float *min, int raw) {
    Range r = { {0}, {0}, raw, { 0, 1, 2, 3 } };
    for (int c = 0; c < 4; c++) {
        if (c != raw) {
            r.min[c] = min[c];
            r.max[c] = max[c];
        }
    }
    return r;
}

static Range range_single(float max, float min) {
    const float maxes[4] = { max, max, max, max }, mins[4] = { min, min, min, min };
    return range_of(maxes, mins, -1);
}

static void u8_to_f_kernel(const Sample in[4], Sample out[4], const void *ctx) {
    const Range *r = ctx;
    for (int c = 0; c < 4; c++) {
        if (c == r->raw) // the constant alpha, already a float
            out[c].f = r->max[c];
        else // the division by the double constant 255.0 is as written in the header
            out[c].f = (float)((r->max[c] - r->min[c]) * (float)in[c].u8 / 255.0 + r->min[c]);
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// SATURATED_CLIP_0_to_255(255 * (v - min) / (max - min) + 0.5). NaN gives 0, and so does max == min (which only
// the ARGB form gets to; the planar ones refuse it).
static uint8_t scaled_u8(float v, float min, float max) {
    if (max == min)
        return 0;
    float scaled = 255.0f * (v - min) / (max - min);
    return isnan(scaled) ? 0 : clamp_round_u8(scaled);
}

EACH_CHANNEL(f_to_u8_kernel, const Range *r = ctx; out[c].u8 = scaled_u8(in[c].f, r->min[c], r->max[c]))

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// ROUND_TO_INTEGER (lrintf) of the value clamped to 0...255. NaN gives 0, also where the header does not say so
// (ARGBFFFFtoPlanar8), and so does 0 / 0 when max == min.
static uint8_t rint_u8(float v) {
    if (!(v > 0.0f))
        return 0;
    return v >= 255.0f ? 255 : (uint8_t)lrintf(v);
}

EACH_CHANNEL(f_to_u8_rint_kernel,
    const Range *r = ctx; out[c].u8 = rint_u8(255.0f * (in[c].f - r->min[c]) / (r->max[c] - r->min[c])))

// The planar to interleaved form, with the header's precomputed slope and offset and its constant channel
// when max == min. A NaN pixel gives 0 in both cases.
static void planar_f_to_u8_kernel(const Sample in[4], Sample out[4], const void *ctx) {
    const Range *r = ctx;
    for (int c = 0; c < 4; c++) {
        float min = r->min[c], max = r->max[c], v = in[c].f;
        if (c == r->raw) {
            out[c] = in[c];
        } else if (isnan(v)) {
            out[c].u8 = 0;
        } else if (max == min) {
            out[c].u8 = rint_u8(255.0f * max);
        } else {
            float a = 255.0f / (max - min);
            float b = min * -a;
            v = fminf(fmaxf(v, fminf(min, max)), fmaxf(min, max));
            out[c].u8 = rint_u8(v * a + b);
        }
    }
}

vImage_Error vImageConvert_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat,
        Pixel_F minFloat, vImage_Flags flags) {
    const Port s = PLANE(src, 1), d = PLANE(dest, 4);
    const Range r = range_single(maxFloat, minFloat);
    return convert(&s, 1, 1, &d, 1, 4, flags, DIAG_FLAGS, u8_to_f_kernel, &r);
}

vImage_Error vImageConvert_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat,
        Pixel_F minFloat, vImage_Flags flags) {
    const Port s = PLANE(src, 4), d = PLANE(dest, 1);
    const Range r = range_single(maxFloat, minFloat);
    int work;
    vImage_Error error = check(&s, 1, &d, 1, flags, DIAG_FLAGS, &work);
    if (work && maxFloat == minFloat)
        return kvImageInvalidParameter;
    if (work)
        run(&s, 1, 4, &d, 1, 1, f_to_u8_kernel, &r);
    return error;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// The ordered dither patterns are not specified, so only kvImageConvert_DitherNone is implemented. macOS returns 0
// for the two ordered modes. A value outside the enum is refused before anything else is looked at; the top four
// bits, where the noise shape goes, do not count. invalid stands for a refused argument of the caller.
static vImage_Error convert_dithered(const Port *src, int n, size_t srcSize, const Port *dst, vImage_Flags flags,
        vImage_Flags allowed, int dither, const uint8_t *permute, bool invalid, Kernel kernel, const void *ctx) {
    if (((uint32_t)dither & 0x0fffffffu) > kvImageConvert_DitherAtkinson)
        return kvImageInvalidParameter;
    int work;
    vImage_Error error = check(src, n, dst, n, flags, allowed, &work);
    if (!work)
        return error;
    if (dither != kvImageConvert_DitherNone || invalid)
        return kvImageInvalidParameter;
    for (int i = 0; permute && i < 4; i++) {
        if (permute[i] > 3)
            return kvImageInvalidParameter;
    }
    run(src, n, srcSize, dst, n, 1, kernel, ctx);
    return kvImageNoError;
}

vImage_Error vImageConvert_PlanarFtoPlanar8_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
        Pixel_F maxFloat, Pixel_F minFloat, int dither, vImage_Flags flags) {
    const Port s = PLANE(src, 4), d = PLANE(dest, 1);
    const Range r = range_single(maxFloat, minFloat);
    return convert_dithered(&s, 1, 4, &d, flags, DIAG_FLAGS, dither, NULL, maxFloat == minFloat, f_to_u8_kernel, &r);
}

static void f_to_u8_permute_kernel(const Sample in[4], Sample out[4], const void *ctx) {
    const Range *r = ctx;
    Sample tmp[4];
    f_to_u8_kernel(in, tmp, ctx);
    for (int c = 0; c < 4; c++)
        out[c] = tmp[r->permute[c] & 3];
}

vImage_Error vImageConvert_ARGBFFFFtoARGB8888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
        const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, int dither, const uint8_t permuteMap[4],
        vImage_Flags flags) {
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
    // macOS accepts a NULL permuteMap here. The probe's input was all zero, so the order it then uses is not known;
    // the channels are kept in place.
    if (!maxFloat || !minFloat)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 4), PART(src, 1, 4, 4), PART(src, 2, 4, 4), PART(src, 3, 4, 4) };
    const Port d[] = { PART(dest, 0, 4, 1), PART(dest, 1, 4, 1), PART(dest, 2, 4, 1), PART(dest, 3, 4, 1) };
    Range r = range_of(maxFloat, minFloat, -1);
    if (permuteMap)
        memcpy(r.permute, permuteMap, 4);
    return convert_dithered(s, 4, 4, d, flags, DIAG_FLAGS, dither, permuteMap, false, f_to_u8_permute_kernel, &r);
}

vImage_Error vImageConvert_ARGB8888toPlanarF(const vImage_Buffer *src, const vImage_Buffer *alpha,
        const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    if (!maxFloat || !minFloat)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 1), PART(src, 1, 4, 1), PART(src, 2, 4, 1), PART(src, 3, 4, 1) };
    const Port d[] = { PLANE(alpha, 4), PLANE(red, 4), PLANE(green, 4), PLANE(blue, 4) };
    const Range r = range_of(maxFloat, minFloat, -1);
    return convert(s, 4, 1, d, 4, 4, flags, ANY_FLAGS, u8_to_f_kernel, &r);
}

vImage_Error vImageConvert_ARGBFFFFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *alpha,
        const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    if (!maxFloat || !minFloat)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 4), PART(src, 1, 4, 4), PART(src, 2, 4, 4), PART(src, 3, 4, 4) };
    const Port d[] = { PLANE(alpha, 1), PLANE(red, 1), PLANE(green, 1), PLANE(blue, 1) };
    const Range r = range_of(maxFloat, minFloat, -1);
    return convert(s, 4, 4, d, 4, 1, flags, ANY_FLAGS, f_to_u8_rint_kernel, &r);
}

// Four planes (one of them possibly a constant) to one interleaved buffer, converting the depth.
static vImage_Error planes_to_four(const Port s[4], size_t srcSize, const vImage_Buffer *dest, size_t dstSize,
        const float *maxFloat, const float *minFloat, int raw, vImage_Flags flags, Kernel kernel) {
    if (!maxFloat || !minFloat)
        return kvImageNullPointerArgument;
    const Port d[] = { PART(dest, 0, 4, dstSize), PART(dest, 1, 4, dstSize), PART(dest, 2, 4, dstSize),
                       PART(dest, 3, 4, dstSize) };
    const Range r = range_of(maxFloat, minFloat, raw);
    return convert(s, 4, srcSize, d, 4, dstSize, flags, STRICT_FLAGS, kernel, &r);
}

vImage_Error vImageConvert_Planar8ToARGBFFFF(const vImage_Buffer *alpha, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    const Port s[] = { PLANE(alpha, 1), PLANE(red, 1), PLANE(green, 1), PLANE(blue, 1) };
    return planes_to_four(s, 1, dest, 4, maxFloat, minFloat, -1, flags, u8_to_f_kernel);
}

static vImage_Error planar8_to_four_f(const Port s[4], const vImage_Buffer *dest, const float *maxFloat,
        const float *minFloat, int a, float alpha, vImage_Flags flags) {
    if (!maxFloat || !minFloat)
        return kvImageNullPointerArgument;
    const Port d[] = { PART(dest, 0, 4, 4), PART(dest, 1, 4, 4), PART(dest, 2, 4, 4), PART(dest, 3, 4, 4) };
    Range r = range_of(maxFloat, minFloat, a);
    r.max[a] = alpha;
    return convert(s, 4, 1, d, 4, 4, flags, STRICT_FLAGS, u8_to_f_kernel, &r);
}

vImage_Error vImageConvert_Planar8ToXRGBFFFF(Pixel_F alpha, const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat,
        vImage_Flags flags) {
    const uint8_t unused = 0;
    const Port s[] = { CONSTANT(&unused), PLANE(red, 1), PLANE(green, 1), PLANE(blue, 1) };
    return planar8_to_four_f(s, dest, maxFloat, minFloat, 0, alpha, flags);
}

vImage_Error vImageConvert_Planar8ToBGRXFFFF(const vImage_Buffer *blue, const vImage_Buffer *green,
        const vImage_Buffer *red, Pixel_F alpha, const vImage_Buffer *dest, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    const uint8_t unused = 0;
    const Port s[] = { PLANE(blue, 1), PLANE(green, 1), PLANE(red, 1), CONSTANT(&unused) };
    return planar8_to_four_f(s, dest, maxFloat, minFloat, 3, alpha, flags);
}

vImage_Error vImageConvert_PlanarFToARGB8888(const vImage_Buffer *alpha, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    const Port s[] = { PLANE(alpha, 4), PLANE(red, 4), PLANE(green, 4), PLANE(blue, 4) };
    return planes_to_four(s, 4, dest, 1, maxFloat, minFloat, -1, flags, planar_f_to_u8_kernel);
}

// The engine copies four bytes per channel here, so the 8-bit constant is widened to a whole sample.
vImage_Error vImageConvert_PlanarFToXRGB8888(Pixel_8 alpha, const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat,
        vImage_Flags flags) {
    const Sample a = { .u8 = alpha };
    const Port s[] = { CONSTANT(&a), PLANE(red, 4), PLANE(green, 4), PLANE(blue, 4) };
    return planes_to_four(s, 4, dest, 1, maxFloat, minFloat, 0, flags, planar_f_to_u8_kernel);
}

vImage_Error vImageConvert_PlanarFToBGRX8888(const vImage_Buffer *blue, const vImage_Buffer *green,
        const vImage_Buffer *red, Pixel_8 alpha, const vImage_Buffer *dest, const Pixel_FFFF maxFloat,
        const Pixel_FFFF minFloat, vImage_Flags flags) {
    const Sample a = { .u8 = alpha };
    const Port s[] = { PLANE(blue, 4), PLANE(green, 4), PLANE(red, 4), CONSTANT(&a) };
    return planes_to_four(s, 4, dest, 1, maxFloat, minFloat, 3, flags, planar_f_to_u8_kernel);
}

// ---- 16-bit integers ----

typedef struct { float offset, scale; } Affine;

EACH_CHANNEL(u16_to_f_kernel, const Affine *a = ctx; out[c].f = (float)in[c].u16 * a->scale + a->offset)
EACH_CHANNEL(s16_to_f_kernel, const Affine *a = ctx; out[c].f = (float)in[c].s16 * a->scale + a->offset)

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// SATURATED_CLIP((v - offset) / scale), rounded to nearest with ties to even. NaN gives 0.
static long unscale(float v, const Affine *a, float low, float high) {
    float r = rintf((v - a->offset) / a->scale);
    if (isnan(r))
        return 0;
    return (long)fminf(fmaxf(r, low), high);
}

EACH_CHANNEL(f_to_u16_kernel, out[c].u16 = (uint16_t)unscale(in[c].f, ctx, 0.0f, 65535.0f))
EACH_CHANNEL(f_to_s16_kernel, out[c].s16 = (int16_t)unscale(in[c].f, ctx, -32768.0f, 32767.0f))

static vImage_Error planar_convert(const vImage_Buffer *src, size_t srcSize, const vImage_Buffer *dest,
        size_t dstSize, vImage_Flags flags, vImage_Flags allowed, Kernel kernel, const void *ctx) {
    const Port s = PLANE(src, srcSize), d = PLANE(dest, dstSize);
    return convert(&s, 1, srcSize, &d, 1, dstSize, flags, allowed, kernel, ctx);
}

#define SCALED_CONVERTER(name, srcSize, dstSize, kernel) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, \
                      vImage_Flags flags) { \
        const Affine a = { offset, scale }; \
        return planar_convert(src, srcSize, dest, dstSize, flags, DIAG_FLAGS, kernel, &a); \
    }

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// The float to integer direction refuses a zero scale.
#define UNSCALED_CONVERTER(name, kernel) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, \
                      vImage_Flags flags) { \
        const Affine a = { offset, scale }; \
        const Port s = PLANE(src, 4), d = PLANE(dest, 2); \
        int work; \
        vImage_Error error = check(&s, 1, &d, 1, flags, DIAG_FLAGS, &work); \
        if (work && scale == 0.0f) \
            return kvImageInvalidParameter; \
        if (work) \
            run(&s, 1, 4, &d, 1, 2, kernel, &a); \
        return error; \
    }

#define CONVERTER(name, srcSize, dstSize, allowed, kernel) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) { \
        return planar_convert(src, srcSize, dest, dstSize, flags, allowed, kernel, NULL); \
    }

SCALED_CONVERTER(vImageConvert_16UToF, 2, 4, u16_to_f_kernel)
SCALED_CONVERTER(vImageConvert_16SToF, 2, 4, s16_to_f_kernel)
UNSCALED_CONVERTER(vImageConvert_FTo16U, f_to_u16_kernel)
UNSCALED_CONVERTER(vImageConvert_FTo16S, f_to_s16_kernel)

static uint16_t widen8(uint8_t v) { return (uint16_t)((v * 65535u + 127u) / 255u); }
static uint8_t narrow16(uint16_t v) { return (uint8_t)((v * 255u + 32767u) / 65535u); }

EACH_CHANNEL(u8_to_u16_kernel, out[c].u16 = widen8(in[c].u8))
EACH_CHANNEL(u16_to_u8_kernel, out[c].u8 = narrow16(in[c].u16))

CONVERTER(vImageConvert_Planar8To16U, 1, 2, DIAG_FLAGS, u8_to_u16_kernel)
CONVERTER(vImageConvert_16UToPlanar8, 2, 1, DIAG_FLAGS, u16_to_u8_kernel)

vImage_Error vImageConvert_Planar16UtoPlanar8_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
        int dither, vImage_Flags flags) {
    const Port s = PLANE(src, 2), d = PLANE(dest, 1);
    return convert_dithered(&s, 1, 2, &d, flags, DIAG_FLAGS, dither, NULL, false, u16_to_u8_kernel, NULL);
}

vImage_Error vImageConvert_RGB16UtoRGB888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
        int dither, vImage_Flags flags) {
    const Port s[] = { PART(src, 0, 3, 2), PART(src, 1, 3, 2), PART(src, 2, 3, 2) };
    const Port d[] = { PART(dest, 0, 3, 1), PART(dest, 1, 3, 1), PART(dest, 2, 3, 1) };
    return convert_dithered(s, 3, 2, d, flags, STRICT_FLAGS, dither, NULL, false, u16_to_u8_kernel, NULL);
}

// Permute the converted channels, then replace those named in copyMask (top is the bit of the first
// destination channel) with the background colour.
typedef struct {
    uint8_t permute[4];
    uint8_t mask, top;
    uint16_t background[4];
} Select;

static void select_u16_to_u8_kernel(const Sample in[4], Sample out[4], const void *ctx) {
    const Select *s = ctx;
    for (int c = 0; c < 4; c++)
        out[c].u8 = (s->mask & (s->top >> c)) ? (uint8_t)s->background[c] : narrow16(in[s->permute[c] & 3].u16);
}

static void select_u8_to_u16_kernel(const Sample in[4], Sample out[4], const void *ctx) {
    const Select *s = ctx;
    for (int c = 0; c < 4; c++)
        out[c].u16 = (s->mask & (s->top >> c)) ? s->background[c] : widen8(in[s->permute[c] & 3].u8);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// n is the number of entries in permuteMap, which is checked after the sizes and flags.
static vImage_Error select_channels(const Port *src, int nsrc, size_t srcSize, const Port *dst, int ndst,
        size_t dstSize, vImage_Flags flags, vImage_Flags allowed, const uint8_t *permuteMap, int n,
        const Select *select, Kernel kernel) {
    int work;
    vImage_Error error = check(src, nsrc, dst, ndst, flags, allowed, &work);
    if (!work)
        return error;
    for (int i = 0; i < n; i++) {
        if (permuteMap[i] > 3)
            return kvImageInvalidParameter;
    }
    run(src, nsrc, srcSize, dst, ndst, dstSize, kernel, select);
    return kvImageNoError;
}

vImage_Error vImageConvert_ARGB16UToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
        const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_8888 backgroundColor, vImage_Flags flags) {
    if (!permuteMap || !backgroundColor)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 2), PART(src, 1, 4, 2), PART(src, 2, 4, 2), PART(src, 3, 4, 2) };
    const Port d[] = { PART(dest, 0, 4, 1), PART(dest, 1, 4, 1), PART(dest, 2, 4, 1), PART(dest, 3, 4, 1) };
    Select sel = { {0}, copyMask, 0x8, {0} };
    memcpy(sel.permute, permuteMap, 4);
    for (int c = 0; c < 4; c++)
        sel.background[c] = backgroundColor[c];
    return select_channels(s, 4, 2, d, 4, 1, flags, STRICT_FLAGS, permuteMap, 4, &sel, select_u16_to_u8_kernel);
}

vImage_Error vImageConvert_RGB16UToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
        const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_8888 backgroundColor, vImage_Flags flags) {
    if (!permuteMap || !backgroundColor)
        return kvImageNullPointerArgument;
    const uint16_t opaque = 65535;
    const Port s[] = { CONSTANT(&opaque), PART(src, 0, 3, 2), PART(src, 1, 3, 2), PART(src, 2, 3, 2) };
    const Port d[] = { PART(dest, 0, 4, 1), PART(dest, 1, 4, 1), PART(dest, 2, 4, 1), PART(dest, 3, 4, 1) };
    Select sel = { {0}, copyMask, 0x8, {0} };
    memcpy(sel.permute, permuteMap, 4);
    for (int c = 0; c < 4; c++)
        sel.background[c] = backgroundColor[c];
    return select_channels(s, 4, 2, d, 4, 1, flags, STRICT_FLAGS, permuteMap, 4, &sel, select_u16_to_u8_kernel);
}

vImage_Error vImageConvert_ARGB8888ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
        const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_ARGB_16U backgroundColor, vImage_Flags flags) {
    if (!permuteMap || !backgroundColor)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 1), PART(src, 1, 4, 1), PART(src, 2, 4, 1), PART(src, 3, 4, 1) };
    const Port d[] = { PART(dest, 0, 4, 2), PART(dest, 1, 4, 2), PART(dest, 2, 4, 2), PART(dest, 3, 4, 2) };
    Select sel = { {0}, copyMask, 0x8, {0} };
    memcpy(sel.permute, permuteMap, 4);
    memcpy(sel.background, backgroundColor, sizeof(sel.background));
    return select_channels(s, 4, 1, d, 4, 2, flags, DIAG_FLAGS, permuteMap, 4, &sel, select_u8_to_u16_kernel);
}

vImage_Error vImageConvert_ARGB8888ToRGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
        const uint8_t permuteMap[3], uint8_t copyMask, const Pixel_16U backgroundColor[3], vImage_Flags flags) {
    if (!permuteMap || !backgroundColor)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 1), PART(src, 1, 4, 1), PART(src, 2, 4, 1), PART(src, 3, 4, 1) };
    const Port d[] = { PART(dest, 0, 3, 2), PART(dest, 1, 3, 2), PART(dest, 2, 3, 2) };
    Select sel = { {0}, copyMask, 0x4, {0} };
    memcpy(sel.permute, permuteMap, 3);
    memcpy(sel.background, backgroundColor, 3 * sizeof(uint16_t));
    return select_channels(s, 4, 1, d, 3, 2, flags, STRICT_FLAGS, permuteMap, 3, &sel, select_u8_to_u16_kernel);
}

vImage_Error vImageConvert_ARGB16UtoARGB8888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
        int dither, const uint8_t permuteMap[4], vImage_Flags flags) {
    // macOS crashes on a NULL permuteMap here.
    if (!permuteMap)
        return kvImageNullPointerArgument;
    const Port s[] = { PART(src, 0, 4, 2), PART(src, 1, 4, 2), PART(src, 2, 4, 2), PART(src, 3, 4, 2) };
    const Port d[] = { PART(dest, 0, 4, 1), PART(dest, 1, 4, 1), PART(dest, 2, 4, 1), PART(dest, 3, 4, 1) };
    Select sel = { {0}, 0, 0, {0} };
    memcpy(sel.permute, permuteMap, 4);
    return convert_dithered(s, 4, 2, d, flags, STRICT_FLAGS, dither, permuteMap, false, select_u16_to_u8_kernel, &sel);
}

// ---- 12-bit packed: two pixels in three bytes, the first in the high bits ----

vImage_Error vImageConvert_12UTo16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port s = PLANE(src, 2), d = PLANE(dest, 2);
    int work;
    vImage_Error error = check(&s, 1, &d, 1, flags, STRICT_FLAGS, &work);
    for (vImagePixelCount y = 0; work && y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            const uint8_t *p = in + x * 3 / 2;
            uint32_t v = (x & 1) ? ((uint32_t)(p[0] & 0x0f) << 8) | p[1] : ((uint32_t)p[0] << 4) | (p[1] >> 4);
            uint16_t wide = (uint16_t)((v * 65535u + (v << 4) + 2055u) >> 12);
            memcpy(out + x * 2, &wide, 2);
        }
    }
    return error;
}

// With an odd width, the four bits after the last pixel are left unchanged.
vImage_Error vImageConvert_16UTo12U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    const Port s = PLANE(src, 2), d = PLANE(dest, 2);
    int work;
    vImage_Error error = check(&s, 1, &d, 1, flags, STRICT_FLAGS, &work);
    for (vImagePixelCount y = 0; work && y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            uint16_t wide;
            memcpy(&wide, in + x * 2, 2);
            uint32_t v = (wide * 4095u + 32767u + (wide >> 4)) >> 16;
            uint8_t *p = out + x * 3 / 2;
            if (x & 1) {
                p[0] = (uint8_t)((p[0] & 0xf0) | (v >> 8));
                p[1] = (uint8_t)v;
            } else {
                p[0] = (uint8_t)(v >> 4);
                p[1] = (uint8_t)((p[1] & 0x0f) | (v << 4));
            }
        }
    }
    return error;
}

// ---- half precision (IEEE 754 default rounding) ----

EACH_CHANNEL(u8_to_half_kernel, out[c].u16 = float_to_half((float)in[c].u8 / 255.0f))
// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// 0 maps to 0.0 and 65535 to 1.0. u / 65535 is rounded to float and then to half, as macOS does: for 65455 and
// 65519 that differs from rounding once.
EACH_CHANNEL(u16_to_half_kernel, out[c].u16 = float_to_half((float)in[c].u16 / 65535.0f))

EACH_CHANNEL(half_to_u8_kernel, out[c].u8 = rint_u8(255.0f * half_to_float(in[c].u16)))

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM35). Tests of this file: tests/src/vimage_depth_w03.c.
// The header gives 0.0 -> 0 and 1.0 -> 65535. Values outside 0...1 saturate, NaN gives 0 and ties of the float
// product go to even. The probe shows the float product's result at 0x3801 (32800; exact rounding gives 32799).
// 0x3802 to 0x3804, where the two also differ, are inferred.
static uint16_t half_to_unorm16(uint16_t h) {
    float v = 65535.0f * half_to_float(h);
    if (!(v > 0.0f))
        return 0;
    return v >= 65535.0f ? 65535 : (uint16_t)lrintf(v);
}

EACH_CHANNEL(half_to_u16_kernel, out[c].u16 = half_to_unorm16(in[c].u16))

CONVERTER(vImageConvert_Planar8toPlanar16F, 1, 2, STRICT_FLAGS, u8_to_half_kernel)
CONVERTER(vImageConvert_Planar16FtoPlanar8, 2, 1, DIAG_FLAGS, half_to_u8_kernel)
CONVERTER(vImageConvert_16Uto16F, 2, 2, NO_TEMP_FLAGS, u16_to_half_kernel)
CONVERTER(vImageConvert_16Fto16U, 2, 2, NO_TEMP_FLAGS, half_to_u16_kernel)

// ---- 16Q12: signed 16-bit with 12 fraction bits ----

static int32_t clamp_i32(int32_t v, int32_t low, int32_t high) { return v < low ? low : v > high ? high : v; }

EACH_CHANNEL(u8_to_q12_kernel, out[c].s16 = (int16_t)((((uint32_t)in[c].u8 << 12) + 127u) / 255u))
EACH_CHANNEL(q12_to_u8_kernel, out[c].u8 = (uint8_t)((clamp_i32(in[c].s16, 0, 4096) * 255 + 2048) >> 12))
// The shift of a negative value rounds down, and the clamp then gives 0.
EACH_CHANNEL(q12_to_u16_kernel, out[c].u16 = (uint16_t)clamp_i32((in[c].s16 * 65535 + 2048) >> 12, 0, 65535))
EACH_CHANNEL(u16_to_q12_kernel, out[c].s16 = (int16_t)((in[c].u16 * 4096u + 32767u) / 65535u))
EACH_CHANNEL(q12_to_f_kernel, out[c].f = in[c].s16 / 4096.0f)
EACH_CHANNEL(q12_to_half_kernel, out[c].u16 = float_to_half(in[c].s16 / 4096.0f))

// CLAMP(-32768, lrintf(v * 4096), 32767). NaN gives 0.
static int16_t float_to_q12(float f) {
    float v = f * 4096.0f;
    return isnan(v) ? 0 : (int16_t)lrintf(fminf(fmaxf(v, -32768.0f), 32767.0f));
}

EACH_CHANNEL(f_to_q12_kernel, out[c].s16 = float_to_q12(in[c].f))
EACH_CHANNEL(half_to_q12_kernel, out[c].s16 = float_to_q12(half_to_float(in[c].u16)))

CONVERTER(vImageConvert_8to16Q12, 1, 2, STRICT_FLAGS, u8_to_q12_kernel)
CONVERTER(vImageConvert_16Q12to8, 2, 1, STRICT_FLAGS, q12_to_u8_kernel)
CONVERTER(vImageConvert_16Q12to16U, 2, 2, DIAG_FLAGS, q12_to_u16_kernel)
CONVERTER(vImageConvert_16Uto16Q12, 2, 2, DIAG_FLAGS, u16_to_q12_kernel)
CONVERTER(vImageConvert_16Q12toF, 2, 4, STRICT_FLAGS, q12_to_f_kernel)
CONVERTER(vImageConvert_Fto16Q12, 4, 2, STRICT_FLAGS, f_to_q12_kernel)
CONVERTER(vImageConvert_16Q12to16F, 2, 2, STRICT_FLAGS, q12_to_half_kernel)
CONVERTER(vImageConvert_16Fto16Q12, 2, 2, STRICT_FLAGS, half_to_q12_kernel)

vImage_Error vImageConvert_RGB888toPlanar16Q12(const vImage_Buffer *src, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags) {
    const Port s[] = { PART(src, 0, 3, 1), PART(src, 1, 3, 1), PART(src, 2, 3, 1) };
    const Port d[] = { PLANE(red, 2), PLANE(green, 2), PLANE(blue, 2) };
    return convert(s, 3, 1, d, 3, 2, flags, STRICT_FLAGS, u8_to_q12_kernel, NULL);
}

vImage_Error vImageConvert_ARGB8888toPlanar16Q12(const vImage_Buffer *src, const vImage_Buffer *alpha,
        const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags) {
    const Port s[] = { PART(src, 0, 4, 1), PART(src, 1, 4, 1), PART(src, 2, 4, 1), PART(src, 3, 4, 1) };
    const Port d[] = { PLANE(alpha, 2), PLANE(red, 2), PLANE(green, 2), PLANE(blue, 2) };
    return convert(s, 4, 1, d, 4, 2, flags, STRICT_FLAGS, u8_to_q12_kernel, NULL);
}

static vImage_Error q12_interleave3(const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue,
        const vImage_Buffer *dest, size_t dstSize, vImage_Flags flags, Kernel kernel) {
    const Port s[] = { PLANE(red, 2), PLANE(green, 2), PLANE(blue, 2) };
    const Port d[] = { PART(dest, 0, 3, dstSize), PART(dest, 1, 3, dstSize), PART(dest, 2, 3, dstSize) };
    return convert(s, 3, 2, d, 3, dstSize, flags, STRICT_FLAGS, kernel, NULL);
}

static vImage_Error q12_interleave4(const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, size_t dstSize, vImage_Flags flags, Kernel kernel) {
    const Port s[] = { PLANE(alpha, 2), PLANE(red, 2), PLANE(green, 2), PLANE(blue, 2) };
    const Port d[] = { PART(dest, 0, 4, dstSize), PART(dest, 1, 4, dstSize), PART(dest, 2, 4, dstSize),
                       PART(dest, 3, 4, dstSize) };
    return convert(s, 4, 2, d, 4, dstSize, flags, STRICT_FLAGS, kernel, NULL);
}

vImage_Error vImageConvert_Planar16Q12toRGB888(const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    return q12_interleave3(red, green, blue, dest, 1, flags, q12_to_u8_kernel);
}

vImage_Error vImageConvert_Planar16Q12toRGB16F(const vImage_Buffer *red, const vImage_Buffer *green,
        const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    return q12_interleave3(red, green, blue, dest, 2, flags, q12_to_half_kernel);
}

vImage_Error vImageConvert_Planar16Q12toARGB8888(const vImage_Buffer *alpha, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    return q12_interleave4(alpha, red, green, blue, dest, 1, flags, q12_to_u8_kernel);
}

vImage_Error vImageConvert_Planar16Q12toARGB16F(const vImage_Buffer *alpha, const vImage_Buffer *red,
        const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags) {
    return q12_interleave4(alpha, red, green, blue, dest, 2, flags, q12_to_half_kernel);
}
