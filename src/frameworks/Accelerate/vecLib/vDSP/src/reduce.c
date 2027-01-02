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

// Element n of a strided vector is read at index n * stride.
// GUESS: a negative stride walks the vector backwards by the same formula; the pages define the stride only
// as the distance between elements.
// GUESS: the sums run front to back in the precision of the data (single precision for the float variants,
// as vDSP_svesq does). The pages do not give an accumulation order or precision, so results can differ from
// the original in the last bits.

// C[0] = sum(A[n])
#define VDSP_SVE(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
		sum += __A[(long) n * __IA]; \
	*__C = sum; \
}

// C[0] = sum(|A[n]|)
#define VDSP_SVEMG(NAME, T, ABS) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
		sum += ABS(__A[(long) n * __IA]); \
	*__C = sum; \
}

// C[0] = sum(A[n] * |A[n]|), the sum of signed squares.
#define VDSP_SVS(NAME, T, ABS) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA]; \
		sum += a * ABS(a); \
	} \
	*__C = sum; \
}

// The pages describe the mean, the mean of squares and the root mean square in words and say nothing
// about N equal to zero. These divide the sum by N, so an empty vector gives NaN (GUESS).
#define VDSP_MEANV(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
		sum += __A[(long) n * __IA]; \
	*__C = sum / (T) __N; \
}

#define VDSP_MEASQV(NAME, T) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
		sum += __A[(long) n * __IA] * __A[(long) n * __IA]; \
	*__C = sum / (T) __N; \
}

#define VDSP_RMSQV(NAME, T, SQRT) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
		sum += __A[(long) n * __IA] * __A[(long) n * __IA]; \
	*__C = SQRT(sum / (T) __N); \
}

// The mean of signed squares, sum(A[n] * |A[n]|) / N. The vDSP_mvessq abstract and output-parameter text call
// the result the mean of "signed squares", and the vDSP_svs page defines the signed square sum as
// C[0] = sum(A[n] * |A[n]|) (see VDSP_SVS above); that is the meaning used. The mvessq page's example prints 0
// for -8, -4, -2, 0, 2, 4, 8, which rules out a mean of plain squares (24); macOS 26.7.3 and 10.14.4 return
// the signed mean for non-symmetric vectors, strided input and negative strides (see the test).
//
// QUIRK: N equal to zero gives NaN (0 / 0), not the -infinity that the vDSP_mvessqD page states for it. Observed
// on macOS 26.7.3 and 10.14.4 (x86_64 and i386), single and double precision (tier 2, black-box probe
// mac-probes/cristim/batch7a/mvessq.c). It needs no code: the plain division gives it.
// Test: vDSPTest.c, "mvessq empty is NaN (quirk)".
#define VDSP_MVESSQ(NAME, T, ABS) \
void NAME(const T* __A, vDSP_Stride __IA, T* __C, vDSP_Length __N) \
{ \
	T sum = 0; \
	for (vDSP_Length n = 0; n < __N; n++) \
	{ \
		const T a = __A[(long) n * __IA]; \
		sum += a * ABS(a); \
	} \
	*__C = sum / (T) __N; \
}

VDSP_SVE(vDSP_sveD, double)
VDSP_SVEMG(vDSP_svemg, float, fabsf)
VDSP_SVEMG(vDSP_svemgD, double, fabs)
VDSP_SVS(vDSP_svs, float, fabsf)
VDSP_SVS(vDSP_svsD, double, fabs)
VDSP_MVESSQ(vDSP_mvessq, float, fabsf)
VDSP_MVESSQ(vDSP_mvessqD, double, fabs)
VDSP_MEANV(vDSP_meanv, float)
VDSP_MEANV(vDSP_meanvD, double)
VDSP_MEASQV(vDSP_measqv, float)
VDSP_MEASQV(vDSP_measqvD, double)
VDSP_RMSQV(vDSP_rmsqv, float, sqrtf)
VDSP_RMSQV(vDSP_rmsqvD, double, sqrt)

/* Bit-exact macOS ARM64 reductions & dot products (0 ULP) */

