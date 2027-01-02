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

/*
 * Clean-room bit-exact single- and double-precision 1-D correlation and
 * convolution (vDSP_conv, vDSP_convD) matching macOS ARM64 Accelerate (0 ULP).
 */

#pragma STDC FP_CONTRACT OFF

#include <vDSP/vDSP.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

static inline float conv_tap(const float *F, vDSP_Stride IF, size_t k) {
    return F[(vDSP_Stride)k * IF];
}

static void conv_block16(const float *A, const float *F, vDSP_Stride IF,
                         float *C, size_t P) {
    float out[16];
    for (int lane = 0; lane < 16; lane++) {
        int is_mid = (lane >= 4 && lane < 8);
        const float *a = A + lane;
        float s0, s1, s2;
        size_t k = 0;

        if (P >= 8) {
            if (!is_mid) {
                s0 = a[0] * conv_tap(F, IF, 0);
                s1 = a[1] * conv_tap(F, IF, 1);
                s2 = a[2] * conv_tap(F, IF, 2);
                s0 = fmaf(a[3], conv_tap(F, IF, 3), s0);
                s1 = fmaf(a[4], conv_tap(F, IF, 4), s1);
                s2 = fmaf(a[5], conv_tap(F, IF, 5), s2);
                s0 = fmaf(a[6], conv_tap(F, IF, 6), s0);
                s1 = fmaf(a[7], conv_tap(F, IF, 7), s1);
            } else {
                s0 = a[0] * conv_tap(F, IF, 0);
                s1 = a[1] * conv_tap(F, IF, 1);
                s2 = a[2] * conv_tap(F, IF, 2);
                s0 = fmaf(a[4], conv_tap(F, IF, 4), s0);
                s1 = fmaf(a[5], conv_tap(F, IF, 5), s1);
                s2 = fmaf(a[6], conv_tap(F, IF, 6), s2);
                s0 = fmaf(a[7], conv_tap(F, IF, 7), s0);
                s1 = fmaf(a[3], conv_tap(F, IF, 3), s1);
            }
            k = 8;
            while (k + 8 <= P) {
                if (!is_mid) {
                    s2 = fmaf(a[k + 0], conv_tap(F, IF, k + 0), s2);
                    s0 = fmaf(a[k + 1], conv_tap(F, IF, k + 1), s0);
                    s1 = fmaf(a[k + 2], conv_tap(F, IF, k + 2), s1);
                    s2 = fmaf(a[k + 3], conv_tap(F, IF, k + 3), s2);
                    s0 = fmaf(a[k + 4], conv_tap(F, IF, k + 4), s0);
                    s1 = fmaf(a[k + 5], conv_tap(F, IF, k + 5), s1);
                    s2 = fmaf(a[k + 6], conv_tap(F, IF, k + 6), s2);
                    s0 = fmaf(a[k + 7], conv_tap(F, IF, k + 7), s0);
                } else {
                    s2 = fmaf(a[k + 0], conv_tap(F, IF, k + 0), s2);
                    s0 = fmaf(a[k + 1], conv_tap(F, IF, k + 1), s0);
                    s1 = fmaf(a[k + 2], conv_tap(F, IF, k + 2), s1);
                    s2 = fmaf(a[k + 4], conv_tap(F, IF, k + 4), s2);
                    s0 = fmaf(a[k + 5], conv_tap(F, IF, k + 5), s0);
                    s1 = fmaf(a[k + 6], conv_tap(F, IF, k + 6), s1);
                    s2 = fmaf(a[k + 7], conv_tap(F, IF, k + 7), s2);
                    s0 = fmaf(a[k + 3], conv_tap(F, IF, k + 3), s0);
                }
                k += 8;
            }
            if (k + 4 <= P) {
                s1 = fmaf(a[k + 0], conv_tap(F, IF, k + 0), s1);
                s2 = fmaf(a[k + 1], conv_tap(F, IF, k + 1), s2);
                s1 = fmaf(a[k + 2], conv_tap(F, IF, k + 2), s1);
                s0 = fmaf(a[k + 3], conv_tap(F, IF, k + 3), s0);
                k += 4;
            }
        } else {
            /* 4 <= P < 8: mul-initialize all 3 accumulators */
            s1 = a[0] * conv_tap(F, IF, 0);
            s2 = a[1] * conv_tap(F, IF, 1);
            s1 = fmaf(a[2], conv_tap(F, IF, 2), s1);
            s0 = a[3] * conv_tap(F, IF, 3);
            k = 4;
        }

        while (k < P) {
            s0 = fmaf(a[k], conv_tap(F, IF, k), s0);
            k++;
        }
        out[lane] = (s1 + s2) + s0;
    }
    for (int lane = 0; lane < 16; lane++) {
        C[lane] = out[lane];
    }
}

