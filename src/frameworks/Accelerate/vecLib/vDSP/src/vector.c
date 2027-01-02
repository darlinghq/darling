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


void vDSP_vaam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] + d[(vDSP_Stride)i * id]);
}

void vDSP_vaamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] + d[(vDSP_Stride)i * id]);
}

void vDSP_vam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * c[(vDSP_Stride)i * ic];
}

void vDSP_vamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * c[(vDSP_Stride)i * ic];
}

void vDSP_vasbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] - d[(vDSP_Stride)i * id]);
}

void vDSP_vasbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] - d[(vDSP_Stride)i * id]);
}

void vDSP_vasm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * cValue;
}

void vDSP_vasmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] + b[(vDSP_Stride)i * ib]) * cValue;
}

void vDSP_vmma(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] + c[(vDSP_Stride)i * ic] * d[(vDSP_Stride)i * id];
}

void vDSP_vmmaD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] + c[(vDSP_Stride)i * ic] * d[(vDSP_Stride)i * id];
}

void vDSP_vmmsb(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] - c[(vDSP_Stride)i * ic] * d[(vDSP_Stride)i * id];
}

void vDSP_vmmsbD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] - c[(vDSP_Stride)i * ic] * d[(vDSP_Stride)i * id];
}

void vDSP_vmsb(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] - c[(vDSP_Stride)i * ic];
}

void vDSP_vmsbD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * b[(vDSP_Stride)i * ib] - c[(vDSP_Stride)i * ic];
}

void vDSP_vsbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * c[(vDSP_Stride)i * ic];
}

void vDSP_vsbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * c[(vDSP_Stride)i * ic];
}

void vDSP_vsbsbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] - d[(vDSP_Stride)i * id]);
}

void vDSP_vsbsbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * (c[(vDSP_Stride)i * ic] - d[(vDSP_Stride)i * id]);
}

void vDSP_vsbsm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * cValue;
}

void vDSP_vsbsmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = (a[(vDSP_Stride)i * ia] - b[(vDSP_Stride)i * ib]) * cValue;
}

void vDSP_vsmsa(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float bValue = *b;
	const float cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * bValue + cValue;
}

void vDSP_vsmsaD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double bValue = *b;
	const double cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * bValue + cValue;
}

void vDSP_vsmsb(const float *a, vDSP_Stride ia, const float *b, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float bValue = *b;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * bValue - c[(vDSP_Stride)i * ic];
}

void vDSP_vsmsbD(const double *a, vDSP_Stride ia, const double *b, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double bValue = *b;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * bValue - c[(vDSP_Stride)i * ic];
}

void vDSP_svdiv(const float *a, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float aValue = *a;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = aValue / b[(vDSP_Stride)i * ib];
}

void vDSP_svdivD(const double *a, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double aValue = *a;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = aValue / b[(vDSP_Stride)i * ib];
}

void vDSP_vssq(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * fabsf(a[(vDSP_Stride)i * ia]);
}

void vDSP_vssqD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * fabs(a[(vDSP_Stride)i * ia]);
}

void vDSP_vfrac(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const float value = a[(vDSP_Stride)i * ia];
		out[(vDSP_Stride)i * iout] = value - truncf(value);
	}
}

void vDSP_vfracD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double value = a[(vDSP_Stride)i * ia];
		out[(vDSP_Stride)i * iout] = value - trunc(value);
	}
}

void vDSP_vmaxmg(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = fmaxf(fabsf(a[(vDSP_Stride)i * ia]), fabsf(b[(vDSP_Stride)i * ib]));
}

void vDSP_vmaxmgD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = fmax(fabs(a[(vDSP_Stride)i * ia]), fabs(b[(vDSP_Stride)i * ib]));
}

void vDSP_vminmg(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = fminf(fabsf(a[(vDSP_Stride)i * ia]), fabsf(b[(vDSP_Stride)i * ib]));
}

void vDSP_vminmgD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = fmin(fabs(a[(vDSP_Stride)i * ia]), fabs(b[(vDSP_Stride)i * ib]));
}