void vDSP_sve(const float *A, vDSP_Stride IA,
                 float *C, vDSP_Length N) {
    if (N == 0) {
        *C = 0.0f;
        return;
    }

    if (IA == -1) {
        A = A - (long)(N - 1);
        IA = 1;
    }

    if (IA != 1) {
        float v[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        vDSP_Length i = 0;
        while (i + 4 <= N) {
            v[0] += A[(vDSP_Stride)(i + 0) * IA];
            v[1] += A[(vDSP_Stride)(i + 1) * IA];
            v[2] += A[(vDSP_Stride)(i + 2) * IA];
            v[3] += A[(vDSP_Stride)(i + 3) * IA];
            i += 4;
        }
        float s = (v[0] + v[1]) + (v[2] + v[3]);
        while (i < N) {
            s += A[(vDSP_Stride)i * IA];
            i++;
        }
        *C = s;
        return;
    }

    float v0[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    vDSP_Length i = 0;

    if (N >= 32) {
        float a[16];
        for (int k = 0; k < 16; k++) {
            a[k] = A[k] + A[16 + k];
        }
        i = 32;

        if (N >= 96) {
            float b[16] = {
                0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f
            };
            if (N >= 128) {
                for (int k = 0; k < 16; k++) {
                    a[k] += A[i + k];
                    b[k] += A[i + 16 + k];
                }
                i += 32;
                while (N - i >= 64) {
                    for (int k = 0; k < 16; k++) {
                        a[k] += A[i + k];
                        b[k] += A[i + 16 + k];
                    }
                    i += 32;
                }
            }
            for (int k = 0; k < 16; k++) {
                a[k] += b[k];
            }
        }

        while (N - i >= 32) {
            for (int k = 0; k < 16; k++) {
                a[k] += A[i + k];
            }
            for (int k = 0; k < 16; k++) {
                a[k] += A[i + 16 + k];
            }
            i += 32;
        }

        float v1[4];
        for (int j = 0; j < 4; j++) {
            v0[j] = a[j] + a[8 + j];
            v1[j] = a[4 + j] + a[12 + j];
        }
        for (int j = 0; j < 4; j++) {
            v0[j] += v1[j];
        }
    } else if (N >= 16) {
        float v1[4];
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j] + A[8 + j];
            v1[j] = A[4 + j] + A[12 + j];
        }
        for (int j = 0; j < 4; j++) {
            v0[j] += v1[j];
        }
        i = 16;
    } else if (N >= 8) {
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j] + A[4 + j];
        }
        i = 8;
    } else if (N >= 4) {
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j];
        }
        i = 4;
    }

    while (N - i >= 4) {
        for (int j = 0; j < 4; j++) {
            v0[j] += A[i + j];
        }
        i += 4;
    }
    if (N - i >= 2) {
        v0[0] += A[i];
        v0[1] += A[i + 1];
        v0[2] += 0.0f;
        v0[3] += 0.0f;
        i += 2;
    }
    if (i < N) {
        v0[0] += A[i];
        v0[1] += 0.0f;
        v0[2] += 0.0f;
        v0[3] += 0.0f;
    }

    *C = (v0[0] + v0[1]) + (v0[2] + v0[3]);
}


