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

// The resampling filter of vImageScale.c, which the scales, the affine warps and the shears (vImageResampling.c) share.
#ifndef VIMAGE_FILTER_H
#define VIMAGE_FILTER_H

#include <Accelerate/vImage.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "vImageInternal.h"

enum { SAMPLE_8, SAMPLE_16U, SAMPLE_16S, SAMPLE_10, SAMPLE_16F, SAMPLE_F }; // from SAMPLE_16F on: filtered in float

typedef struct {
    uint8_t type, channels, bytes; // bytes of one pixel
} PixelFormat;

typedef union {
    float f;
    int32_t q; // Q14, for the integer formats
} Weight;

typedef struct {
    size_t count, taps; // source pixels under the filter, and read per output
    ptrdiff_t before;   // how many of them lie before its position: -1 if count is 1
    unsigned phases;    // a power of two
    double offset;      // half a source pixel if count is odd
    Weight *weights;    // [phases][taps]
} Kernel;

// The flags that the functions for half formats take; they refuse the others.
// kvImageUseFP16Accumulator is accepted and ignored here, although it changes macOS's values.
#define HALF_FLAGS (kvImageBackgroundColorFill | kvImageEdgeExtend | kvImageDoNotTile | kvImageHighQualityResampling | \
    kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole | kvImageUseFP16Accumulator)

// Lines of pixels: `step` bytes from one pixel of a line to the next, `stride` from one line to the next; either
// is negative for a line or an image read backwards.
typedef struct {
    uint8_t *data;
    ptrdiff_t step, stride;
} Lines;

static inline Lines image_lines(void *data, size_t rowBytes, size_t pixelBytes, bool vertical) {
    Lines lines = { data, vertical ? rowBytes : pixelBytes, vertical ? pixelBytes : rowBytes };
    return lines;
}

// Larger sides are refused (our limit): the 32.32 positions would not fit in 64 bits.
#define MAX_SIDE (1ul << 30)

// Everything but the weights; false if the filter would be empty or too large.
VI_PRIVATE bool layout_kernel(Kernel *kernel, float scale, float radius, bool fixed);
// Where the weights of a phase are taken: count distances from the filter's centre.
VI_PRIVATE void kernel_positions(const Kernel *kernel, float scale, unsigned phase, float *x);
// The default filter at these distances, normalised to a sum of 1.
VI_PRIVATE void default_weights(const float *x, float *weights, size_t count, float radius);
VI_PRIVATE void quantise(const float *weights, size_t count, Weight *out, size_t taps);
VI_PRIVATE void step_positions(const Kernel *kernel, int64_t start, double inverse, int64_t half, int64_t first,
                               size_t count, int64_t *position);
VI_PRIVATE void resample(const Kernel *kernel, PixelFormat format, Lines src, size_t length, Lines dst,
                         const int64_t *position, size_t count, size_t lines, const uint8_t *outside);

#endif