void vDSP_vthres(const float *a, vDSP_Stride ia, const float *b, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float bValue = *b;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] < bValue ? 0 : a[(vDSP_Stride)i * ia];
}

void vDSP_vthresD(const double *a, vDSP_Stride ia, const double *b, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double bValue = *b;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] < bValue ? 0 : a[(vDSP_Stride)i * ia];
}

void vDSP_vthrsc(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float bValue = *b;
	const float cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] < bValue ? -cValue : cValue;
}

void vDSP_vthrscD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double bValue = *b;
	const double cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] < bValue ? -cValue : cValue;
}

void vDSP_viclip(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float bValue = *b;
	const float cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const float value = a[(vDSP_Stride)i * ia];
		out[(vDSP_Stride)i * iout] = value > bValue && value < cValue ?
		    (value < 0 ? bValue : cValue) : value;
	}
}

void vDSP_viclipD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double bValue = *b;
	const double cValue = *c;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double value = a[(vDSP_Stride)i * ia];
		out[(vDSP_Stride)i * iout] = value > bValue && value < cValue ?
		    (value < 0 ? bValue : cValue) : value;
	}
}

void vDSP_vaddsub(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *sum, vDSP_Stride isum, float *diff, vDSP_Stride idiff, vDSP_Length n)
{
	// The first input is subtracted from the second one, measured on macOS 27.3.
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const float x = a[(vDSP_Stride)i * ia], y = b[(vDSP_Stride)i * ib];
		sum[(vDSP_Stride)i * isum] = x + y;
		diff[(vDSP_Stride)i * idiff] = y - x;
	}
}

void vDSP_vaddsubD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *sum, vDSP_Stride isum, double *diff, vDSP_Stride idiff, vDSP_Length n)
{
	// The first input is subtracted from the second one, measured on macOS 27.3.
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double x = a[(vDSP_Stride)i * ia], y = b[(vDSP_Stride)i * ib];
		sum[(vDSP_Stride)i * isum] = x + y;
		diff[(vDSP_Stride)i * idiff] = y - x;
	}
}

void vDSP_vswap(float *a, vDSP_Stride ia, float *b, vDSP_Stride ib, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride x = (vDSP_Stride)i * ia, y = (vDSP_Stride)i * ib;
		const float value = a[x];
		a[x] = b[y];
		b[y] = value;
	}
}

void vDSP_vswapD(double *a, vDSP_Stride ia, double *b, vDSP_Stride ib, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride x = (vDSP_Stride)i * ia, y = (vDSP_Stride)i * ib;
		const double value = a[x];
		a[x] = b[y];
		b[y] = value;
	}
}

void vDSP_vcmprs(const float *a, vDSP_Stride ia, const float *mask, vDSP_Stride imask, float *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_Length written = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		if (mask[(vDSP_Stride)i * imask] != 0)
			out[(vDSP_Stride)written++ * iout] = a[(vDSP_Stride)i * ia];
	}
}

void vDSP_vcmprsD(const double *a, vDSP_Stride ia, const double *mask, vDSP_Stride imask, double *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_Length written = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		if (mask[(vDSP_Stride)i * imask] != 0)
			out[(vDSP_Stride)written++ * iout] = a[(vDSP_Stride)i * ia];
	}
}

void vDSP_vgathr(const float *a, const vDSP_Length *indices, vDSP_Stride iindices, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[indices[(vDSP_Stride)i * iindices] - 1];
}

void vDSP_vgathrD(const double *a, const vDSP_Length *indices, vDSP_Stride iindices, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[indices[(vDSP_Stride)i * iindices] - 1];
}

void vDSP_vindex(const float *a, const float *indices, vDSP_Stride iindices, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)indices[(vDSP_Stride)i * iindices]];
}

void vDSP_vindexD(const double *a, const double *indices, vDSP_Stride iindices, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)indices[(vDSP_Stride)i * iindices]];
}

void vDSP_polar(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia, oi = (vDSP_Stride)i * iout;
		const float x = a[ai], y = a[ai + 1];
		out[oi] = hypotf(x, y);
		out[oi + 1] = atan2f(y, x);
	}
}

