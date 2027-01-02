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
#include <stdint.h>
#include <string.h>


void vDSP_mmov(const float *a, float *out, vDSP_Length columns, vDSP_Length rows, vDSP_Length aWidth, vDSP_Length outWidth)
{
	if (columns == 0 || rows == 0 || (a == out && aWidth == outWidth))
		return;
	// Within each row memmove handles overlap. Use opposite traversal
	// directions for rows moving toward lower and higher addresses. The
	// ordered rows in each matrix keep the two sets of moves independent.
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		const void *from = a + r * aWidth;
		void *to = out + r * outWidth;
		if ((uintptr_t)to < (uintptr_t)from)
			memmove(to, from, columns * sizeof(*out));
	}
	for (vDSP_Length r = rows; r > 0; --r)
	{
		const void *from = a + (r - 1) * aWidth;
		void *to = out + (r - 1) * outWidth;
		if ((uintptr_t)to > (uintptr_t)from)
			memmove(to, from, columns * sizeof(*out));
	}
}

void vDSP_mmovD(const double *a, double *out, vDSP_Length columns, vDSP_Length rows, vDSP_Length aWidth, vDSP_Length outWidth)
{
	if (columns == 0 || rows == 0 || (a == out && aWidth == outWidth))
		return;
	// Within each row memmove handles overlap. Use opposite traversal
	// directions for rows moving toward lower and higher addresses. The
	// ordered rows in each matrix keep the two sets of moves independent.
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		const void *from = a + r * aWidth;
		void *to = out + r * outWidth;
		if ((uintptr_t)to < (uintptr_t)from)
			memmove(to, from, columns * sizeof(*out));
	}
	for (vDSP_Length r = rows; r > 0; --r)
	{
		const void *from = a + (r - 1) * aWidth;
		void *to = out + (r - 1) * outWidth;
		if ((uintptr_t)to > (uintptr_t)from)
			memmove(to, from, columns * sizeof(*out));
	}
}

void vDSP_mtrans(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows)
{
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
			out[(vDSP_Stride)(c * rows + r) * iout] = a[(vDSP_Stride)(r * columns + c) * ia];
	}
}

void vDSP_mtransD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows)
{
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
			out[(vDSP_Stride)(c * rows + r) * iout] = a[(vDSP_Stride)(r * columns + c) * ia];
	}
}

void vDSP_mmul(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
		{
			float sum = 0;
			for (vDSP_Length k = 0; k < inner; ++k)
				sum += a[(vDSP_Stride)(r * inner + k) * ia] * b[(vDSP_Stride)(k * columns + c) * ib];
			out[(vDSP_Stride)(r * columns + c) * iout] = sum;
		}
	}
}

void vDSP_mmulD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
		{
			double sum = 0;
			for (vDSP_Length k = 0; k < inner; ++k)
				sum += a[(vDSP_Stride)(r * inner + k) * ia] * b[(vDSP_Stride)(k * columns + c) * ib];
			out[(vDSP_Stride)(r * columns + c) * iout] = sum;
		}
	}
}

void vDSP_desamp(const float *a, vDSP_Stride factor, const float *filter, float *out, vDSP_Length n, vDSP_Length taps)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride start = (vDSP_Stride)i * factor;
		float sum = 0;
		for (vDSP_Length j = 0; j < taps; ++j)
			sum += a[start + (vDSP_Stride)j] * filter[j];
		out[i] = sum;
	}
}

void vDSP_desampD(const double *a, vDSP_Stride factor, const double *filter, double *out, vDSP_Length n, vDSP_Length taps)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride start = (vDSP_Stride)i * factor;
		double sum = 0;
		for (vDSP_Length j = 0; j < taps; ++j)
			sum += a[start + (vDSP_Stride)j] * filter[j];
		out[i] = sum;
	}
}

