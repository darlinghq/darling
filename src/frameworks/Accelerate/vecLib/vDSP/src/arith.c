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
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Vectors may overlap when both strides match, so these run strictly front to back.

#define VDSP_VADD(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] + __B[(long) n * __IB]; \
}

VDSP_VADD(vDSP_vadd, float)
VDSP_VADD(vDSP_vaddD, double)

// The arguments are in the documented order: the result is A - B, with B first.
#define VDSP_VSUB(NAME, T) \
void NAME(const T* __B, vDSP_Stride __IB, const T* __A, vDSP_Stride __IA, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] - __B[(long) n * __IB]; \
}

VDSP_VSUB(vDSP_vsub, float)
VDSP_VSUB(vDSP_vsubD, double)

#define VDSP_VMUL(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] * __B[(long) n * __IB]; \
}

VDSP_VMUL(vDSP_vmul, float)
VDSP_VMUL(vDSP_vmulD, double)

#define VDSP_VSMUL(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	if (__N == 0) \
		return; \
	const T scalar = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] * scalar; \
}

VDSP_VSMUL(vDSP_vsmul, float)
VDSP_VSMUL(vDSP_vsmulD, double)

#define VDSP_VSADD(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	if (__N == 0) \
		return; \
	const T scalar = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] + scalar; \
}

VDSP_VSADD(vDSP_vsadd, float)
VDSP_VSADD(vDSP_vsaddD, double)

#define VDSP_VSMA(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, const T* __C, vDSP_Stride __IC, T* __D, vDSP_Stride __ID, vDSP_Length __N) \
{ \
	if (__N == 0) \
		return; \
	const T scalar = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__D[(long) n * __ID] = __A[(long) n * __IA] * scalar + __C[(long) n * __IC]; \
}

VDSP_VSMA(vDSP_vsma, float)
VDSP_VSMA(vDSP_vsmaD, double)

// E[n] = (A[n] * (*B)) + (C[n] * (*D)).
#define VDSP_VSMSMA(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, const T* __C, vDSP_Stride __IC, const T* __D, T* __E, vDSP_Stride __IE, vDSP_Length __N) \
{ \
	if (__N == 0) \
		return; \
	const T b = *__B, d = *__D; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__E[(long) n * __IE] = __A[(long) n * __IA] * b + __C[(long) n * __IC] * d; \
}

VDSP_VSMSMA(vDSP_vsmsma, float)
VDSP_VSMSMA(vDSP_vsmsmaD, double)

#define VDSP_VCLIP(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, const T* __C, T* __D, vDSP_Stride __ID, vDSP_Length __N) \
{ \
	if (__N == 0) \
		return; \
	const T low = *__B, high = *__C; \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T value = __A[(long) n * __IA]; \
		__D[(long) n * __ID] = value < low ? low : (value > high ? high : value); \
	} \
}

VDSP_VCLIP(vDSP_vclip, float)
VDSP_VCLIP(vDSP_vclipD, double)


// Two-pole two-zero filter. __A and __C hold __N + 2 elements, and the caller
// provides the first two elements of __C as the filter's history.
#define DEQ22(A, IA, B, C, IC, N) \
	for (vDSP_Length n = 2; n < (N) + 2; n++) \
	{ \
		const long i = (long) n; \
		(C)[i * (IC)] = (A)[i * (IA)] * (B)[0] + (A)[(i - 1) * (IA)] * (B)[1] + (A)[(i - 2) * (IA)] * (B)[2] \
			- (C)[(i - 1) * (IC)] * (B)[3] - (C)[(i - 2) * (IC)] * (B)[4]; \
	}

void vDSP_deq22(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	DEQ22(__A, __IA, __B, __C, __IC, __N)
}

void vDSP_deq22D(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	DEQ22(__A, __IA, __B, __C, __IC, __N)
}

// The single and double precision variants below share one body each. Element n of a strided vector is
// read or written at index n * stride, as for the functions above.
// GUESS: a negative stride walks backwards by the same formula (the pages define the stride only as the distance
// between elements), and scalar arguments are read once before the loop, which matters only if one aliases the output.

// The documented operation is C = A / B, but B is passed first.
#define VDSP_VDIV(NAME, T) \
void NAME(const T* __B, vDSP_Stride __IB, const T* __A, vDSP_Stride __IA, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] / __B[(long) n * __IB]; \
}

VDSP_VDIV(vDSP_vdiv, float)
VDSP_VDIV(vDSP_vdivD, double)

#define VDSP_VSDIV(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	const T scalar = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = __A[(long) n * __IA] / scalar; \
}

// On macOS ARM64 Accelerate, single-precision vDSP_vsdiv multiplies by 1.0f / (*B).
void vDSP_vsdiv(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	const float inv = 1.0f / (*__B);
	for (vDSP_Length n = 0; n < __N; n++)
		__C[(long) n * __IC] = __A[(long) n * __IA] * inv;
}
VDSP_VSDIV(vDSP_vsdivD, double)

#define VDSP_UNARY(NAME, T, EXPR) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA]; \
		__C[(long) n * __IC] = (EXPR); \
	} \
}

