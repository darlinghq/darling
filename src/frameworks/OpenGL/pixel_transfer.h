/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The arithmetic of pixel transfers that the framework makes itself, without GL calls.
#ifndef DARLING_GL_PIXEL_TRANSFER_H
#define DARLING_GL_PIXEL_TRANSFER_H

#include <darling-ycbcr.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Where the rows of an image are in memory: distances between rows and between images, the first byte that is used and
// the end of the last row.
struct pixel_layout {
    size_t row, image, offset, end;
};

// Works the layout out from pixel store values; rowBytes, if it is not 0, is used in place of rowLength and alignment
// (GL_APPLE_row_bytes). Returns 0 if the image does not fit in the address space.
static inline int pixelLayout(struct pixel_layout *layout, size_t width, size_t height, size_t depth,
                              size_t pixelBytes, size_t rowBytes, size_t rowLength, size_t imageHeight, size_t alignment,
                              size_t skipPixels, size_t skipRows, size_t skipImages) {
    size_t row, image, skip, part, last;
    if (__builtin_mul_overflow(rowLength ? rowLength : width, pixelBytes, &row) ||
        __builtin_add_overflow(row, alignment - 1, &row))
        return 0;
    row = rowBytes ? rowBytes : row - row % alignment;
    if (__builtin_mul_overflow(imageHeight ? imageHeight : height, row, &image) ||
        __builtin_mul_overflow(skipImages, image, &skip) ||
        __builtin_mul_overflow(skipRows, row, &part) || __builtin_add_overflow(skip, part, &skip) ||
        __builtin_mul_overflow(skipPixels, pixelBytes, &part) || __builtin_add_overflow(skip, part, &skip) ||
        __builtin_mul_overflow(depth - 1, image, &last) || __builtin_add_overflow(skip, last, &last) ||
        __builtin_mul_overflow(height - 1, row, &part) || __builtin_add_overflow(last, part, &last) ||
        __builtin_mul_overflow(width, pixelBytes, &part) || __builtin_add_overflow(last, part, &last) ||
        last > PTRDIFF_MAX)
        return 0;
    *layout = (struct pixel_layout) { row, image, skip, last };
    return 1;
}

// Packed 4:2:2 pixels are two bytes each: the luma, and Cb (the first pixel of a pair) or Cr (the second), in the order
// that lumaFirst tells. A pair begins with the first pixel of the row, wherever the row begins in the source (black-box
// observation on macOS 10.14.4, 26.7.3 and 27.3, for odd GL_UNPACK_SKIP_PIXELS). The last pixel of an odd row has no Cr;
// the extension leaves its colour undefined, and it gets the neutral value.
static inline void unpack422Row(uint8_t *bgra, const uint8_t *packed, size_t width, int lumaFirst) {
    size_t even = width & ~(size_t) 1;
    ycbcr422RowToBgra(packed, bgra, even, lumaFirst);
    if (even != width) {
        uint8_t pair[4] = { packed[2 * even], packed[2 * even + 1], 128, 128 };
        ycbcr422RowToBgra(pair, bgra + 4 * even, 1, lumaFirst);
    }
}

// The same without a conversion: G is the luma, B is Cb and R is Cr. width is even.
static inline void unpackRaw422Row(uint8_t *bgra, const uint8_t *packed, size_t width, int lumaFirst) {
    for (size_t x = 0; x < width; x++, bgra += 4) {
        const uint8_t *pair = packed + x / 2 * 4;
        bgra[0] = pair[lumaFirst];
        bgra[1] = packed[2 * x + !lumaFirst];
        bgra[2] = pair[2 + lumaFirst];
        bgra[3] = 255;
    }
}

static inline void packRaw422Row(uint8_t *packed, const uint8_t *bgra, size_t width, int lumaFirst) {
    for (size_t x = 0; x + 1 < width; x += 2, packed += 4, bgra += 8) {
        packed[!lumaFirst] = bgra[1];
        packed[2 + !lumaFirst] = bgra[5];
        packed[lumaFirst] = (uint8_t) ((bgra[0] + bgra[4]) / 2);
        packed[2 + lumaFirst] = (uint8_t) ((bgra[2] + bgra[6]) / 2);
    }
}

static inline uint8_t clampChroma(int value) {
    value = (value + 128 * 256) >> 8;
    return (uint8_t) (value < 0 ? 0 : value > 255 ? 255 : value);
}

// The way back; the pixels of a pair share the mean of their chroma. With fullRange luma and chroma use all of 0...255,
// else the studio range that unpack422Row takes.
static inline void pack422Row(uint8_t *packed, const uint8_t *bgra, size_t width, int lumaFirst, int fullRange) {
    for (size_t x = 0; x < width; x += 2) {
        int count = width - x < 2 ? 1 : 2, cb = 0, cr = 0;
        for (int i = 0; i < count; i++, bgra += 4) {
            int b = bgra[0], g = bgra[1], r = bgra[2];
            packed[2 * i + !lumaFirst] = (uint8_t) (fullRange ? (77 * r + 150 * g + 29 * b) >> 8
                                                              : ((66 * r + 129 * g + 25 * b + 128) >> 8) + 16);
            cb += fullRange ? -43 * r - 85 * g + 128 * b : -38 * r - 74 * g + 112 * b + 128;
            cr += fullRange ? 128 * r - 107 * g - 21 * b : 112 * r - 94 * g - 18 * b + 128;
        }
        packed[lumaFirst] = clampChroma(cb / count);
        if (count == 2)
            packed[2 + lumaFirst] = clampChroma(cr / count);
        packed += 2 * count;
    }
}

#endif
