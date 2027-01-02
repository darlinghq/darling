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
#include <complex.h>
#include <math.h>
#include <string.h>


static float complex makeComplex(float real, float imag)
{
	// C11 stores the real and imaginary parts as two successive floats.
	const float parts[] = {real, imag};
	float complex result;
	memcpy(&result, parts, sizeof(result));
	return result;
}

static double complex makeComplexD(double real, double imag)
{
	const double parts[] = {real, imag};
	double complex result;
	memcpy(&result, parts, sizeof(result));
	return result;
}

void vDSP_zvmov(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = aj;
	}
}

void vDSP_zvmovD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = aj;
	}
}

void vDSP_zvneg(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = -ar;
		out->imagp[dst] = -aj;
	}
}

void vDSP_zvnegD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = -ar;
		out->imagp[dst] = -aj;
	}
}

void vDSP_zvconj(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = -aj;
	}
}

void vDSP_zvconjD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = -aj;
	}
}

void vDSP_zvabs(const DSPSplitComplex *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = hypotf(ar, aj);
	}
}

void vDSP_zvabsD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = hypot(ar, aj);
	}
}

void vDSP_zvphas(const DSPSplitComplex *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = atan2f(aj, ar);
	}
}

void vDSP_zvphasD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = atan2(aj, ar);
	}
}

void vDSP_zvmags(const DSPSplitComplex *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = ar * ar + aj * aj;
	}
}

void vDSP_zvmagsD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		out[(vDSP_Stride)i * iout] = ar * ar + aj * aj;
	}
}

void vDSP_zvmgsa(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		out[(vDSP_Stride)i * iout] = ar * ar + aj * aj + br;
	}
}

void vDSP_zvmgsaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		out[(vDSP_Stride)i * iout] = ar * ar + aj * aj + br;
	}
}

void vDSP_zvfill(const DSPSplitComplex *a, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float ar = a->realp[0], aj = a->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = aj;
	}
}

void vDSP_zvfillD(const DSPDoubleSplitComplex *a, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double ar = a->realp[0], aj = a->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar;
		out->imagp[dst] = aj;
	}
}

void vDSP_zvadd(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar + br;
		out->imagp[dst] = aj + bj;
	}
}

void vDSP_zvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar + br;
		out->imagp[dst] = aj + bj;
	}
}

void vDSP_zvsub(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar - br;
		out->imagp[dst] = aj - bj;
	}
}

void vDSP_zvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar - br;
		out->imagp[dst] = aj - bj;
	}
}

void vDSP_zvcmul(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br + aj * bj;
		out->imagp[dst] = ar * bj - aj * br;
	}
}

void vDSP_zvcmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br + aj * bj;
		out->imagp[dst] = ar * bj - aj * br;
	}
}

void vDSP_zvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, int conjugate)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const double imag = conjugate < 0 ? -aj : aj;
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = fma(-imag, bj, ar * br);
		out->imagp[dst] = fma(imag, br, ar * bj);
	}
}

void vDSP_zvdiv(const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];

		// Use C complex division to avoid overflowing the square of the divisor.
		const float complex value = makeComplex(ar, aj);
		const float complex divisor = makeComplex(br, bj);
		const float complex quotient = value / divisor;
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = crealf(quotient);
		out->imagp[dst] = cimagf(quotient);
	}
}

void vDSP_zvdivD(const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];

		// Use C complex division to avoid overflowing the square of the divisor.
		const double complex value = makeComplexD(ar, aj);
		const double complex divisor = makeComplexD(br, bj);
		const double complex quotient = value / divisor;
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = creal(quotient);
		out->imagp[dst] = cimag(quotient);
	}
}

void vDSP_zrvadd(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar + br;
		out->imagp[dst] = aj;
	}
}

void vDSP_zrvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar + br;
		out->imagp[dst] = aj;
	}
}

void vDSP_zrvsub(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar - br;
		out->imagp[dst] = aj;
	}
}

void vDSP_zrvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar - br;
		out->imagp[dst] = aj;
	}
}

void vDSP_zrvmul(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br;
		out->imagp[dst] = aj * br;
	}
}

void vDSP_zrvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br;
		out->imagp[dst] = aj * br;
	}
}

void vDSP_zrvdiv(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar / br;
		out->imagp[dst] = aj / br;
	}
}

void vDSP_zrvdivD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar / br;
		out->imagp[dst] = aj / br;
	}
}

void vDSP_zvma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const float cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr;
		out->imagp[dst] = ar * bj + aj * br + cj;
	}
}

void vDSP_zvmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const double cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr;
		out->imagp[dst] = ar * bj + aj * br + cj;
	}
}

void vDSP_zvcma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const float cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br + aj * bj + cr;
		out->imagp[dst] = ar * bj - aj * br + cj;
	}
}

