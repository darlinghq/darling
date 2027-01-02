/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include <vDSP/vDSP.h>
#include <math.h>
#include <stddef.h>


void vDSP_vswmax(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window)
{
	if (window == 0)
		return;
	for (vDSP_Length start = 0; start < n;)
	{
		const vDSP_Length outputCount = n - start < window ? n - start : window;
		const vDSP_Length boundary = start + window;

		// A window crosses at most one block boundary. Build the suffix
		// maxima of this block from right to left in the destination.
		float suffix = -INFINITY;
		for (vDSP_Length j = window; j > 0; --j)
		{
			const float value = a[(vDSP_Stride)(start + j - 1) * ia];
			if (value > suffix)
				suffix = value;
			if (j <= outputCount)
				out[(vDSP_Stride)(start + j - 1) * iout] = suffix;
		}

		// Sweep prefixes of the next block and combine them with the suffixes.
		float prefix = -INFINITY;
		for (vDSP_Length j = 1; j < outputCount; ++j)
		{
			const float value = a[(vDSP_Stride)(boundary + j - 1) * ia];
			if (value > prefix)
				prefix = value;
			float *dst = out + (vDSP_Stride)(start + j) * iout;
			if (prefix > *dst)
				*dst = prefix;
		}
		start += outputCount;
	}
}

void vDSP_vswmaxD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window)
{
	if (window == 0)
		return;
	for (vDSP_Length start = 0; start < n;)
	{
		const vDSP_Length outputCount = n - start < window ? n - start : window;
		const vDSP_Length boundary = start + window;

		// A window crosses at most one block boundary. Build the suffix
		// maxima of this block from right to left in the destination.
		double suffix = -INFINITY;
		for (vDSP_Length j = window; j > 0; --j)
		{
			const double value = a[(vDSP_Stride)(start + j - 1) * ia];
			if (value > suffix)
				suffix = value;
			if (j <= outputCount)
				out[(vDSP_Stride)(start + j - 1) * iout] = suffix;
		}

		// Sweep prefixes of the next block and combine them with the suffixes.
		double prefix = -INFINITY;
		for (vDSP_Length j = 1; j < outputCount; ++j)
		{
			const double value = a[(vDSP_Stride)(boundary + j - 1) * ia];
			if (value > prefix)
				prefix = value;
			double *dst = out + (vDSP_Stride)(start + j) * iout;
			if (prefix > *dst)
				*dst = prefix;
		}
		start += outputCount;
	}
}

void vDSP_vgenp(const float *a, vDSP_Stride ia, const float *positions, vDSP_Stride ipositions, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length m)
{
	if (n == 0 || m == 0)
		return;
	// Positions are in output sample units and must be nondecreasing.
	// QUIRK: the terminating segment supplies its endpoint even with
	// nonfinite values. macOS 27.3 arm64 black-box observation (tier 2).
	// Test: testObservedVectors.
	vDSP_Length k = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		while (k + 1 < m && positions[(vDSP_Stride)(k + 1) * ipositions] < (float)i)
			++k;
		const float x = positions[(vDSP_Stride)k * ipositions], y = a[(vDSP_Stride)k * ia];
		float result = y;
		if (x < (float)i && k + 1 < m)
		{
			const float nextX = positions[(vDSP_Stride)(k + 1) * ipositions];
			const float nextY = a[(vDSP_Stride)(k + 1) * ia];
			result = y + ((float)i - x) * ((nextY - y) / (nextX - x));
		}
		out[(vDSP_Stride)i * iout] = result;
	}
}

