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

// QUIRK: macOS behaviour that the public documentation does not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM79). Tests of this file: tests/src/vimage_deconvolve.c.
// Richardson-Lucy deconvolution. The estimate starts as the region of the source; each iteration blurs it with the
// second kernel, divides the region by the result, or by 0.001 if that is less, convolves this ratio with the first
// kernel and multiplies the estimate with it. A single kernel serves both times. The edge style applies to both
// convolutions; only the first blur sees the source around the region. The 8-bit functions compute with floats from
// 0 to 1, take a divisor of 0 for 1 and, whatever the colour passed, fill with 0. Without iterations the region is
// copied. Not observed, our choice: kvImageLeaveAlphaUnchanged is accepted and has no effect.
//
// Not copied from Apple's library:
// - with an offset, its float functions give other values from the second iteration on, and its 8-bit functions
//   return kvImageBufferSizeMismatch, or without iterations copy the region at offset 0;
// - no edge style and a first kernel of 0 rows are accepted; here they are errors;
// - in place, its float functions change other numbers of bytes; here the result is the same as out of place;
// - NULL arguments that crash give kvImageNullPointerArgument.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

#define EDGE_STYLES (kvImageCopyInPlace | kvImageBackgroundColorFill | kvImageEdgeExtend | kvImageTruncateKernel)
#define KNOWN_FLAGS (EDGE_STYLES | kvImageLeaveAlphaUnchanged | kvImageDoNotTile | kvImageGetTempBufferSize | \
                     kvImagePrintDiagnosticsToConsole)

typedef struct {
    const void *taps; // int16_t for 8-bit images, else float
    uint32_t height, width;
    int32_t divisor;
} Kernel;

static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount x, vImagePixelCount y,
                          const Kernel *kernel, const Kernel *second, bool bytes, vImage_Flags flags) {
    if (dest->width > src->width || x > src->width - dest->width)
        return kvImageBufferSizeMismatch;
    if (dest->height > src->height || y > src->height - dest->height)
        return bytes ? kvImageRoiLargerThanInputBuffer : kvImageBufferSizeMismatch;
    if (!(kernel->height & kernel->width & 1) || (second->taps && !(second->height & second->width & 1)))
        return kvImageInvalidKernelSize;
    const vImage_Flags edge = flags & EDGE_STYLES;
    if (!edge || (edge & (edge - 1)))
        return kvImageInvalidEdgeStyle;
    return bytes && (flags & ~(vImage_Flags)KNOWN_FLAGS) ? kvImageUnknownFlagsBit : kvImageNoError;
}

// The taps as floats over the divisor, or NULL.
static float *float_taps(const Kernel *kernel, bool bytes) {
    const size_t count = (size_t)kernel->height * kernel->width;
    float *taps = count / kernel->width == kernel->height && count <= SIZE_MAX / sizeof(float) ?
        malloc(count * sizeof(float)) : NULL;
    const float divisor = bytes && kernel->divisor ? (float)kernel->divisor : 1;
    for (size_t i = 0; taps && i < count; i++)
        taps[i] = bytes ? ((const int16_t *)kernel->taps)[i] / divisor : ((const float *)kernel->taps)[i];
    return taps;
}

static vImage_Error convolve(const vImage_Buffer *from, const vImage_Buffer *to, vImagePixelCount x,
                             vImagePixelCount y, const float *taps, const Kernel *kernel, const float *background,
                             size_t channels, vImage_Flags flags) {
    return channels == 1 ?
        vImageConvolve_PlanarF(from, to, NULL, x, y, taps, kernel->height, kernel->width, background[0], flags) :
        vImageConvolve_ARGBFFFF(from, to, NULL, x, y, taps, kernel->height, kernel->width, background, flags);
}

static float *row_of(const vImage_Buffer *image, size_t y) {
    return (float *)((uint8_t *)image->data + y * image->rowBytes);
}