static void conv_block4(const float *A, const float *F, vDSP_Stride IF,
                        float *C, size_t P) {
    float out[4];
    for (int lane = 0; lane < 4; lane++) {
        const float *a = A + lane;
        float v[4];
        size_t k = 0;

        if (P >= 8) {
            float acc0[4], acc1[4];
            for (int j = 0; j < 4; j++) {
                acc0[j] = a[j]     * conv_tap(F, IF, (size_t)j);
                acc1[j] = a[4 + j] * conv_tap(F, IF, (size_t)(4 + j));
            }
            k = 8;
            for (; k + 8 <= P; k += 8) {
                for (int j = 0; j < 4; j++) {
                    acc0[j] = fmaf(a[k +     j], conv_tap(F, IF, k +     (size_t)j), acc0[j]);
                    acc1[j] = fmaf(a[k + 4 + j], conv_tap(F, IF, k + 4 + (size_t)j), acc1[j]);
                }
            }
            for (int j = 0; j < 4; j++) {
                v[j] = acc0[j] + acc1[j];
            }
            if (k + 4 <= P) {
                for (int j = 0; j < 4; j++) {
                    v[j] = fmaf(a[k + j], conv_tap(F, IF, k + (size_t)j), v[j]);
                }
                k += 4;
            }
        } else {
            for (int j = 0; j < 4; j++) {
                v[j] = a[j] * conv_tap(F, IF, (size_t)j);
            }
            k = 4;
        }

        while (k < P) {
            v[0] = fmaf(a[k], conv_tap(F, IF, k), v[0]);
            k++;
        }
        out[lane] = (v[0] + v[1]) + (v[2] + v[3]);
    }
    for (int lane = 0; lane < 4; lane++) {
        C[lane] = out[lane];
    }
}

static float conv_block1(const float *a, const float *F, vDSP_Stride IF, size_t P) {
    float s = 0.0f;
    size_t k = 0;
    if (P >= 8) {
        float acc0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float acc1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (; k + 8 <= P; k += 8) {
            for (int j = 0; j < 4; j++) {
                acc0[j] = fmaf(a[k +     j], conv_tap(F, IF, k +     (size_t)j), acc0[j]);
                acc1[j] = fmaf(a[k + 4 + j], conv_tap(F, IF, k + 4 + (size_t)j), acc1[j]);
            }
        }
        float v[4];
        for (int j = 0; j < 4; j++) {
            v[j] = acc0[j] + acc1[j];
        }
        s = (v[0] + v[1]) + (v[2] + v[3]);
    }
    while (k < P) {
        s = fmaf(a[k], conv_tap(F, IF, k), s);
        k++;
    }
    return s;
}