void vDSP_zconv(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *filter, vDSP_Stride ifilter, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		float re = 0, im = 0;
		for (vDSP_Length j = 0; j < taps; ++j)
		{
			const vDSP_Stride x = (vDSP_Stride)(i + j) * ia, y = (vDSP_Stride)j * ifilter;
			const float ar = a->realp[x], ai = a->imagp[x];
			const float fr = filter->realp[y], fi = filter->imagp[y];
			re += ar * fr - ai * fi;
			im += ar * fi + ai * fr;
		}
		const vDSP_Stride dest = (vDSP_Stride)i * iout;
		out->realp[dest] = re;
		out->imagp[dest] = im;
	}
}

void vDSP_zconvD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *filter, vDSP_Stride ifilter, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		double re = 0, im = 0;
		for (vDSP_Length j = 0; j < taps; ++j)
		{
			const vDSP_Stride x = (vDSP_Stride)(i + j) * ia, y = (vDSP_Stride)j * ifilter;
			const double ar = a->realp[x], ai = a->imagp[x];
			const double fr = filter->realp[y], fi = filter->imagp[y];
			re += ar * fr - ai * fi;
			im += ar * fi + ai * fr;
		}
		const vDSP_Stride dest = (vDSP_Stride)i * iout;
		out->realp[dest] = re;
		out->imagp[dest] = im;
	}
}

void vDSP_zrdesamp(const DSPSplitComplex *a, vDSP_Stride factor, const float *filter, const DSPSplitComplex *out, vDSP_Length n, vDSP_Length taps)
{
	if (n == 0)
		return;
	vDSP_desamp(a->realp, factor, filter, out->realp, n, taps);
	vDSP_desamp(a->imagp, factor, filter, out->imagp, n, taps);
}

void vDSP_zrdesampD(const DSPDoubleSplitComplex *a, vDSP_Stride factor, const double *filter, const DSPDoubleSplitComplex *out, vDSP_Length n, vDSP_Length taps)
{
	if (n == 0)
		return;
	vDSP_desampD(a->realp, factor, filter, out->realp, n, taps);
	vDSP_desampD(a->imagp, factor, filter, out->imagp, n, taps);
}

void vDSP_ztrans(const float *divisor, const DSPSplitComplex *a, const DSPSplitComplex *out, vDSP_Length n)
{
	vDSP_zrvdiv(a, 1, divisor, 1, out, 1, n);
}

void vDSP_ztransD(const double *divisor, const DSPDoubleSplitComplex *a, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	vDSP_zrvdivD(a, 1, divisor, 1, out, 1, n);
}

#define COMPLEX_MATRIX(T, S, Z) \
static void matrixProduct##S(const Z *a, vDSP_Stride ia, const Z *b, vDSP_Stride ib, \
                             const Z *c, vDSP_Stride ic, const Z *out, vDSP_Stride iout, \
                             vDSP_Length rows, vDSP_Length columns, vDSP_Length inner, int productSign, int addendSign) \
{ \
	for (vDSP_Length r = 0; r < rows; ++r) \
	{ \
		for (vDSP_Length j = 0; j < columns; ++j) \
		{ \
			T re = 0, im = 0; \
			for (vDSP_Length k = 0; k < inner; ++k) \
			{ \
				const vDSP_Stride x = (vDSP_Stride)(r * inner + k) * ia; \
				const vDSP_Stride y = (vDSP_Stride)(k * columns + j) * ib; \
				const T ar = a->realp[x], ai = a->imagp[x]; \
				const T br = b->realp[y], bi = b->imagp[y]; \
				re += ar * br - ai * bi; \
				im += ar * bi + ai * br; \
			} \
			const vDSP_Stride src = (vDSP_Stride)(r * columns + j) * ic; \
			const vDSP_Stride dst = (vDSP_Stride)(r * columns + j) * iout; \
			const T cr = c ? c->realp[src] : 0, ci = c ? c->imagp[src] : 0; \
			out->realp[dst] = c ? productSign * re + addendSign * cr : re; \
			out->imagp[dst] = c ? productSign * im + addendSign * ci : im; \
		} \
	} \
} \
void vDSP_zmmul##S(const Z *a, vDSP_Stride ia, const Z *b, vDSP_Stride ib, \
                    const Z *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner) \
{ \
	matrixProduct##S(a, ia, b, ib, NULL, 0, out, iout, rows, columns, inner, 1, 0); \
} \
void vDSP_zmma##S(const Z *a, vDSP_Stride ia, const Z *b, vDSP_Stride ib, const Z *c, vDSP_Stride ic, \
                   const Z *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner) \
{ \
	matrixProduct##S(a, ia, b, ib, c, ic, out, iout, rows, columns, inner, 1, 1); \
} \
void vDSP_zmms##S(const Z *a, vDSP_Stride ia, const Z *b, vDSP_Stride ib, const Z *c, vDSP_Stride ic, \
                   const Z *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner) \
{ \
	matrixProduct##S(a, ia, b, ib, c, ic, out, iout, rows, columns, inner, 1, -1); \
} \
void vDSP_zmsm##S(const Z *a, vDSP_Stride ia, const Z *b, vDSP_Stride ib, const Z *c, vDSP_Stride ic, \
                   const Z *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner) \
{ \
	matrixProduct##S(a, ia, b, ib, c, ic, out, iout, rows, columns, inner, -1, 1); \
}