static vImage_Error deconvolve(const vImage_Buffer *src, const vImage_Buffer *dest, void *temp, vImagePixelCount x,
                               vImagePixelCount y, Kernel kernel, Kernel second, const float *background,
                               uint32_t iterations, vImage_Flags flags, size_t channels, bool bytes) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    vImage_Error error = check(src, dest, x, y, &kernel, &second, bytes, flags);
    if (error != kvImageNoError)
        return error;

    // Three images of the size of dest, and for bytes the source as floats.
    const size_t pixel = channels * sizeof(float), limit = (size_t)PTRDIFF_MAX / 4 / pixel;
    if (src->width > limit / src->height)
        return kvImageMemoryAllocationError;
    const size_t plane = dest->width * dest->height * pixel, whole = bytes ? src->width * src->height * pixel : 0;
    if (flags & kvImageGetTempBufferSize)
        return (vImage_Error)(3 * plane + whole);
    if (!src->data || !dest->data || !kernel.taps)
        return kvImageNullPointerArgument;

    float *own = temp ? NULL : malloc(3 * plane + whole), *memory = temp ? temp : own;
    float *taps = float_taps(&kernel, bytes), *taps2 = second.taps ? float_taps(&second, bytes) : NULL;
    if (!memory || !taps || (second.taps && !taps2)) {
        error = kvImageMemoryAllocationError;
        goto done;
    }
    const size_t values = dest->width * channels;
    vImage_Buffer estimate = { memory, dest->height, dest->width, dest->width * pixel }, blur = estimate;
    vImage_Buffer correction = estimate, from = *src;
    blur.data = memory + plane / sizeof(float);
    correction.data = memory + 2 * (plane / sizeof(float));
    if (bytes) {
        from = (vImage_Buffer){ memory + 3 * (plane / sizeof(float)), src->height, src->width, src->width * pixel };
        for (size_t row = 0; row < src->height; row++)
            for (size_t i = 0; i < src->width * channels; i++)
                row_of(&from, row)[i] = ((const uint8_t *)src->data)[row * src->rowBytes + i] * (1 / 255.0f);
    }
    for (size_t row = 0; row < dest->height; row++)
        memcpy(row_of(&estimate, row), row_of(&from, y + row) + x * channels, values * sizeof(float));

    flags &= EDGE_STYLES;
    for (uint32_t n = 0; n < iterations && error == kvImageNoError; n++) {
        error = convolve(n ? &estimate : &from, &blur, n ? 0 : x, n ? 0 : y, taps2 ? taps2 : taps,
                         taps2 ? &second : &kernel, background, channels, flags);
        for (size_t row = 0; row < dest->height; row++)
            for (size_t i = 0; i < values; i++)
                row_of(&blur, row)[i] = (row_of(&from, y + row) + x * channels)[i] /
                                        fmaxf(row_of(&blur, row)[i], 0.001f);
        if (error == kvImageNoError)
            error = convolve(&blur, &correction, 0, 0, taps, &kernel, background, channels, flags);
        for (size_t row = 0; row < dest->height; row++)
            for (size_t i = 0; i < values; i++)
                row_of(&estimate, row)[i] *= row_of(&correction, row)[i];
    }
    for (size_t row = 0; row < dest->height && error == kvImageNoError; row++) {
        uint8_t *out = (uint8_t *)dest->data + row * dest->rowBytes;
        const float *in = row_of(&estimate, row);
        if (!bytes)
            memcpy(out, in, values * sizeof(float));
        for (size_t i = 0; bytes && i < values; i++) {
            const float value = in[i] * 255 + 0.5f;
            out[i] = value >= 255 ? 255 : value > 0 ? (uint8_t)value : 0;
        }
    }
done:
    free(taps);
    free(taps2);
    free(own);
    return error;
}

#define PARAMETERS(Tap) const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const Tap *kernel, const Tap *kernel2, \
    uint32_t kernel_height, uint32_t kernel_width, uint32_t kernel_height2, uint32_t kernel_width2
#define DECONVOLVE(divisor, divisor2, background, channels, bytes) \
    deconvolve(src, dest, tempBuffer, srcOffsetToROI_X, srcOffsetToROI_Y, \
               (Kernel){ kernel, kernel_height, kernel_width, divisor }, \
               (Kernel){ kernel2, kernel_height2, kernel_width2, divisor2 }, background, iterationCount, flags, \
               channels, bytes)

static const float BLACK[4];

vImage_Error vImageRichardsonLucyDeConvolve_PlanarF(PARAMETERS(float), Pixel_F backgroundColor,
        uint32_t iterationCount, vImage_Flags flags) {
    return DECONVOLVE(1, 1, &backgroundColor, 1, false);
}

vImage_Error vImageRichardsonLucyDeConvolve_ARGBFFFF(PARAMETERS(float), const Pixel_FFFF backgroundColor,
        uint32_t iterationCount, vImage_Flags flags) {
    return DECONVOLVE(1, 1, backgroundColor ? backgroundColor : BLACK, 4, false);
}

vImage_Error vImageRichardsonLucyDeConvolve_Planar8(PARAMETERS(int16_t), int32_t divisor, int32_t divisor2,
        Pixel_8 backgroundColor, uint32_t iterationCount, vImage_Flags flags) {
    (void)backgroundColor;
    return DECONVOLVE(divisor, divisor2, BLACK, 1, true);
}

vImage_Error vImageRichardsonLucyDeConvolve_ARGB8888(PARAMETERS(int16_t), int32_t divisor, int32_t divisor2,
        const Pixel_8888 backgroundColor, uint32_t iterationCount, vImage_Flags flags) {
    (void)backgroundColor;
    return DECONVOLVE(divisor, divisor2, BLACK, 4, true);
}