void vDSP_polarD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia, oi = (vDSP_Stride)i * iout;
		const double x = a[ai], y = a[ai + 1];
		out[oi] = hypot(x, y);
		out[oi + 1] = atan2(y, x);
	}
}

void vDSP_rect(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia, oi = (vDSP_Stride)i * iout;
		const float radius = a[ai], angle = a[ai + 1];
		out[oi] = radius * cosf(angle);
		out[oi + 1] = radius * sinf(angle);
	}
}

void vDSP_rectD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia, oi = (vDSP_Stride)i * iout;
		const double radius = a[ai], angle = a[ai + 1];
		out[oi] = radius * cos(angle);
		out[oi + 1] = radius * sin(angle);
	}
}

void vDSP_sve_svesq(const float *a, vDSP_Stride ia, float *sum, float *squares, vDSP_Length n)
{
	float total = 0, sq = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const float x = a[(vDSP_Stride)i * ia];
		total += x;
		sq += x * x;
	}
	*sum = total;
	*squares = sq;
}

void vDSP_sve_svesqD(const double *a, vDSP_Stride ia, double *sum, double *squares, vDSP_Length n)
{
	double total = 0, sq = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double x = a[(vDSP_Stride)i * ia];
		total += x;
		sq += x * x;
	}
	*sum = total;
	*squares = sq;
}

void vDSP_meamgv(const float *a, vDSP_Stride ia, float *out, vDSP_Length n)
{
	vDSP_svemg(a, ia, out, n);
	*out /= (float)n;
}

void vDSP_meamgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n)
{
	vDSP_svemgD(a, ia, out, n);
	*out /= (double)n;
}

void vDSP_svesqD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n)
{
	double squares = 0;
	for (vDSP_Length i = 0; i < n; ++i)
		squares += a[(vDSP_Stride)i * ia] * a[(vDSP_Stride)i * ia];
	*out = squares;
}

void vDSP_maxmgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n)
{
	if (n == 0)
	{
		// QUIRK: the empty maximum magnitude reduction writes its sentinel.
		// macOS 27.3 arm64 black-box observation (tier 2).
		// Test: testObservedVectors.
		*out = 0;
		return;
	}
	double best = fabs(a[0]);

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double value = fabs(a[(vDSP_Stride)i * ia]);
		if (value > best)
		{
			best = value;

		}
	}
	*out = best;
}

void vDSP_minmgv(const float *a, vDSP_Stride ia, float *out, vDSP_Length n)
{
	if (n == 0)
	{
		// QUIRK: the empty minimum magnitude reduction writes its sentinel.
		// macOS 27.3 arm64 black-box observation (tier 2).
		// Test: testObservedVectors.
		*out = INFINITY;
		return;
	}
	float best = fabsf(a[0]);

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float value = fabsf(a[(vDSP_Stride)i * ia]);
		if (value < best)
		{
			best = value;

		}
	}
	*out = best;
}

void vDSP_minmgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n)
{
	if (n == 0)
	{
		// QUIRK: the empty minimum magnitude reduction writes its sentinel.
		// macOS 27.3 arm64 black-box observation (tier 2).
		// Test: testObservedVectors.
		*out = INFINITY;
		return;
	}
	double best = fabs(a[0]);

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double value = fabs(a[(vDSP_Stride)i * ia]);
		if (value < best)
		{
			best = value;

		}
	}
	*out = best;
}

void vDSP_maxmgvi(const float *a, vDSP_Stride ia, float *out, vDSP_Length *index, vDSP_Length n)
{
	if (n == 0)
		return;
	float best = fabsf(a[0]);
	vDSP_Length bestIndex = 0;

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float value = fabsf(a[(vDSP_Stride)i * ia]);
		if (value > best)
		{
			best = value;
			bestIndex = i;

		}
	}
	*out = best;
	*index = bestIndex * ia;
}

void vDSP_maxmgviD(const double *a, vDSP_Stride ia, double *out, vDSP_Length *index, vDSP_Length n)
{
	if (n == 0)
		return;
	double best = fabs(a[0]);
	vDSP_Length bestIndex = 0;

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double value = fabs(a[(vDSP_Stride)i * ia]);
		if (value > best)
		{
			best = value;
			bestIndex = i;

		}
	}
	*out = best;
	*index = bestIndex * ia;
}

