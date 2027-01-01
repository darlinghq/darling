/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Y'CbCr to R'G'B' conversion shared between frameworks. Not a public header.

#ifndef DARLING_YCBCR_H_
#define DARLING_YCBCR_H_

#include <stddef.h>
#include <stdint.h>

static inline int clampByte(int value)
{
	if (value < 0)
		return 0;
	if (value > 255)
		return 255;
	return value;
}

static inline void yuvToRgb(int y, int cb, int cr, int *r, int *g, int *b)
{
	/* BT.601, studio range. Integer form of the documented Y'CbCr -> R'G'B'
	 * conversion; the shifts round to the nearest byte. */
	int c = y - 16, d = cb - 128, e = cr - 128;

	*r = clampByte((298 * c + 409 * e + 128) >> 8);
	*g = clampByte((298 * c - 100 * d - 208 * e + 128) >> 8);
	*b = clampByte((298 * c + 516 * d + 128) >> 8);
}

// One row of packed 4:2:2 Y'CbCr as opaque BGRA bytes. The bytes of a pixel pair are Y'0 Cb Y'1 Cr
// ('yuvs') when lumaFirst is 1, and Cb Y'0 Cr Y'1 ('2vuy') when it is 0. Reads (width + 1) / 2 * 4
// bytes of src, so the last pixel of an odd width needs a whole pair.
static inline void ycbcr422RowToBgra(const uint8_t *src, uint8_t *dst, size_t width, int lumaFirst)
{
	for (size_t x = 0; x < width; x++, dst += 4) {
		const uint8_t *pair = src + x / 2 * 4;
		int r, g, b;

		yuvToRgb(pair[x % 2 * 2 + !lumaFirst], pair[lumaFirst], pair[lumaFirst + 2], &r, &g, &b);
		dst[0] = (uint8_t) b;
		dst[1] = (uint8_t) g;
		dst[2] = (uint8_t) r;
		dst[3] = 255;
	}
}

#endif