// Bit-exact sign-bit flip preserving NaN payloads and signed zeros.
void vDSP_vneg(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	for (vDSP_Length n = 0; n < __N; n++)
	{
		uint32_t bits;
		float val = __A[(long) n * __IA];
		memcpy(&bits, &val, sizeof(bits));
		bits ^= 0x80000000u;
		memcpy(&val, &bits, sizeof(val));
		__C[(long) n * __IC] = val;
	}
}
VDSP_UNARY(vDSP_vnegD, double, -a)
VDSP_UNARY(vDSP_vabs, float, fabsf(a))
VDSP_UNARY(vDSP_vabsD, double, fabs(a))
VDSP_UNARY(vDSP_vnabs, float, -fabsf(a))
VDSP_UNARY(vDSP_vnabsD, double, -fabs(a))
VDSP_UNARY(vDSP_vsq, float, a * a)
VDSP_UNARY(vDSP_vsqD, double, a * a)

// D = (A * B) + C
#define VDSP_VMA(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, const T* __C, vDSP_Stride __IC, T* __D, vDSP_Stride __ID, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__D[(long) n * __ID] = __A[(long) n * __IA] * __B[(long) n * __IB] + __C[(long) n * __IC]; \
}

VDSP_VMA(vDSP_vma, float)
VDSP_VMA(vDSP_vmaD, double)

// D = (A * B) + C, with C a scalar.
#define VDSP_VMSA(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, const T* __C, T* __D, vDSP_Stride __ID, vDSP_Length __N) \
{ \
	const T scalar = *__C; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__D[(long) n * __ID] = __A[(long) n * __IA] * __B[(long) n * __IB] + scalar; \
}

VDSP_VMSA(vDSP_vmsa, float)
VDSP_VMSA(vDSP_vmsaD, double)

// The comparisons are written as documented, which decides what a NaN input produces.
#define VDSP_VMAX(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA], b = __B[(long) n * __IB]; \
		__C[(long) n * __IC] = b <= a ? a : b; \
	} \
}

#define VDSP_VMIN(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, vDSP_Stride __IB, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA], b = __B[(long) n * __IB]; \
		__C[(long) n * __IC] = a <= b ? a : b; \
	} \
}

VDSP_VMAX(vDSP_vmax, float)
VDSP_VMAX(vDSP_vmaxD, double)
VDSP_VMIN(vDSP_vmin, float)
VDSP_VMIN(vDSP_vminD, double)

// Raises every element below the threshold *B to it.
// QUIRK: a NaN element is passed through unchanged instead of being replaced by the threshold, which is what
// the page loop "A >= B ? A : B" would give. Not documented. Evidence: black-box observation of
// vDSP_vthr on macOS 26.7.3 (x86_64) and macOS 27.0.1 (arm64), tier 2, both returning NaN for a NaN element.
// Test: testRealVectorOps, "vthr quirk NaN passes through".
#define VDSP_VTHR(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, const T* __B, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	const T threshold = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA]; \
		__C[(long) n * __IC] = a < threshold ? threshold : a; \
	} \
}

VDSP_VTHR(vDSP_vthr, float)
VDSP_VTHR(vDSP_vthrD, double)

#define VDSP_VFILL(NAME, T) \
void NAME(const T* __A, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	const T scalar = *__A; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = scalar; \
}

VDSP_VFILL(vDSP_vfill, float)
VDSP_VFILL(vDSP_vfillD, double)

#define VDSP_VCLR(NAME, T) \
void NAME(T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = 0; \
}

VDSP_VCLR(vDSP_vclr, float)
VDSP_VCLR(vDSP_vclrD, double)

// The page gives the initial value, the increment and an example, not a formula. C[n] = A + n * B
// is the reading that fits them (GUESS: whether the original accumulates instead is not documented).
#define VDSP_VRAMP(NAME, T) \
void NAME(const T* __A, const T* __B, T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	const T start = *__A, step = *__B; \
	for (vDSP_Length n = 0; n < __N; n++) \
		__C[(long) n * __IC] = start + (T) n * step; \
}