void vDSP_conv(const float* A, vDSP_Stride IA, const float* F, vDSP_Stride IF, float* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length P) {
    if (N == 0) {
        return;
    }
    if (P == 0) {
        for (size_t n = 0; n < N; n++) {
            C[(vDSP_Stride)n * IC] = 0.0f;
        }
        return;
    }

    if (IA == 1 && (IF == 1 || IF == -1) && IC == 1) {
        if (P < 4) {
            for (size_t n = 0; n < N; n++) {
                float s = A[n] * conv_tap(F, IF, 0);
                for (size_t k = 1; k < P; k++) {
                    s = fmaf(A[n + k], conv_tap(F, IF, k), s);
                }
                C[n] = s;
            }
            return;
        }

        size_t n = 0;
        for (; n + 16 <= N; n += 16) {
            conv_block16(A + n, F, IF, C + n, P);
        }
        for (; n + 4 <= N; n += 4) {
            conv_block4(A + n, F, IF, C + n, P);
        }
        for (; n < N; n++) {
            C[n] = conv_block1(A + n, F, IF, P);
        }
        return;
    }

    for (size_t n = 0; n < N; n++) {
        vDSP_dotpr(A + (vDSP_Stride)n * IA, IA, F, IF, &C[(vDSP_Stride)n * IC], P);
    }
}

static inline double convD_tap(const double *F, vDSP_Stride IF, size_t k) {
    return F[(vDSP_Stride)k * IF];
}

static void convD_block8(const double *A, const double *F, vDSP_Stride IF,
                         double *C, size_t P) {
    double out[8];
    for (int lane = 0; lane < 8; lane++) {
        const double *a = A + lane;
        double v[4];
        for (int j = 0; j < 4; j++) {
            v[j] = a[j] * convD_tap(F, IF, (size_t)j);
        }
        size_t k = 4;
        for (; k + 4 <= P; k += 4) {
            for (int j = 0; j < 4; j++) {
                v[j] = fma(a[k + (size_t)j], convD_tap(F, IF, k + (size_t)j), v[j]);
            }
        }
        double s = (v[0] + v[1]) + (v[2] + v[3]);
        for (; k < P; k++) {
            s = fma(a[k], convD_tap(F, IF, k), s);
        }
        out[lane] = s;
    }
    for (int lane = 0; lane < 8; lane++) {
        C[lane] = out[lane];
    }
}

static void convD_block2(const double *A, const double *F, vDSP_Stride IF,
                         double *C, size_t P) {
    double out[2];
    for (int lane = 0; lane < 2; lane++) {
        const double *a = A + lane;
        double v[4];
        size_t k = 0;

        if (P >= 8) {
            double acc0[4], acc1[4];
            for (int j = 0; j < 4; j++) {
                acc0[j] = a[j]     * convD_tap(F, IF, (size_t)j);
                acc1[j] = a[4 + j] * convD_tap(F, IF, (size_t)(4 + j));
            }
            k = 8;
            for (; k + 8 <= P; k += 8) {
                for (int j = 0; j < 4; j++) {
                    acc0[j] = fma(a[k +     (size_t)j], convD_tap(F, IF, k +     (size_t)j), acc0[j]);
                    acc1[j] = fma(a[k + 4 + (size_t)j], convD_tap(F, IF, k + 4 + (size_t)j), acc1[j]);
                }
            }
            for (int j = 0; j < 4; j++) {
                v[j] = acc0[j] + acc1[j];
            }
            if (k + 4 <= P) {
                for (int j = 0; j < 4; j++) {
                    v[j] = fma(a[k + (size_t)j], convD_tap(F, IF, k + (size_t)j), v[j]);
                }
                k += 4;
            }
        } else {
            for (int j = 0; j < 4; j++) {
                v[j] = a[j] * convD_tap(F, IF, (size_t)j);
            }
            k = 4;
        }

        while (k < P) {
            v[0] = fma(a[k], convD_tap(F, IF, k), v[0]);
            k++;
        }
        out[lane] = (v[0] + v[1]) + (v[2] + v[3]);
    }
    C[0] = out[0];
    C[1] = out[1];
}