void vDSP_zvcmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const double cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br + aj * bj + cr;
		out->imagp[dst] = ar * bj - aj * br + cj;
	}
}

void vDSP_zvmmaa(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *d, vDSP_Stride id, const DSPSplitComplex *e, vDSP_Stride ie, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const float cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride di = (vDSP_Stride)i * id;
		const float dr = d->realp[di], dj = d->imagp[di];
		const vDSP_Stride ei = (vDSP_Stride)i * ie;
		const float er = e->realp[ei], ej = e->imagp[ei];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr * dr - cj * dj + er;
		out->imagp[dst] = ar * bj + aj * br + cr * dj + cj * dr + ej;
	}
}

void vDSP_zvmmaaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *d, vDSP_Stride id, const DSPDoubleSplitComplex *e, vDSP_Stride ie, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const double cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride di = (vDSP_Stride)i * id;
		const double dr = d->realp[di], dj = d->imagp[di];
		const vDSP_Stride ei = (vDSP_Stride)i * ie;
		const double er = e->realp[ei], ej = e->imagp[ei];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr * dr - cj * dj + er;
		out->imagp[dst] = ar * bj + aj * br + cr * dj + cj * dr + ej;
	}
}

void vDSP_zvzsml(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float br = b->realp[0], bj = b->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj;
		out->imagp[dst] = ar * bj + aj * br;
	}
}

void vDSP_zvzsmlD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double br = b->realp[0], bj = b->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj;
		out->imagp[dst] = ar * bj + aj * br;
	}
}

void vDSP_zvsma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float br = b->realp[0], bj = b->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const float cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr;
		out->imagp[dst] = ar * bj + aj * br + cj;
	}
}

void vDSP_zvsmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double br = b->realp[0], bj = b->imagp[0];
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride ci = (vDSP_Stride)i * ic;
		const double cr = c->realp[ci], cj = c->imagp[ci];
		const vDSP_Stride dst = (vDSP_Stride)i * iout;
		out->realp[dst] = ar * br - aj * bj + cr;
		out->imagp[dst] = ar * bj + aj * br + cj;
	}
}

void vDSP_zdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	float real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		real += ar * br - aj * bj;
		imag += ar * bj + aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_zdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	double real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		real += ar * br - aj * bj;
		imag += ar * bj + aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_zidotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	float real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const float br = b->realp[bi], bj = b->imagp[bi];
		real += ar * br + aj * bj;
		imag += ar * bj - aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_zidotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	double real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const vDSP_Stride bi = (vDSP_Stride)i * ib;
		const double br = b->realp[bi], bj = b->imagp[bi];
		real += ar * br + aj * bj;
		imag += ar * bj - aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_zrdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	float real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const float ar = a->realp[ai], aj = a->imagp[ai];
		const float br = b[(vDSP_Stride)i * ib];
		real += ar * br;
		imag += aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_zrdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	double real = 0, imag = 0;
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		const double ar = a->realp[ai], aj = a->imagp[ai];
		const double br = b[(vDSP_Stride)i * ib];
		real += ar * br;
		imag += aj * br;
	}
	out->realp[0] = real;
	out->imagp[0] = imag;
}

void vDSP_ctozD(const DSPDoubleComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const unsigned char *src = (const unsigned char *)a + (vDSP_Stride)i * ia * (vDSP_Stride)sizeof(double);
		const vDSP_Stride oi = (vDSP_Stride)i * iout;
		memmove(&out->realp[oi], src, sizeof(double));
		memmove(&out->imagp[oi], src + sizeof(double), sizeof(double));
	}
}

void vDSP_ztocD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, DSPDoubleComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		unsigned char *dst = (unsigned char *)out + (vDSP_Stride)i * iout * (vDSP_Stride)sizeof(double);
		const vDSP_Stride ai = (vDSP_Stride)i * ia;
		memmove(dst, &a->realp[ai], sizeof(double));
		memmove(dst + sizeof(double), &a->imagp[ai], sizeof(double));
	}
}

#define SPECTRA(T, S, Z) \
void vDSP_zaspec##S(const Z *a, T *out, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T re = a->realp[i], im = a->imagp[i]; \
		out[i] += re * re + im * im; \
	} \
} \
void vDSP_zcspec##S(const Z *a, const Z *b, const Z *out, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T ar = a->realp[i], ai = a->imagp[i]; \
		const T br = b->realp[i], bi = b->imagp[i]; \
		out->realp[i] += ar * br + ai * bi; \
		out->imagp[i] += ar * bi - ai * br; \
	} \
} \
void vDSP_zcoher##S(const T *autoA, const T *autoB, const Z *cross, T *out, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const T re = cross->realp[i], im = cross->imagp[i]; \
		out[i] = (re * re + im * im) / (autoA[i] * autoB[i]); \
	} \
}

SPECTRA(float, , DSPSplitComplex)
SPECTRA(double, D, DSPDoubleSplitComplex)