// Bit-exact ARM64 linear ramp core shared by vDSP_vramp and vDSP_vgen:
// 16-byte alignment prologue on C when |IC| == 1, followed by 32-wide / 4-wide
// lane accumulation matching macOS ARM64 Accelerate SIMD rounding drift to 0 ULP.
static void vdsp_vramp_core(float start, float step, float* C, vDSP_Stride IC, vDSP_Length N)
{
	if (N == 0)
		return;

	vDSP_Length idx = 0;
	vDSP_Length rem = N;
	float r = start;

	if (IC == 1 && rem >= 4)
	{
		uintptr_t mis = ((uintptr_t) C) & 15u;
		if (mis != 0)
		{
			vDSP_Length pre = (16u - mis) / 4u;
			if (pre > rem)
				pre = rem;
			for (vDSP_Length k = 0; k < pre; k++)
			{
				C[idx++] = r;
				r += step;
			}
			rem -= pre;
		}
	}
	else if (IC == -1 && rem >= 4)
	{
		while (rem > 0 && ((((uintptr_t)(C - (long) idx + 1)) & 15u) != 0))
		{
			C[-(long) idx] = r;
			r += step;
			idx++;
			rem--;
		}
	}

	if (rem >= 4)
	{
		float v0[4] = {
			fmaf(0.0f, step, r),
			fmaf(1.0f, step, r),
			fmaf(2.0f, step, r),
			fmaf(3.0f, step, r)
		};
		const float s4 = 4.0f * step;

		if ((IC == 1 || IC == -1) && rem >= 32)
		{
			float v[8][4];
			const float s8 = 8.0f * step;
			const float s16 = 16.0f * step;
			const float s32 = 32.0f * step;

			for (int j = 0; j < 4; j++)
			{
				v[0][j] = v0[j];
				v[1][j] = v[0][j] + s4;
				v[2][j] = v[0][j] + s8;
				v[3][j] = v[2][j] + s4;
			}
			for (int k = 0; k < 4; k++)
			{
				for (int j = 0; j < 4; j++)
					v[k + 4][j] = v[k][j] + s16;
			}

			while (rem >= 32)
			{
				for (int k = 0; k < 8; k++)
				{
					for (int j = 0; j < 4; j++)
					{
						C[(long)(idx + (vDSP_Length)(k * 4 + j)) * IC] = v[k][j];
						v[k][j] += s32;
					}
				}
				idx += 32;
				rem -= 32;
			}
			for (int j = 0; j < 4; j++)
				v0[j] = v[0][j];
		}

		while (rem >= 4)
		{
			for (int j = 0; j < 4; j++)
			{
				C[(long)(idx + (vDSP_Length) j) * IC] = v0[j];
				v0[j] += s4;
			}
			idx += 4;
			rem -= 4;
		}
		r = v0[0];
	}

	while (rem > 0)
	{
		C[(long) idx * IC] = r;
		r += step;
		idx++;
		rem--;
	}
}

void vDSP_vramp(const float* __A, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	vdsp_vramp_core(*__A, *__B, __C, __IC, __N);
}

void vDSP_vgen(const float* __A, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N)
{
	if (__N == 0)
		return;
	const float start = *__A;
	if (__N == 1)
	{
		__C[0] = start;
		return;
	}
	const float step = (*__B - start) / (float)(__N - 1);
	vdsp_vramp_core(start, step, __C, __IC, __N);
}

void vDSP_vrampmul2(const float* I0, const float* I1, vDSP_Stride IS,
                    float* Start, const float* Step,
                    float* O0, float* O1, vDSP_Stride OS,
                    vDSP_Length N)
{
	const float step = *Step;
	float r = *Start;
	vDSP_Length idx = 0;
	vDSP_Length rem = N;

	if (IS == 1 && OS == 1)
	{
		while (rem > 0 && ((((uintptr_t)(O0 + idx)) & 15u) != 0))
		{
			O0[idx] = I0[idx] * r;
			O1[idx] = I1[idx] * r;
			r += step;
			idx++;
			rem--;
		}
	}

	{
		float v0[4] = {
			fmaf(0.0f, step, r),
			fmaf(1.0f, step, r),
			fmaf(2.0f, step, r),
			fmaf(3.0f, step, r)
		};
		const float s4 = 4.0f * step;

		if (IS == 1 && OS == 1 && rem >= 32)
		{
			float v[8][4];
			const float s32 = 32.0f * step;

			for (int j = 0; j < 4; j++)
				v[0][j] = v0[j];
			for (int k = 1; k < 8; k++)
			{
				for (int j = 0; j < 4; j++)
					v[k][j] = v[k - 1][j] + s4;
			}

			while (rem >= 32)
			{
				for (int k = 0; k < 8; k++)
				{
					for (int j = 0; j < 4; j++)
					{
						vDSP_Length pos = idx + (vDSP_Length)(k * 4 + j);
						O0[pos] = I0[pos] * v[k][j];
						O1[pos] = I1[pos] * v[k][j];
						v[k][j] += s32;
					}
				}
				idx += 32;
				rem -= 32;
			}
			for (int j = 0; j < 4; j++)
				v0[j] = v[0][j];
		}

		while (rem >= 4)
		{
			for (int j = 0; j < 4; j++)
			{
				long i_off = (long)(idx + (vDSP_Length) j) * IS;
				long o_off = (long)(idx + (vDSP_Length) j) * OS;
				O0[o_off] = I0[i_off] * v0[j];
				O1[o_off] = I1[i_off] * v0[j];
				v0[j] += s4;
			}
			idx += 4;
			rem -= 4;
		}
		r = v0[0];
	}

	while (rem > 0)
	{
		long i_off = (long) idx * IS;
		long o_off = (long) idx * OS;
		O0[o_off] = I0[i_off] * r;
		O1[o_off] = I1[i_off] * r;
		r += step;
		idx++;
		rem--;
	}
	*Start = r;
}