void vDSP_vgenpD(const double *a, vDSP_Stride ia, const double *positions, vDSP_Stride ipositions, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length m)
{
	if (n == 0 || m == 0)
		return;
	// Positions are in output sample units and must be nondecreasing.
	// QUIRK: the terminating segment supplies its endpoint even with
	// nonfinite values. macOS 27.3 arm64 black-box observation (tier 2).
	// Test: testObservedVectors.
	vDSP_Length k = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		while (k + 1 < m && positions[(vDSP_Stride)(k + 1) * ipositions] < (double)i)
			++k;
		const double x = positions[(vDSP_Stride)k * ipositions], y = a[(vDSP_Stride)k * ia];
		double result = y;
		if (x < (double)i && k + 1 < m)
		{
			const double nextX = positions[(vDSP_Stride)(k + 1) * ipositions];
			const double nextY = a[(vDSP_Stride)(k + 1) * ia];
			result = y + ((double)i - x) * ((nextY - y) / (nextX - x));
		}
		out[(vDSP_Stride)i * iout] = result;
	}
}

#define VECTOR_LOOKUP(T, S) \
void vDSP_vgathra##S(const T *const *a, vDSP_Stride ia, T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
		out[(vDSP_Stride)i * iout] = *a[(vDSP_Stride)i * ia]; \
} \
void vDSP_vlim##S(const T *a, vDSP_Stride ia, const T *threshold, const T *limit, \
                   T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	vDSP_vthrsc##S(a, ia, threshold, limit, out, iout, n); \
} \
void vDSP_venvlp##S(const T *a, vDSP_Stride ia, const T *b, vDSP_Stride ib, \
                     const T *level, vDSP_Stride il, T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T end = level[(vDSP_Stride)i * il]; \
		out[(vDSP_Stride)i * iout] = b[(vDSP_Stride)i * ib] < end && a[(vDSP_Stride)i * ia] >= end ? 0 : end; \
	} \
} \
void vDSP_vtmerg##S(const T *a, vDSP_Stride ia, const T *b, vDSP_Stride ib, \
                     T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	/* QUIRK: the one-sample blend writes NaN. macOS 27.3 arm64 black-box \
	 * observation (tier 2). Test: testLookupAndMerge. */ \
	if (n == 1) \
	{ \
		out[0] = NAN; \
		return; \
	} \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T weight = (T)i / (T)(n - 1); \
		out[(vDSP_Stride)i * iout] = (1 - weight) * a[(vDSP_Stride)i * ia] + weight * b[(vDSP_Stride)i * ib]; \
	} \
} \
void vDSP_vtabi##S(const T *positions, vDSP_Stride ipositions, const T *scale, const T *offset, \
                    const T *table, vDSP_Length tableLength, T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	if (n == 0 || tableLength == 0) \
		return; \
	const T gain = *scale, bias = *offset; \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T position = positions[(vDSP_Stride)i * ipositions] * gain + bias; \
		T value; \
		if (isnan(position)) \
			value = position; \
		else if (position <= 0) \
			value = table[0]; \
		else if ((long double)position >= tableLength - 1) \
			value = table[tableLength - 1]; \
		else \
		{ \
			const vDSP_Length cell = (vDSP_Length)position; \
			const T weight = position - (T)cell; \
			value = table[cell] + weight * (table[cell + 1] - table[cell]); \
		} \
		out[(vDSP_Stride)i * iout] = value; \
	} \
} \
void vDSP_vqint##S(const T *table, const T *positions, vDSP_Stride ipositions, \
                    T *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length tableLength) \
{ \
	if (tableLength == 0) \
		return; \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T position = positions[(vDSP_Stride)i * ipositions]; \
		T value; \
		if (isnan(position)) \
			value = position; \
		else if (position <= 0) \
			value = table[0]; \
		else if ((long double)position >= tableLength - 1) \
			value = table[tableLength - 1]; \
		else if (tableLength == 2) \
			value = table[0] + position * (table[1] - table[0]); \
		else \
		{ \
			/* GUESS: use the first three declared entries in the first interval \
			 * when the centered stencil would read before the table. */ \
			const vDSP_Length cell = position < 1 ? 1 : (vDSP_Length)position; \
			const T left = table[cell - 1], mid = table[cell], right = table[cell + 1]; \
			const T t = position - (T)cell; \
			value = mid + t * ((right - left) / 2 + t * ((right + left) / 2 - mid)); \
		} \
		out[(vDSP_Stride)i * iout] = value; \
	} \
}

VECTOR_LOOKUP(float, )
VECTOR_LOOKUP(double, D)