void vDSP_svesq(const float* A, vDSP_Stride IA, float* C, vDSP_Length N) {
    if (N == 0) {
        *C = 0.0f;
        return;
    }

    if (IA == -1) {
        A = A - (long)(N - 1);
        IA = 1;
    }

    if (IA != 1) {
        float v[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        size_t i = 0;
        while (i + 4 <= N) {
            const float a0 = A[(long)(i + 0) * IA];
            const float a1 = A[(long)(i + 1) * IA];
            const float a2 = A[(long)(i + 2) * IA];
            const float a3 = A[(long)(i + 3) * IA];
            v[0] = fmaf(a0, a0, v[0]);
            v[1] = fmaf(a1, a1, v[1]);
            v[2] = fmaf(a2, a2, v[2]);
            v[3] = fmaf(a3, a3, v[3]);
            i += 4;
        }
        float s = (v[0] + v[1]) + (v[2] + v[3]);
        while (i < N) {
            const float a = A[(long)i * IA];
            s = fmaf(a, a, s);
            i++;
        }
        *C = s;
        return;
    }

    float v0[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    size_t i = 0;

    if (N >= 32) {
        float a[16];
        for (int k = 0; k < 16; k++) {
            a[k] = A[k] * A[k];
        }
        if (N >= 64) {
            float b[16];
            for (int k = 0; k < 16; k++) {
                b[k] = A[16 + k] * A[16 + k];
            }
            i = 32;
            while (N - i >= 64) {
                for (int k = 0; k < 16; k++) {
                    const float x = A[i + (size_t)k];
                    const float y = A[i + 16 + (size_t)k];
                    a[k] = fmaf(x, x, a[k]);
                    b[k] = fmaf(y, y, b[k]);
                }
                i += 32;
            }
            for (int k = 0; k < 16; k++) {
                const float x = A[i + (size_t)k];
                a[k] = fmaf(x, x, a[k]);
            }
            for (int k = 0; k < 16; k++) {
                a[k] += b[k];
            }
            for (int k = 0; k < 16; k++) {
                const float y = A[i + 16 + (size_t)k];
                a[k] = fmaf(y, y, a[k]);
            }
            i += 32;
        } else {
            for (int k = 0; k < 16; k++) {
                const float y = A[16 + k];
                a[k] = fmaf(y, y, a[k]);
            }
            i = 32;
        }

        float v1[4];
        for (int j = 0; j < 4; j++) {
            v0[j] = a[j] + a[8 + j];
            v1[j] = a[4 + j] + a[12 + j];
        }
        for (int j = 0; j < 4; j++) {
            v0[j] += v1[j];
        }
    } else if (N >= 16) {
        float v1[4];
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j] * A[j] + A[8 + j] * A[8 + j];
            v1[j] = A[4 + j] * A[4 + j] + A[12 + j] * A[12 + j];
        }
        for (int j = 0; j < 4; j++) {
            v0[j] += v1[j];
        }
        i = 16;
    } else if (N >= 8) {
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j] * A[j] + A[4 + j] * A[4 + j];
        }
        i = 8;
    } else if (N >= 4) {
        for (int j = 0; j < 4; j++) {
            v0[j] = A[j] * A[j];
        }
        i = 4;
    }

    while (N - i >= 4) {
        for (int j = 0; j < 4; j++) {
            const float x = A[i + (size_t)j];
            v0[j] = fmaf(x, x, v0[j]);
        }
        i += 4;
    }
    if (N - i >= 2) {
        v0[0] = fmaf(A[i],     A[i],     v0[0]);
        v0[1] = fmaf(A[i + 1], A[i + 1], v0[1]);
        i += 2;
    }
    if (i < N) {
        v0[0] = fmaf(A[i], A[i], v0[0]);
    }

    *C = (v0[0] + v0[1]) + (v0[2] + v0[3]);
}