COMPLEX_MATRIX(float, , DSPSplitComplex)
COMPLEX_MATRIX(double, D, DSPDoubleSplitComplex)

void vDSP_imgfir(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out, vDSP_Length height, vDSP_Length width)
{
	if (height == 0 || width == 0)
		return;
	const vDSP_Length top = height / 2, left = width / 2;
	const vDSP_Length bottom = height - top - 1, right = width - left - 1;
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
		{
			float sum = 0;
			if (r >= top && rows - r > bottom && c >= left && columns - c > right)
			{
				for (vDSP_Length y = 0; y < height; ++y)
				{
					const float *samples = a + (r - top + y) * columns + c - left;
					const float *coefficients = kernel + y * width;
					// QUIRK: zero float taps suppress nonfinite samples.
					// macOS 27.3 arm64 black-box observation (tier 2).
					// Test: testImageZeroTaps.
					for (vDSP_Length x = 0; x < width; ++x)
						if (coefficients[x] != 0)
							sum += samples[x] * coefficients[x];
				}
			}
			out[r * columns + c] = sum;
		}
	}
}

void vDSP_imgfirD(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out, vDSP_Length height, vDSP_Length width)
{
	if (height == 0 || width == 0)
		return;
	const vDSP_Length top = height / 2, left = width / 2;
	const vDSP_Length bottom = height - top - 1, right = width - left - 1;
	for (vDSP_Length r = 0; r < rows; ++r)
	{
		for (vDSP_Length c = 0; c < columns; ++c)
		{
			double sum = 0;
			if (r >= top && rows - r > bottom && c >= left && columns - c > right)
			{
				for (vDSP_Length y = 0; y < height; ++y)
				{
					const double *samples = a + (r - top + y) * columns + c - left;
					const double *coefficients = kernel + y * width;
					for (vDSP_Length x = 0; x < width; ++x)
						sum += samples[x] * coefficients[x];
				}
			}
			out[r * columns + c] = sum;
		}
	}
}

void vDSP_f3x3(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out)
{
	vDSP_imgfir(a, rows, columns, kernel, out, 3, 3);
}

void vDSP_f3x3D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out)
{
	vDSP_imgfirD(a, rows, columns, kernel, out, 3, 3);
}

void vDSP_f5x5(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out)
{
	vDSP_imgfir(a, rows, columns, kernel, out, 5, 5);
}

void vDSP_f5x5D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out)
{
	vDSP_imgfirD(a, rows, columns, kernel, out, 5, 5);
}
