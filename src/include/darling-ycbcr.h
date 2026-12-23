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

#endif