void vDSP_minmgvi(const float *a, vDSP_Stride ia, float *out, vDSP_Length *index, vDSP_Length n)
{
	if (n == 0)
		return;
	float best = fabsf(a[0]);
	vDSP_Length bestIndex = 0;

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float value = fabsf(a[(vDSP_Stride)i * ia]);
		if (value < best)
		{
			best = value;
			bestIndex = i;

		}
	}
	*out = best;
	*index = bestIndex * ia;
}

void vDSP_minmgviD(const double *a, vDSP_Stride ia, double *out, vDSP_Length *index, vDSP_Length n)
{
	if (n == 0)
		return;
	double best = fabs(a[0]);
	vDSP_Length bestIndex = 0;

	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double value = fabs(a[(vDSP_Stride)i * ia]);
		if (value < best)
		{
			best = value;
			bestIndex = i;

		}
	}
	*out = best;
	*index = bestIndex * ia;
}

void vDSP_normalize(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, float *mean, float *deviation, vDSP_Length n)
{
	if (n == 0)
		return;
	double total = 0;
	for (vDSP_Length i = 0; i < n; ++i)
		total += a[(vDSP_Stride)i * ia];
	const double average = total / n;
	double squares = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double diff = a[(vDSP_Stride)i * ia] - average;
		squares += diff * diff;
	}
	const double sigma = sqrt(squares / n);
	*mean = (float)average;
	*deviation = (float)sigma;
	if (out)
	{
		for (vDSP_Length i = 0; i < n; ++i)
			out[(vDSP_Stride)i * iout] = (float)((a[(vDSP_Stride)i * ia] - average) / sigma);
	}
}

void vDSP_normalizeD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, double *mean, double *deviation, vDSP_Length n)
{
	if (n == 0)
		return;
	double total = 0;
	for (vDSP_Length i = 0; i < n; ++i)
		total += a[(vDSP_Stride)i * ia];
	const double average = total / n;
	double squares = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double diff = a[(vDSP_Stride)i * ia] - average;
		squares += diff * diff;
	}
	const double sigma = sqrt(squares / n);
	*mean = (double)average;
	*deviation = (double)sigma;
	if (out)
	{
		for (vDSP_Length i = 0; i < n; ++i)
			out[(vDSP_Stride)i * iout] = (double)((a[(vDSP_Stride)i * ia] - average) / sigma);
	}
}

void vDSP_vavlin(const float *a, vDSP_Stride ia, const float *weight, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float w = *weight;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		float *value = &out[(vDSP_Stride)i * iout];
		*value = (*value * w + a[(vDSP_Stride)i * ia]) / (w + 1);
	}
}

void vDSP_vavlinD(const double *a, vDSP_Stride ia, const double *weight, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double w = *weight;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		double *value = &out[(vDSP_Stride)i * iout];
		*value = (*value * w + a[(vDSP_Stride)i * ia]) / (w + 1);
	}
}

void vDSP_vrsum(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float step = *scale;
	float sum = 0;

	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float current = a[(vDSP_Stride)i * ia];
		sum += current * step;

		out[(vDSP_Stride)i * iout] = sum;
	}
}

void vDSP_vrsumD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double step = *scale;
	double sum = 0;

	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double current = a[(vDSP_Stride)i * ia];
		sum += current * step;

		out[(vDSP_Stride)i * iout] = sum;
	}
}

void vDSP_vtrapz(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float step = *scale;
	float sum = 0;
	float previous = a[0];
	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float current = a[(vDSP_Stride)i * ia];
		sum += (previous + current) * (step / 2);
		previous = current;
		out[(vDSP_Stride)i * iout] = sum;
	}
}

void vDSP_vtrapzD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double step = *scale;
	double sum = 0;
	double previous = a[0];
	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double current = a[(vDSP_Stride)i * ia];
		sum += (previous + current) * (step / 2);
		previous = current;
		out[(vDSP_Stride)i * iout] = sum;
	}
}