static float dotpr_unit_pos(const float *A, const float *B, size_t N) {
    if (N == 0) {
        return 0.0f;
    }
    if (N < 4) {
        float s = 0.0f;
        for (size_t i = 0; i < N; i++) {
            s = fmaf(A[i], B[i], s);
        }
        return s;
    }

    size_t i = 0;
    float v[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    if (N >= 8) {
        float acc0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float acc1[4] = {0.0f, 0.0f, 0.0f, 0.0f};

        if (N >= 32) {
            float v0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v2[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v3[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v5[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v6[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float v7[4] = {0.0f, 0.0f, 0.0f, 0.0f};

            for (; i + 32 <= N; i += 32) {
                for (int k = 0; k < 4; k++) {
                    v0[k] = fmaf(A[i +  0 + k], B[i +  0 + k], v0[k]);
                    v1[k] = fmaf(A[i +  4 + k], B[i +  4 + k], v1[k]);
                    v2[k] = fmaf(A[i +  8 + k], B[i +  8 + k], v2[k]);
                    v3[k] = fmaf(A[i + 12 + k], B[i + 12 + k], v3[k]);
                    v4[k] = fmaf(A[i + 16 + k], B[i + 16 + k], v4[k]);
                    v5[k] = fmaf(A[i + 20 + k], B[i + 20 + k], v5[k]);
                    v6[k] = fmaf(A[i + 24 + k], B[i + 24 + k], v6[k]);
                    v7[k] = fmaf(A[i + 28 + k], B[i + 28 + k], v7[k]);
                }
            }
            for (int k = 0; k < 4; k++) {
                float t01 = v0[k] + v1[k];
                float t23 = v2[k] + v3[k];
                float t45 = v4[k] + v5[k];
                float t67 = v6[k] + v7[k];
                acc0[k] = t23 + t45;
                acc1[k] = t01 + t67;
            }
        }

        for (; i + 8 <= N; i += 8) {
            for (int k = 0; k < 4; k++) {
                acc0[k] = fmaf(A[i +     k], B[i +     k], acc0[k]);
                acc1[k] = fmaf(A[i + 4 + k], B[i + 4 + k], acc1[k]);
            }
        }
        for (int k = 0; k < 4; k++) {
            v[k] = acc0[k] + acc1[k];
        }
        if (i + 4 <= N) {
            for (int k = 0; k < 4; k++) {
                v[k] = fmaf(A[i + k], B[i + k], v[k]);
            }
            i += 4;
        }
    } else {
        for (int k = 0; k < 4; k++) {
            v[k] = fmaf(A[k], B[k], v[k]);
        }
        i = 4;
    }

    float d0 = v[0] + v[1];
    float d1 = v[2] + v[3];
    if (i + 2 <= N) {
        d0 = fmaf(A[i],     B[i],     d0);
        d1 = fmaf(A[i + 1], B[i + 1], d1);
        i += 2;
    }
    float s = d0 + d1;
    if (i < N) {
        s = fmaf(A[i], B[i], s);
    }
    return s;
}

static float dotpr_unit_opp(const float *A, vDSP_Stride IA,
                            const float *B, vDSP_Stride IB,
                            size_t N) {
    if (N == 0) {
        return 0.0f;
    }
    if (N < 4) {
        float s = 0.0f;
        for (size_t i = 0; i < N; i++) {
            s = fmaf(A[(vDSP_Stride)i * IA], B[(vDSP_Stride)i * IB], s);
        }
        return s;
    }

    size_t i = 0;
    float v[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    if (N >= 32) {
        float v0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v2[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v3[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v5[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v6[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float v7[4] = {0.0f, 0.0f, 0.0f, 0.0f};

        for (; i + 32 <= N; i += 32) {
            for (int k = 0; k < 4; k++) {
                v0[k] = fmaf(A[(vDSP_Stride)(i +  0 + k) * IA], B[(vDSP_Stride)(i +  0 + k) * IB], v0[k]);
                v1[k] = fmaf(A[(vDSP_Stride)(i +  4 + k) * IA], B[(vDSP_Stride)(i +  4 + k) * IB], v1[k]);
                v2[k] = fmaf(A[(vDSP_Stride)(i +  8 + k) * IA], B[(vDSP_Stride)(i +  8 + k) * IB], v2[k]);
                v3[k] = fmaf(A[(vDSP_Stride)(i + 12 + k) * IA], B[(vDSP_Stride)(i + 12 + k) * IB], v3[k]);
                v4[k] = fmaf(A[(vDSP_Stride)(i + 16 + k) * IA], B[(vDSP_Stride)(i + 16 + k) * IB], v4[k]);
                v5[k] = fmaf(A[(vDSP_Stride)(i + 20 + k) * IA], B[(vDSP_Stride)(i + 20 + k) * IB], v5[k]);
                v6[k] = fmaf(A[(vDSP_Stride)(i + 24 + k) * IA], B[(vDSP_Stride)(i + 24 + k) * IB], v6[k]);
                v7[k] = fmaf(A[(vDSP_Stride)(i + 28 + k) * IA], B[(vDSP_Stride)(i + 28 + k) * IB], v7[k]);
            }
        }
        for (int k = 0; k < 4; k++) {
            float t01 = v0[k] + v1[k];
            float t23 = v2[k] + v3[k];
            float t45 = v4[k] + v5[k];
            float t67 = v6[k] + v7[k];
            v[k] = (t01 + t23) + (t45 + t67);
        }
    }

    for (; i + 4 <= N; i += 4) {
        for (int k = 0; k < 4; k++) {
            v[k] = fmaf(A[(vDSP_Stride)(i + k) * IA], B[(vDSP_Stride)(i + k) * IB], v[k]);
        }
    }

    float d0 = v[0] + v[1];
    float d1 = v[2] + v[3];
    if (i + 2 <= N) {
        d0 = fmaf(A[(vDSP_Stride)i * IA],       B[(vDSP_Stride)i * IB],       d0);
        d1 = fmaf(A[(vDSP_Stride)(i + 1) * IA], B[(vDSP_Stride)(i + 1) * IB], d1);
        i += 2;
    }
    float s = d0 + d1;
    if (i < N) {
        s = fmaf(A[(vDSP_Stride)i * IA], B[(vDSP_Stride)i * IB], s);
    }
    return s;
}

void vDSP_dotpr(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, float* C, vDSP_Length N) {
    if (IA == 1 && IB == 1) {
        *C = dotpr_unit_pos(A, B, N);
        return;
    }
    if (IA == -1 && IB == -1) {
        if (N >= 4) {
            *C = dotpr_unit_pos(A - (vDSP_Stride)(N - 1), B - (vDSP_Stride)(N - 1), N);
        } else {
            float s = 0.0f;
            for (size_t i = 0; i < N; i++) {
                s = fmaf(A[-(vDSP_Stride)i], B[-(vDSP_Stride)i], s);
            }
            *C = s;
        }
        return;
    }
    if ((IA == -1 && IB == 1) || (IA == 1 && IB == -1)) {
        *C = dotpr_unit_opp(A, IA, B, IB, N);
        return;
    }

    float s = 0.0f;
    for (size_t i = 0; i < N; i++) {
        s = fmaf(A[(vDSP_Stride)i * IA], B[(vDSP_Stride)i * IB], s);
    }
    *C = s;
}


static double dotprD_unit_pos_same_align(const double *A, const double *B, size_t N) {
    if (N == 0) {
        return 0.0;
    }

    size_t i = 0;
    double acc0[2] = { 0.0, 0.0 };
    double acc1[2] = { 0.0, 0.0 };

    if (N >= 8) {
        double w0[2] = { 0.0, 0.0 };
        double w1[2] = { 0.0, 0.0 };
        double w2[2] = { 0.0, 0.0 };
        double w3[2] = { 0.0, 0.0 };

        if (N >= 16) {
            double v0[2] = { 0.0, 0.0 };
            double v1[2] = { 0.0, 0.0 };
            double v2[2] = { 0.0, 0.0 };
            double v3[2] = { 0.0, 0.0 };
            double v4[2] = { 0.0, 0.0 };
            double v5[2] = { 0.0, 0.0 };
            double v6[2] = { 0.0, 0.0 };
            double v7[2] = { 0.0, 0.0 };

            for (; i + 16 <= N; i += 16) {
                for (int k = 0; k < 2; k++) {
                    v0[k] = fma(A[i +  0 + (size_t)k], B[i +  0 + (size_t)k], v0[k]);
                    v1[k] = fma(A[i +  2 + (size_t)k], B[i +  2 + (size_t)k], v1[k]);
                    v2[k] = fma(A[i +  4 + (size_t)k], B[i +  4 + (size_t)k], v2[k]);
                    v3[k] = fma(A[i +  6 + (size_t)k], B[i +  6 + (size_t)k], v3[k]);
                    v4[k] = fma(A[i +  8 + (size_t)k], B[i +  8 + (size_t)k], v4[k]);
                    v5[k] = fma(A[i + 10 + (size_t)k], B[i + 10 + (size_t)k], v5[k]);
                    v6[k] = fma(A[i + 12 + (size_t)k], B[i + 12 + (size_t)k], v6[k]);
                    v7[k] = fma(A[i + 14 + (size_t)k], B[i + 14 + (size_t)k], v7[k]);
                }
            }
            for (int k = 0; k < 2; k++) {
                w0[k] = v0[k] + v1[k];
                w1[k] = v2[k] + v3[k];
                w2[k] = v4[k] + v5[k];
                w3[k] = v6[k] + v7[k];
            }
        }

        if (i + 8 <= N) {
            for (int k = 0; k < 2; k++) {
                w0[k] = fma(A[i + 0 + (size_t)k], B[i + 0 + (size_t)k], w0[k]);
                w1[k] = fma(A[i + 2 + (size_t)k], B[i + 2 + (size_t)k], w1[k]);
                w2[k] = fma(A[i + 4 + (size_t)k], B[i + 4 + (size_t)k], w2[k]);
                w3[k] = fma(A[i + 6 + (size_t)k], B[i + 6 + (size_t)k], w3[k]);
            }
            i += 8;
        }

        for (int k = 0; k < 2; k++) {
            acc0[k] = w0[k] + w1[k];
            acc1[k] = w2[k] + w3[k];
        }
    }

    for (; i + 2 <= N; i += 2) {
        acc0[0] = fma(A[i + 0], B[i + 0], acc0[0]);
        acc0[1] = fma(A[i + 1], B[i + 1], acc0[1]);
    }

    double s = (acc0[0] + acc1[0]) + (acc0[1] + acc1[1]);
    if (i < N) {
        s = fma(A[i], B[i], s);
    }
    return s;
}

void vDSP_dotprD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, double* C, vDSP_Length N) {
    if (N == 0) {
        *C = 0.0;
        return;
    }

    if (IA == 1 && IB == 1 && ((((uintptr_t)A ^ (uintptr_t)B) & 15u) == 0)) {
        *C = dotprD_unit_pos_same_align(A, B, N);
        return;
    }

    double v[4] = { 0.0, 0.0, 0.0, 0.0 };
    size_t i = 0;
    for (; i + 4 <= N; i += 4) {
        for (int k = 0; k < 4; k++) {
            v[k] = fma(A[(vDSP_Stride)(i + (size_t)k) * IA],
                       B[(vDSP_Stride)(i + (size_t)k) * IB],
                       v[k]);
        }
    }
    double s = (v[0] + v[2]) + (v[1] + v[3]);
    for (; i < N; i++) {
        s = fma(A[(vDSP_Stride)i * IA], B[(vDSP_Stride)i * IB], s);
    }
    *C = s;
}

#define DEFINE_DISTANCE_SQUARED(NAME, T) \
void NAME(const T* A, vDSP_Stride IA, const T* B, vDSP_Stride IB, T* C, vDSP_Length N) \
{ \
    T sum = 0; \
    for (vDSP_Length i = 0; i < N; ++i) { \
        T delta = A[(vDSP_Stride)i * IA] - B[(vDSP_Stride)i * IB]; \
        sum += delta * delta; \
    } \
    *C = sum; \
}

DEFINE_DISTANCE_SQUARED(vDSP_distancesq, float)
DEFINE_DISTANCE_SQUARED(vDSP_distancesqD, double)

#define DOTPR2(T, S) \
void vDSP_dotpr2##S(const T *a, vDSP_Stride ia, const T *b, vDSP_Stride ib, \
                     const T *weights, vDSP_Stride iw, T *outA, T *outB, vDSP_Length n) \
{ \
	T x, y; \
	vDSP_dotpr##S(a, ia, weights, iw, &x, n); \
	vDSP_dotpr##S(b, ib, weights, iw, &y, n); \
	*outA = x; \
	*outB = y; \
}

DOTPR2(float, )
DOTPR2(double, D)