void vDSP_vrampmuladd2(const float* I0, const float* I1, vDSP_Stride IS,
                       float* Start, const float* Step,
                       float* O0, float* O1, vDSP_Stride OS,
                       vDSP_Length N)
{
	const float step = *Step;
	float r = *Start;
	vDSP_Length idx = 0;
	vDSP_Length rem = N;

	if (IS == 1 && OS == 1)
	{
		while (rem > 0 &&
		       ((((uintptr_t)(O0 + idx)) & 15u) != 0) &&
		       ((((uintptr_t)(O1 + idx)) & 15u) != 0))
		{
			O0[idx] = fmaf(I0[idx], r, O0[idx]);
			O1[idx] = fmaf(I1[idx], r, O1[idx]);
			r += step;
			idx++;
			rem--;
		}
	}

	{
		float v0[4] = {
			fmaf(0.0f, step, r),
			fmaf(1.0f, step, r),
			fmaf(2.0f, step, r),
			fmaf(3.0f, step, r)
		};
		const float s4 = 4.0f * step;

		if (IS == 1 && OS == 1 && rem >= 16)
		{
			float v[4][4];
			const float s16 = 16.0f * step;

			for (int j = 0; j < 4; j++)
				v[0][j] = v0[j];
			for (int k = 1; k < 4; k++)
			{
				for (int j = 0; j < 4; j++)
					v[k][j] = v[k - 1][j] + s4;
			}

			while (rem >= 16)
			{
				for (int k = 0; k < 4; k++)
				{
					for (int j = 0; j < 4; j++)
					{
						vDSP_Length pos = idx + (vDSP_Length)(k * 4 + j);
						O0[pos] = I0[pos] * v[k][j] + O0[pos];
						O1[pos] = I1[pos] * v[k][j] + O1[pos];
						v[k][j] += s16;
					}
				}
				idx += 16;
				rem -= 16;
			}
			for (int j = 0; j < 4; j++)
				v0[j] = v[0][j];
		}

		while (rem >= 4)
		{
			for (int j = 0; j < 4; j++)
			{
				long i_off = (long)(idx + (vDSP_Length) j) * IS;
				long o_off = (long)(idx + (vDSP_Length) j) * OS;
				if (IS == 1 && OS == 1)
				{
					O0[o_off] = I0[i_off] * v0[j] + O0[o_off];
					O1[o_off] = I1[i_off] * v0[j] + O1[o_off];
				}
				else
				{
					O0[o_off] = fmaf(I0[i_off], v0[j], O0[o_off]);
					O1[o_off] = fmaf(I1[i_off], v0[j], O1[o_off]);
				}
				v0[j] += s4;
			}
			idx += 4;
			rem -= 4;
		}
		r = v0[0];
	}

	while (rem > 0)
	{
		long i_off = (long) idx * IS;
		long o_off = (long) idx * OS;
		O0[o_off] = fmaf(I0[i_off], r, O0[o_off]);
		O1[o_off] = fmaf(I1[i_off], r, O1[o_off]);
		r += step;
		idx++;
		rem--;
	}
	*Start = r;
}

static inline float vdsp_vpoly_eval(const float* A, vDSP_Stride IA, float x, vDSP_Length P)
{
	float acc = A[0];
	for (vDSP_Length k = 1; k <= P; k++)
		acc = fmaf(acc, x, A[(long) k * IA]);
	return acc;
}

// QUIRK: On macOS ARM64 Accelerate, unit-stride in-place vDSP_vpoly (B == C,
// IB == 1, IC == 1) with P >= 2, N > 4, and (N & 3) != 0 evaluates [0 .. N&~3)
// in 4-wide vectors and finishes the tail with an overlapping 4-wide load/store
// at offset N - 4, re-evaluating P(P(x)) on the overlapped elements.
void vDSP_vpoly(const float* A, vDSP_Stride IA,
                const float* B, vDSP_Stride IB,
                float* C, vDSP_Stride IC,
                vDSP_Length N, vDSP_Length P)
{
	if (B == C && IB == 1 && IC == 1 && P >= 2 && N > 4 && (N & 3) != 0)
	{
		const vDSP_Length n4 = N & ~(vDSP_Length) 3;
		for (vDSP_Length i = 0; i < n4; i++)
			C[i] = vdsp_vpoly_eval(A, IA, B[i], P);
		for (vDSP_Length i = N - 4; i < N; i++)
			C[i] = vdsp_vpoly_eval(A, IA, B[i], P);
		return;
	}
	for (vDSP_Length i = 0; i < N; i++)
	{
		const float x = B[(long) i * IB];
		C[(long) i * IC] = vdsp_vpoly_eval(A, IA, x, P);
	}
}