typedef struct {
	long double finite;
	vDSP_Length nan, positiveInfinity, negativeInfinity;
} WindowSum;

static void changeWindowSum(WindowSum *sum, long double value, bool entering)
{
	if (isfinite(value))
	{
		sum->finite += entering ? value : -value;
		return;
	}
	vDSP_Length *count = isnan(value) ? &sum->nan :
	    value > 0 ? &sum->positiveInfinity : &sum->negativeInfinity;
	if (entering)
		++*count;
	else
		--*count;
}

static long double windowSumValue(const WindowSum *sum)
{
	if (sum->nan || (sum->positiveInfinity && sum->negativeInfinity))
		return NAN;
	if (sum->positiveInfinity || sum->negativeInfinity)
		return sum->positiveInfinity ? INFINITY : -INFINITY;
	return sum->finite;
}

void vDSP_vswsum(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window)
{
	if (n == 0 || window == 0)
		return;
	// QUIRK: nonunit strides use a rolling subtotal. An infinity leaving
	// the window leaves a NaN subtotal. macOS 27.3 arm64 (tier 2).
	// Test: testObservedVectors.
	if (ia != 1 || iout != 1)
	{
		float rolling = 0;
		for (vDSP_Length i = 0; i < window; ++i)
			rolling += a[(vDSP_Stride)i * ia];
		for (vDSP_Length i = 0; i < n - 1; ++i)
		{
			const float remove = a[(vDSP_Stride)i * ia];
			const float add = a[(vDSP_Stride)(i + window) * ia];
			out[(vDSP_Stride)i * iout] = rolling;
			rolling = (rolling - remove) + add;
		}
		out[(vDSP_Stride)(n - 1) * iout] = rolling;
		return;
	}
	WindowSum sum = {0};
	for (vDSP_Length i = 0; i < window; ++i)
		changeWindowSum(&sum, a[(vDSP_Stride)i * ia], true);
	for (vDSP_Length i = 0; i < n - 1; ++i)
	{
		const float departing = a[(vDSP_Stride)i * ia];
		const float entering = a[(vDSP_Stride)(i + window) * ia];
		out[(vDSP_Stride)i * iout] = (float)windowSumValue(&sum);
		changeWindowSum(&sum, departing, false);
		changeWindowSum(&sum, entering, true);
	}
	out[(vDSP_Stride)(n - 1) * iout] = (float)windowSumValue(&sum);
}

void vDSP_vswsumD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window)
{
	if (n == 0 || window == 0)
		return;
	// QUIRK: nonunit strides use a rolling subtotal. An infinity leaving
	// the window leaves a NaN subtotal. macOS 27.3 arm64 (tier 2).
	// Test: testObservedVectors.
	if (ia != 1 || iout != 1)
	{
		double rolling = 0;
		for (vDSP_Length i = 0; i < window; ++i)
			rolling += a[(vDSP_Stride)i * ia];
		for (vDSP_Length i = 0; i < n - 1; ++i)
		{
			const double remove = a[(vDSP_Stride)i * ia];
			const double add = a[(vDSP_Stride)(i + window) * ia];
			out[(vDSP_Stride)i * iout] = rolling;
			rolling = (rolling - remove) + add;
		}
		out[(vDSP_Stride)(n - 1) * iout] = rolling;
		return;
	}
	WindowSum sum = {0};
	for (vDSP_Length i = 0; i < window; ++i)
		changeWindowSum(&sum, a[(vDSP_Stride)i * ia], true);
	for (vDSP_Length i = 0; i < n - 1; ++i)
	{
		const double departing = a[(vDSP_Stride)i * ia];
		const double entering = a[(vDSP_Stride)(i + window) * ia];
		out[(vDSP_Stride)i * iout] = (double)windowSumValue(&sum);
		changeWindowSum(&sum, departing, false);
		changeWindowSum(&sum, entering, true);
	}
	out[(vDSP_Stride)(n - 1) * iout] = (double)windowSumValue(&sum);
}

void vDSP_vrampmul(const float *a, vDSP_Stride ia, float *start, const float *step, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * (first + (float)i * advance);
	*start = first + (float)n * advance;
}