static double convD_block1(const double *a, const double *F, vDSP_Stride IF, size_t P) {
    double v[4] = { 0.0, 0.0, 0.0, 0.0 };
    size_t k = 0;
    for (; k + 4 <= P; k += 4) {
        for (int j = 0; j < 4; j++) {
            v[j] = fma(a[k + (size_t)j], convD_tap(F, IF, k + (size_t)j), v[j]);
        }
    }
    double s = (v[0] + v[2]) + (v[1] + v[3]);
    for (; k < P; k++) {
        s = fma(a[k], convD_tap(F, IF, k), s);
    }
    return s;
}

void vDSP_convD(const double* A, vDSP_Stride IA, const double* F, vDSP_Stride IF, double* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length P) {
    if (N == 0) {
        return;
    }
    if (P == 0) {
        for (size_t n = 0; n < N; n++) {
            C[(vDSP_Stride)n * IC] = 0.0;
        }
        return;
    }
    if (P == 1) {
        const double f0 = F[0];
        for (size_t n = 0; n < N; n++) {
            C[(vDSP_Stride)n * IC] = A[(vDSP_Stride)n * IA] * f0;
        }
        return;
    }
    if (P == 2) {
        for (size_t n = 0; n < N; n++) {
            const double *a = A + (vDSP_Stride)n * IA;
            C[(vDSP_Stride)n * IC] = fma(a[0], F[0], a[IA] * F[IF]);
        }
        return;
    }

    if (IA == 1 && (IF == 1 || IF == -1) && IC == 1) {
        if (P == 3) {
            const double f0 = convD_tap(F, IF, 0);
            const double f1 = convD_tap(F, IF, 1);
            const double f2 = convD_tap(F, IF, 2);
            for (size_t n = 0; n < N; n++) {
                double s = 0.0;
                s = fma(A[n + 0], f0, s);
                s = fma(A[n + 1], f1, s);
                s = fma(A[n + 2], f2, s);
                C[n] = s;
            }
            return;
        }

        size_t n = 0;
        for (; n + 8 <= N; n += 8) {
            convD_block8(A + n, F, IF, C + n, P);
        }
        for (; n + 2 <= N; n += 2) {
            convD_block2(A + n, F, IF, C + n, P);
        }
        if (n < N) {
            C[n] = convD_block1(A + n, F, IF, P);
        }
        return;
    }

    for (size_t n = 0; n < N; n++) {
        vDSP_dotprD(A + (vDSP_Stride)n * IA, IA, F, IF, &C[(vDSP_Stride)n * IC], P);
    }
}

// Levinson recursion for a symmetric Toeplitz system. The predictor and
// solution are updated together, using the caller's two output vectors.
#define WIENER(T, S) \
void vDSP_wiener##S(vDSP_Length n, const T *autocorrelation, const T *crossCorrelation, \
                    T *out, T *auxiliary, int mode, int *status) \
{ \
	(void)mode; \
	if (n == 0) \
	{ \
		*status = -1; \
		return; \
	} \
	T residual = autocorrelation[0]; \
	auxiliary[0] = 1; \
	out[0] = crossCorrelation[0] / residual; \
	for (vDSP_Length k = 1; k < n; ++k) \
	{ \
		T reflection = -autocorrelation[k]; \
		T target = crossCorrelation[k]; \
		for (vDSP_Length j = 0; j < k; ++j) \
		{ \
			target -= out[j] * autocorrelation[k - j]; \
			if (j != 0) \
				reflection -= auxiliary[j] * autocorrelation[k - j]; \
		} \
		reflection /= residual; \
		for (vDSP_Length j = 1; j <= k / 2; ++j) \
		{ \
			const vDSP_Length mirror = k - j; \
			const T left = auxiliary[j], right = auxiliary[mirror]; \
			auxiliary[j] = left + reflection * right; \
			auxiliary[mirror] = right + reflection * left; \
		} \
		auxiliary[k] = reflection; \
		residual *= 1 - reflection * reflection; \
		out[k] = target / residual; \
		for (vDSP_Length j = 0; j < k; ++j) \
			out[j] += out[k] * auxiliary[k - j]; \
	} \
	*status = 0; \
}

WIENER(float, )
WIENER(double, D)
