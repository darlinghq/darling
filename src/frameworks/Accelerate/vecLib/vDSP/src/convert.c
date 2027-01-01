/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#pragma STDC FP_CONTRACT OFF

#include <vDSP/vDSP.h>
#include <math.h>
#include <string.h>

// The stride of a DSPComplex vector counts floats, so it is twice the number of elements stepped.
// Use memcpy so signaling/quiet NaN payloads and signed zeros are preserved bit-for-bit.

void vDSP_ctoz(const DSPComplex* __C, vDSP_Stride __IC, const DSPSplitComplex* __Z, vDSP_Stride __IZ, vDSP_Length __N)
{
	const float* const src = (const float*) __C;
	for (vDSP_Length n = 0; n < __N; n++)
	{
		const long srcIdx = (long) n * __IC;
		const long dstIdx = (long) n * __IZ;
		memcpy(&__Z->realp[dstIdx], &src[srcIdx], sizeof(float));
		memcpy(&__Z->imagp[dstIdx], &src[srcIdx + 1], sizeof(float));
	}
}

void vDSP_ztoc(const DSPSplitComplex* __Z, vDSP_Stride __IZ, DSPComplex* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	float* const dst = (float*) __C;
	for (vDSP_Length n = 0; n < __N; n++)
	{
		const long srcIdx = (long) n * __IZ;
		const long dstIdx = (long) n * __IC;
		memcpy(&dst[dstIdx], &__Z->realp[srcIdx], sizeof(float));
		memcpy(&dst[dstIdx + 1], &__Z->imagp[srcIdx], sizeof(float));
	}
}

// Every float is exactly representable as a double, so widening is lossless.
void vDSP_vspdp(const float* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	for (vDSP_Length n = 0; n < __N; n++)
		__C[(long) n * __IC] = (double) __A[(long) n * __IA];
}

// Narrowing rounds with the current floating-point rounding mode, as a C conversion does.
void vDSP_vdpsp(const double* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	for (vDSP_Length n = 0; n < __N; n++)
		__C[(long) n * __IC] = (float) __A[(long) n * __IA];
}

// __Conjugate >= 0 computes C = A * B; __Conjugate < 0 computes C = conj(A) * B.
// Explicit FMA ordering matches macOS ARM64 Accelerate to 0 ULP.
void vDSP_zvmul(const DSPSplitComplex* __A, vDSP_Stride __IA, const DSPSplitComplex* __B, vDSP_Stride __IB, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate)
{
	if (__Conjugate >= 0)
	{
		for (vDSP_Length n = 0; n < __N; n++)
		{
			const long ia = (long) n * __IA;
			const long ib = (long) n * __IB;
			const long ic = (long) n * __IC;
			const float ar = __A->realp[ia], ai = __A->imagp[ia];
			const float br = __B->realp[ib], bi = __B->imagp[ib];

			__C->realp[ic] = fmaf(-ai, bi, ar * br);
			__C->imagp[ic] = fmaf(ai, br, ar * bi);
		}
	}
	else
	{
		for (vDSP_Length n = 0; n < __N; n++)
		{
			const long ia = (long) n * __IA;
			const long ib = (long) n * __IB;
			const long ic = (long) n * __IC;
			const float ar = __A->realp[ia], ai = __A->imagp[ia];
			const float br = __B->realp[ib], bi = __B->imagp[ib];

			__C->realp[ic] = fmaf(ar, br, ai * bi);
			__C->imagp[ic] = fmaf(ar, bi, -(ai * br));
		}
	}
}