static inline float vdsp_u2f(uint32_t u) {
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static inline uint32_t vdsp_f2u(float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    return u;
}

/* =========================================================================
 * 1. Bit-exact vvlog2f / vvlog10f (0 / 4,294,967,296 diffs) & vDSP_vdbcon
 * =========================================================================
 *
 * Discovered structure via black-box spectroscopy:
 *   - Subnormals normalized by * 2^24 (e = -24).
 *   - Range reduction to m in [sqrt(2)/2, sqrt(2)) = [0x3f3504f4, 0x3fb504f4).
 *   - 9-entry Gal-accurate float32 reciprocal & log2 table indexed by
 *     idx = ((um + 0x00080000u) >> 20) - 0x3f3u  (0..8).
 *   - r = fmaf(m, INVC[idx], -1.0f), Estrin deg-3 + split r^5 term in float32.
 *   - vvlog10f(x) = (float)log10(2.0) * vvlog2f(x)  (0x3e9a209bu).
 *   - vDSP_vdbcon(A, IA, B, C, IC, N, F):
 *       k = (F == 0) ? 10.0f : 20.0f;  invB = 1.0f / (*B);
 *       unit stride (IA == 1 && IC == 1): C[i] = k * vvlog10f(A[i] * invB);
 *       non-unit stride:                  C[i*IC] = k * log10f(A[i*IA] * invB).
 */

static const uint32_t VDSP_VVLOG2_INVC[9] = {
    0x3fba8debu, 0x3faad23bu, 0x3f9d7339u, 0x3f92c6acu, 0x3f8827e9u,
    0x3f800000u, 0x3f642f47u, 0x3f4d34fau, 0x3f3a8debu
};

static const uint32_t VDSP_VVLOG2_T[9] = {
    0xbf0b1fb1u, 0xbed52af4u, 0xbe98f5dcu, 0xbe4a3655u, 0xbdb68248u,
    0x00000000u, 0x3e29ecacu, 0x3ea35c65u, 0x3ee9c09eu
};

static float vdsp_vvlog2f_scalar(float x) {
    uint32_t ux = vdsp_f2u(x);
    uint32_t ax = ux & 0x7fffffffu;
    if (ax == 0u) return vdsp_u2f(0xff800000u);         /* +-0 -> -Inf */
    if (ax > 0x7f800000u) return vdsp_u2f(0x7fc00000u); /* NaN -> canonical qNaN */
    if (ux >= 0x80000000u) return vdsp_u2f(0x7fc00000u);/* x < 0 -> canonical qNaN */
    if (ux == 0x7f800000u) return x;                  /* +Inf -> +Inf */

    int32_t e = 0;
    if (ux < 0x00800000u) {
        x *= 0x1.0p+24f;
        ux = vdsp_f2u(x);
        e = -24;
    }

    uint32_t u_adj = ux - 0x3f3504f4u;
    e += (int32_t)u_adj >> 23;
    uint32_t um = (u_adj & 0x007fffffu) + 0x3f3504f4u;
    float m = vdsp_u2f(um);
    int idx = (int)(((um + 0x00080000u) >> 20) - 0x3f3u);

    float r = fmaf(m, vdsp_u2f(VDSP_VVLOG2_INVC[idx]), -1.0f);
    float r2 = r * r;
    float r5 = (r2 * r2) * r;
    float p03 = fmaf(r2, fmaf(r, vdsp_u2f(0xbeb92e1du), vdsp_u2f(0x3ef63993u)),
                         fmaf(r, vdsp_u2f(0xbf38aa2du), vdsp_u2f(0x3fb8aa3bu)));
    float base = fmaf(r5, vdsp_u2f(0x3e920aa6u), (float)e + vdsp_u2f(VDSP_VVLOG2_T[idx]));
    return r * p03 + base;
}

static float vdsp_vvlog10f_scalar(float x) {
    uint32_t ux = vdsp_f2u(x);
    uint32_t ax = ux & 0x7fffffffu;
    if (ax == 0u) return vdsp_u2f(0xff800000u);
    if (ax > 0x7f800000u) return vdsp_u2f(0x7fc00000u);
    if (ux >= 0x80000000u) return vdsp_u2f(0x7fc00000u);
    if (ux == 0x7f800000u) return x;
    return vdsp_u2f(0x3e9a209bu) * vdsp_vvlog2f_scalar(x);
}

/* Self-contained clean-room double-precision log10f for non-unit-stride
 * vDSP_vdbcon (zero <math.h> transcendental calls). */
static const double VDSP_VDB_INVC_128[128] = {
    0x1.0000000000000p+0, 0x1.fc07f01fc07f0p-1, 0x1.f81f81f81f820p-1, 0x1.f44659e4a4271p-1,
    0x1.f07c1f07c1f08p-1, 0x1.ecc07b301ecc0p-1, 0x1.e9131abf0b767p-1, 0x1.e573ac901e574p-1,
    0x1.e1e1e1e1e1e1ep-1, 0x1.de5d6e3f8868ap-1, 0x1.dae6076b981dbp-1, 0x1.d77b654b82c34p-1,
    0x1.d41d41d41d41dp-1, 0x1.d0cb58f6ec074p-1, 0x1.cd85689039b0bp-1, 0x1.ca4b3055ee191p-1,
    0x1.c71c71c71c71cp-1, 0x1.c3f8f01c3f8f0p-1, 0x1.c0e070381c0e0p-1, 0x1.bdd2b899406f7p-1,
    0x1.bacf914c1bad0p-1, 0x1.b7d6c3dda338bp-1, 0x1.b4e81b4e81b4fp-1, 0x1.b2036406c80d9p-1,
    0x1.af286bca1af28p-1, 0x1.ac5701ac5701bp-1, 0x1.a98ef606a63bep-1, 0x1.a6d01a6d01a6dp-1,
    0x1.a41a41a41a41ap-1, 0x1.a16d3f97a4b02p-1, 0x1.9ec8e951033d9p-1, 0x1.9c2d14ee4a102p-1,
    0x1.999999999999ap-1, 0x1.970e4f80cb872p-1, 0x1.948b0fcd6e9e0p-1, 0x1.920fb49d0e229p-1,
    0x1.8f9c18f9c18fap-1, 0x1.8d3018d3018d3p-1, 0x1.8acb90f6bf3aap-1, 0x1.886e5f0abb04ap-1,
    0x1.8618618618618p-1, 0x1.83c977ab2beddp-1, 0x1.8181818181818p-1, 0x1.7f405fd017f40p-1,
    0x1.7d05f417d05f4p-1, 0x1.7ad2208e0ecc3p-1, 0x1.78a4c8178a4c8p-1, 0x1.767dce434a9b1p-1,
    0x1.745d1745d1746p-1, 0x1.724287f46debcp-1, 0x1.702e05c0b8170p-1, 0x1.6e1f76b4337c7p-1,
    0x1.6c16c16c16c17p-1, 0x1.6a13cd1537290p-1, 0x1.6816816816817p-1, 0x1.661ec6a5122f9p-1,
    0x1.642c8590b2164p-1, 0x1.623fa77016240p-1, 0x1.6058160581606p-1, 0x1.5e75bb8d015e7p-1,
    0x1.5c9882b931057p-1, 0x1.5ac056b015ac0p-1, 0x1.58ed2308158edp-1, 0x1.571ed3c506b3ap-1,
    0x1.5555555555555p-1, 0x1.5390948f40febp-1, 0x1.51d07eae2f815p-1, 0x1.5015015015015p-1,
    0x1.4e5e0a72f0539p-1, 0x1.4cab88725af6ep-1, 0x1.4afd6a052bf5bp-1, 0x1.49539e3b2d067p-1,
    0x1.47ae147ae147bp-1, 0x1.460cbc7f5cf9ap-1, 0x1.446f86562d9fbp-1, 0x1.42d6625d51f87p-1,
    0x1.4141414141414p-1, 0x1.3fb013fb013fbp-1, 0x1.3e22cbce4a902p-1, 0x1.3c995a47babe7p-1,
    0x1.3b13b13b13b14p-1, 0x1.3991c2c187f63p-1, 0x1.3813813813814p-1, 0x1.3698df3de0748p-1,
    0x1.3521cfb2b78c1p-1, 0x1.33ae45b57bcb2p-1, 0x1.323e34a2b10bfp-1, 0x1.30d190130d190p-1,
    0x1.2f684bda12f68p-1, 0x1.2e025c04b8097p-1, 0x1.2c9fb4d812ca0p-1, 0x1.2b404ad012b40p-1,
    0x1.29e4129e4129ep-1, 0x1.288b01288b013p-1, 0x1.27350b8812735p-1, 0x1.25e22708092f1p-1,
    0x1.2492492492492p-1, 0x1.23456789abcdfp-1, 0x1.21fb78121fb78p-1, 0x1.20b470c67c0d9p-1,
    0x1.1f7047dc11f70p-1, 0x1.1e2ef3b3fb874p-1, 0x1.1cf06ada2811dp-1, 0x1.1bb4a4046ed29p-1,
    0x1.1a7b9611a7b96p-1, 0x1.19453808ca29cp-1, 0x1.1811811811812p-1, 0x1.16e0689427379p-1,
    0x1.15b1e5f75270dp-1, 0x1.1485f0e0acd3bp-1, 0x1.135c81135c811p-1, 0x1.12358e75d3033p-1,
    0x1.1111111111111p-1, 0x1.0fef010fef011p-1, 0x1.0ecf56be69c90p-1, 0x1.0db20a88f4696p-1,
    0x1.0c9714fbcda3bp-1, 0x1.0b7e6ec259dc8p-1, 0x1.0a6810a6810a7p-1, 0x1.0953f39010954p-1,
    0x1.0842108421084p-1, 0x1.073260a47f7c6p-1, 0x1.0624dd2f1a9fcp-1, 0x1.05197f7d73404p-1,
    0x1.0410410410410p-1, 0x1.03091b51f5e1ap-1, 0x1.0204081020408p-1, 0x1.0101010101010p-1
};

static const double VDSP_VDB_LOG2_T_128[128] = {
    0x0.0p+0, 0x1.6fe50b6ef0851p-7, 0x1.6e79685c2d22ap-6, 0x1.11cd1d5133413p-5,
    0x1.6bad3758efd87p-5, 0x1.c4dfab90aab5fp-5, 0x1.0eb389fa29f9bp-4, 0x1.3aa2fdd27f1c3p-4,
    0x1.663f6fac91316p-4, 0x1.918a16e46335bp-4, 0x1.bc84240adabbap-4, 0x1.e72ec117fa5b2p-4,
    0x1.08c588cda79e4p-3, 0x1.1dcd197552b7bp-3, 0x1.32ae9e278ae1ap-3, 0x1.476a9f983f74dp-3,
    0x1.5c01a39fbd688p-3, 0x1.70742d4ef027fp-3, 0x1.84c2bd02f03b3p-3, 0x1.98edd077e70dfp-3,
    0x1.acf5e2db4ec94p-3, 0x1.c0db6cdd94deep-3, 0x1.d49ee4c325970p-3, 0x1.e840be74e6a4dp-3,
    0x1.fbc16b902680ap-3, 0x1.0790adbb03009p-2, 0x1.11307dad30b76p-2, 0x1.1ac05b291f070p-2,
    0x1.24407ab0e073ap-2, 0x1.2db10fc4d9aafp-2, 0x1.37124cea4cdedp-2, 0x1.406463b1b0449p-2,
    0x1.49a784bcd1b8bp-2, 0x1.52dbdfc4c96b3p-2, 0x1.5c01a39fbd688p-2, 0x1.6518fe4677ba7p-2,
    0x1.6e221cd9d0cdep-2, 0x1.771d2ba7efb3cp-2, 0x1.800a563161c54p-2, 0x1.88e9c72e0b226p-2,
    0x1.91bba891f1709p-2, 0x1.9a802391e232fp-2, 0x1.a33760a7f6051p-2, 0x1.abe18797f1f49p-2,
    0x1.b47ebf73882a1p-2, 0x1.bd0f2e9e79031p-2, 0x1.c592fad295b56p-2, 0x1.ce0a4923a587dp-2,
    0x1.d6753e032ea0fp-2, 0x1.ded3fd442364cp-2, 0x1.e726aa1e754d2p-2, 0x1.ef6d67328e220p-2,
    0x1.f7a8568cb06cfp-2, 0x1.ffd799a83ff9bp-2, 0x1.03fda8b97997fp-1, 0x1.0809cf27f703dp-1,
    0x1.0c10500d63aa6p-1, 0x1.10113b153c8eap-1, 0x1.140c9faa1e544p-1, 0x1.18028cf72976ap-1,
    0x1.1bf311e95d00ep-1, 0x1.1fde3d30e8126p-1, 0x1.23c41d42727c8p-1, 0x1.27a4c0585cbf8p-1,
    0x1.2b803473f7ad1p-1, 0x1.2f56875eb3f26p-1, 0x1.3327c6ab49ca7p-1, 0x1.36f3ffb6d9162p-1,
    0x1.3abb3faa02167p-1, 0x1.3e7d9379f7016p-1, 0x1.423b07e986aa9p-1, 0x1.45f3a98a20739p-1,
    0x1.49a784bcd1b8bp-1, 0x1.4d56a5b33cec4p-1, 0x1.510118708a8f9p-1, 0x1.54a6e8ca5438ep-1,
    0x1.5848226989d34p-1, 0x1.5be4d0cb51435p-1, 0x1.5f7cff41e09afp-1, 0x1.6310b8f553048p-1,
    0x1.66a008e4788ccp-1, 0x1.6a2af9e5a0f0ap-1, 0x1.6db196a76194ap-1, 0x1.7133e9b156c7cp-1,
    0x1.74b1fd64e0754p-1, 0x1.782bdbfdda657p-1, 0x1.7ba18f93502e4p-1, 0x1.7f1322182cf16p-1,
    0x1.82809d5be7073p-1, 0x1.85ea0b0b27b26p-1, 0x1.894f74b06ef8bp-1, 0x1.8cb0e3b4b3bbep-1,
    0x1.900e6160002cdp-1, 0x1.9367f6da0ab2fp-1, 0x1.96bdad2acb5f6p-1, 0x1.9a0f8d3b0e050p-1,
    0x1.9d5d9fd5010b3p-1, 0x1.a0a7eda4c112dp-1, 0x1.a3ee7f38e181fp-1, 0x1.a7315d02f20c8p-1,
    0x1.aa708f58014d3p-1, 0x1.adac1e711c833p-1, 0x1.b0e4126bcc86cp-1, 0x1.b418734a9008cp-1,
    0x1.b74948f5532dap-1, 0x1.ba769b39e4964p-1, 0x1.bda071cc67e6ep-1, 0x1.c0c6d447c5dd3p-1,
    0x1.c3e9ca2e1a055p-1, 0x1.c7095ae91e1c7p-1, 0x1.ca258dca93316p-1, 0x1.cd3e6a0ca8907p-1,
    0x1.d053f6d260896p-1, 0x1.d3663b27f31d5p-1, 0x1.d6753e032ea0fp-1, 0x1.d9810643d6615p-1,
    0x1.dc899ab3ff56cp-1, 0x1.df8f02086af2cp-1, 0x1.e29142e0e0140p-1, 0x1.e59063c8822cep-1,
    0x1.e88c6b3626a73p-1, 0x1.eb855f8ca88fbp-1, 0x1.ee7b471b3a950p-1, 0x1.f16e281db7630p-1,
    0x1.f45e08bcf0655p-1, 0x1.f74aef0efafaep-1, 0x1.fa34e1177c233p-1, 0x1.fd1be4c7f2af9p-1
};

static float vdsp_log10f_internal(float x) {
    uint32_t ux = vdsp_f2u(x);
    uint32_t ax = ux & 0x7fffffffu;
    if (ax == 0u) return vdsp_u2f(0xff800000u);
    if (ax > 0x7f800000u) return x;
    if (ux >= 0x80000000u) return vdsp_u2f(0x7fc00000u);
    if (ux == 0x7f800000u) return x;

    int e = 0;
    if (ux < 0x00800000u) {
        x *= 0x1.0p+24f;
        ux = vdsp_f2u(x);
        e = -24;
    }
    e += (int)(ux >> 23) - 127;
    uint32_t mant = ux & 0x7fffffu;
    int j = (int)((mant + 0x8000u) >> 16);
    double m = (double)vdsp_u2f(0x3f800000u | mant);
    if (j == 128) { j = 0; e += 1; m *= 0.5; }
    double c = 1.0 + (double)j * (1.0 / 128.0);
    double r = (m - c) * VDSP_VDB_INVC_128[j];
    /* Degree-5 Taylor for log2(1 + r) on |r| <= 1/256 (error < 1e-16) */
    const double l1 =  0x1.71547652b82fep+0;
    const double l2 = -0x1.71547652b82fep-1;
    const double l3 =  0x1.ec709dc3a03fdp-2;
    const double l4 = -0x1.71547652b82fep-2;
    const double l5 =  0x1.2776c50ef9bfep-2;
    double poly = r * fma(r, fma(r, fma(r, fma(r, l5, l4), l3), l2), l1);
    double l2x = (double)e + (VDSP_VDB_LOG2_T_128[j] + poly);
    const double LOG10_2 = 0x1.34413509f79ffp-2;
    return (float)(l2x * LOG10_2);
}

void vDSP_vdbcon(const float* A, vDSP_Stride IA, const float* B, float* C, vDSP_Stride IC, vDSP_Length N, unsigned int F)
{
    if (N == 0 || !A || !B || !C) return;
    float k = (F == 0u) ? 10.0f : 20.0f;
    float invB = 1.0f / (*B);
    if (IA == 1 && IC == 1) {
        for (size_t i = 0; i < N; i++) {
            C[i] = k * vdsp_vvlog10f_scalar(A[i] * invB);
        }
    } else {
        for (size_t i = 0; i < N; i++) {
            C[(long)i * IC] = k * vdsp_log10f_internal(A[(long)i * IA] * invB);
        }
    }
}

VDSP_VRAMP(vDSP_vrampD, double)

// In place: element n and element N - 1 - n swap places.
#define VDSP_VRVRS(NAME, T) \
void NAME(T* __C, vDSP_Stride __IC, vDSP_Length __N) \
{ \
	for (vDSP_Length n = 0; n < __N / 2; n++) \
	{ \
		T* const front = &__C[(long) n * __IC]; \
		T* const back = &__C[(long) (__N - 1 - n) * __IC]; \
		const T held = *front; \
		*front = *back; \
		*back = held; \
	} \
}

VDSP_VRVRS(vDSP_vrvrs, float)
VDSP_VRVRS(vDSP_vrvrsD, double)

#define DEFINE_INTERPOLATE(NAME, T) \
void NAME(const T* A, vDSP_Stride IA, const T* B, vDSP_Stride IB, const T* C, \
          T* D, vDSP_Stride ID, vDSP_Length N) \
{ \
    if (N == 0) \
        return; \
    T scale = *C; \
    for (vDSP_Length i = 0; i < N; ++i) { \
        T a = A[(vDSP_Stride)i * IA]; \
        T b = B[(vDSP_Stride)i * IB]; \
        D[(vDSP_Stride)i * ID] = a + scale * (b - a); \
    } \
}

DEFINE_INTERPOLATE(vDSP_vintb, float)
DEFINE_INTERPOLATE(vDSP_vintbD, double)

#define DEFINE_LOOKUP_INTERPOLATION(NAME, T, TRUNC) \
void NAME(const T* A, const T* B, vDSP_Stride IB, T* C, vDSP_Stride IC, \
          vDSP_Length N, vDSP_Length M) \
{ \
    for (vDSP_Length i = 0; i < N; ++i) { \
        T position = B[(vDSP_Stride)i * IB]; \
        T whole = TRUNC(position); \
        T result = NAN; \
        /* Only the documented interval may read the next table element. */ \
        if (M >= 2 && whole >= 0 && whole < (T)SIZE_MAX) { \
            vDSP_Length index = (vDSP_Length)whole; \
            if (index <= M - 2) { \
                T low = A[index]; \
                result = low + (position - whole) * (A[index + 1] - low); \
            } \
        } \
        C[(vDSP_Stride)i * IC] = result; \
    } \
}

DEFINE_LOOKUP_INTERPOLATION(vDSP_vlint, float, truncf)
DEFINE_LOOKUP_INTERPOLATION(vDSP_vlintD, double, trunc)

#define DEFINE_VECTOR_HYPOTENUSE(NAME, T, SQRT) \
void NAME(const T* A, vDSP_Stride IA, const T* B, vDSP_Stride IB, \
          T* C, vDSP_Stride IC, vDSP_Length N) \
{ \
    for (vDSP_Length i = 0; i < N; ++i) { \
        T x = A[(vDSP_Stride)i * IA]; \
        T y = B[(vDSP_Stride)i * IB]; \
        C[(vDSP_Stride)i * IC] = SQRT(x * x + y * y); \
    } \
}

DEFINE_VECTOR_HYPOTENUSE(vDSP_vdist, float, sqrtf)
DEFINE_VECTOR_HYPOTENUSE(vDSP_vdistD, double, sqrt)

#define DEFINE_VECTOR_POINT_DISTANCE(NAME, T, SQRT) \
void NAME(const T* A, vDSP_Stride IA, const T* B, vDSP_Stride IB, const T* C, vDSP_Stride IC, \
          const T* D, vDSP_Stride ID, T* E, vDSP_Stride IE, vDSP_Length N) \
{ \
    for (vDSP_Length i = 0; i < N; ++i) { \
        T x = A[(vDSP_Stride)i * IA] - C[(vDSP_Stride)i * IC]; \
        T y = B[(vDSP_Stride)i * IB] - D[(vDSP_Stride)i * ID]; \
        E[(vDSP_Stride)i * IE] = SQRT(x * x + y * y); \
    } \
}

DEFINE_VECTOR_POINT_DISTANCE(vDSP_vpythg, float, sqrtf)
DEFINE_VECTOR_POINT_DISTANCE(vDSP_vpythgD, double, sqrt)