void vDSP_vrampmulD(const double *a, vDSP_Stride ia, double *start, const double *step, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = a[(vDSP_Stride)i * ia] * (first + (double)i * advance);
	*start = first + (double)n * advance;
}

void vDSP_vrampmul2D(const double *a, const double *b, vDSP_Stride stride, double *start, const double *step, double *outA, double *outB, vDSP_Stride outStride, vDSP_Length n)
{
	if (n == 0)
		return;
	const double first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double gain = first + (double)i * advance;
		const vDSP_Stride input = (vDSP_Stride)i * stride, output = (vDSP_Stride)i * outStride;
		const double x = a[input], y = b[input];
		outA[output] = gain * x;
		outB[output] = gain * y;
	}
	*start = first + (double)n * advance;
}

void vDSP_vrampmuladd(const float *a, vDSP_Stride ia, float *start, const float *step, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] += a[(vDSP_Stride)i * ia] * (first + (float)i * advance);
	*start = first + (float)n * advance;
}

void vDSP_vrampmuladdD(const double *a, vDSP_Stride ia, double *start, const double *step, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] += a[(vDSP_Stride)i * ia] * (first + (double)i * advance);
	*start = first + (double)n * advance;
}

void vDSP_vrampmuladd2D(const double *a, const double *b, vDSP_Stride stride, double *start, const double *step, double *outA, double *outB, vDSP_Stride outStride, vDSP_Length n)
{
	if (n == 0)
		return;
	const double first = *start, advance = *step;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double gain = first + (double)i * advance;
		const vDSP_Stride input = (vDSP_Stride)i * stride, output = (vDSP_Stride)i * outStride;
		const double x = a[input], y = b[input];
		outA[output] += gain * x;
		outB[output] += gain * y;
	}
	*start = first + (double)n * advance;
}

void vDSP_vgenD(const double *a, const double *b, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double first = *a, last = *b;
	out[0] = first;
	if (n == 1)
		return;
	const double step = (last - first) / (double)(n - 1);
	for (vDSP_Length i = 1; i < n - 1; ++i)
		out[(vDSP_Stride)i * iout] = first + (double)i * step;
	out[(vDSP_Stride)(n - 1) * iout] = last;
}

void vDSP_vpolyD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length degree)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const double x = b[(vDSP_Stride)i * ib];
		double result = a[0];
		for (vDSP_Length j = 0; j < degree; ++j)
			result = result * x + a[(vDSP_Stride)(j + 1) * ia];
		out[(vDSP_Stride)i * iout] = result;
	}
}

void vDSP_vdbconD(const double *a, vDSP_Stride ia, const double *reference, double *out, vDSP_Stride iout, vDSP_Length n, unsigned int flag)
{
	if (n == 0)
		return;
	const double base = *reference, scale = flag ? 20 : 10;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = scale * log10(a[(vDSP_Stride)i * ia] / base);
}

void vDSP_hann_window(float *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;
	const double factor = (flag & vDSP_HANN_NORM) ? 0.816496580927726 : 0.5;
	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (float)(factor * (1 - cos(angle)));
	}
}

void vDSP_hann_windowD(double *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;
	const double factor = (flag & vDSP_HANN_NORM) ? 0.816496580927726 : 0.5;
	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (double)(factor * (1 - cos(angle)));
	}
}

void vDSP_hamm_window(float *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;

	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (float)(0.54 - 0.46 * cos(angle));
	}
}

void vDSP_hamm_windowD(double *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;

	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (double)(0.54 - 0.46 * cos(angle));
	}
}

void vDSP_blkman_window(float *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;

	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (float)(0.42 - 0.5 * cos(angle) + 0.08 * cos(2 * angle));
	}
}

void vDSP_blkman_windowD(double *out, vDSP_Length n, int flag)
{
	const vDSP_Length count = (flag & vDSP_HALF_WINDOW) ? n / 2 + n % 2 : n;

	for (vDSP_Length i = 0; i < count; ++i)
	{
		const double angle = 6.28318530717958647693 * (double)i / (double)n;
		out[i] = (double)(0.42 - 0.5 * cos(angle) + 0.08 * cos(2 * angle));
	}
}
