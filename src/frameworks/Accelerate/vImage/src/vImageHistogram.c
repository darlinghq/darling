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

// The histogram functions of the SDK's vImage Histogram.h. The arithmetic, the flags and the errors follow guest probe
// G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library
// crashes on NULL, the error is kvImageNullPointerArgument.
//

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

// ---- HistogramCalculation

// Planes (channels == 1) or interleaved bytes; histogram[c] receives 256 counts of channel c, from channel `from` on.
static void count_bytes(const vImage_Buffer *src, size_t width, size_t height, unsigned channels, unsigned from,
                        uint64_t histogram[][256]) {
    memset(histogram, 0, channels * sizeof(histogram[0]));
    for (size_t y = 0; y < height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (size_t x = 0; x < width; x++)
            for (unsigned c = from; c < channels; c++)
                histogram[c][in[x * channels + c]]++;
    }
}

static vImage_Error calculate_bytes(const vImage_Buffer *src, vImagePixelCount *const *histogram, unsigned channels,
                                    vImage_Flags flags) {
    if (!src)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channels; c++)
        if (!histogram[c])
            return kvImageNullPointerArgument;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;
    if (!src->data && src->width && src->height)
        return kvImageNullPointerArgument;
    const unsigned from = channels == 4 && (flags & kvImageLeaveAlphaUnchanged) ? 1 : 0;
    uint64_t counts[4][256];
    count_bytes(src, src->width, src->height, channels, from, counts);
    for (unsigned c = from; c < channels; c++)
        for (unsigned i = 0; i < 256; i++)
            histogram[c][i] = (vImagePixelCount)counts[c][i];
    return kvImageNoError;
}

// The bin of a value: entries * (x - minVal) / (maxVal - minVal), limited to the histogram. NaN counts in bin 0.
static inline size_t bin_of(const uint8_t *p, float min, float scale, unsigned entries) {
    float x;
    memcpy(&x, p, sizeof(x));
    const float t = (x - min) * scale;
    if (!(t > 0))
        return 0;
    return t >= (float)(entries - 1) ? entries - 1 : (size_t)t;
}

static vImage_Error calculate_floats(const vImage_Buffer *src, vImagePixelCount *const *histogram, unsigned channels,
                                     unsigned entries, float min, float max, vImage_Flags flags) {
    if (!src)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channels; c++)
        if (!histogram[c])
            return kvImageNullPointerArgument;
    if (!entries || min > max)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize) {
        const uint64_t size = (uint64_t)entries * channels * 8;
        return size > PTRDIFF_MAX ? kvImageMemoryAllocationError : (vImage_Error)size;
    }
    if (!src->data && src->width && src->height)
        return kvImageNullPointerArgument;
    const unsigned from = channels == 4 && (flags & kvImageLeaveAlphaUnchanged) ? 1 : 0;
    const float scale = (float)entries / (max - min);
    for (unsigned c = from; c < channels; c++)
        memset(histogram[c], 0, (size_t)entries * sizeof(vImagePixelCount));
    for (size_t y = 0; y < src->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (size_t x = 0; x < src->width; x++)
            for (unsigned c = from; c < channels; c++)
                histogram[c][bin_of(in + (x * channels + c) * 4, min, scale, entries)]++;
    }
    return kvImageNoError;
}

vImage_Error vImageHistogramCalculation_Planar8(const vImage_Buffer *src, vImagePixelCount *histogram,
                                                vImage_Flags flags) {
    return calculate_bytes(src, &histogram, 1, flags);
}

vImage_Error vImageHistogramCalculation_ARGB8888(const vImage_Buffer *src, vImagePixelCount *histogram[4],
                                                 vImage_Flags flags) {
    return histogram ? calculate_bytes(src, histogram, 4, flags) : kvImageNullPointerArgument;
}

vImage_Error vImageHistogramCalculation_PlanarF(const vImage_Buffer *src, vImagePixelCount *histogram,
                                                unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                vImage_Flags flags) {
    return calculate_floats(src, &histogram, 1, histogram_entries, minVal, maxVal, flags);
}

vImage_Error vImageHistogramCalculation_ARGBFFFF(const vImage_Buffer *src, vImagePixelCount *histogram[4],
                                                 unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                 vImage_Flags flags) {
    return histogram ? calculate_floats(src, histogram, 4, histogram_entries, minVal, maxVal, flags)
                     : kvImageNullPointerArgument;
}
