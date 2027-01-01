/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#define _GNU_SOURCE
#include <BLAS/BLAS.h>

#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(__APPLE__)
#define BLAS_TEST_NEWLAPACK_ASM(sym) __asm__("_" #sym "$NEWLAPACK")
#else
#define BLAS_TEST_NEWLAPACK_ASM(sym) __asm__(#sym "$NEWLAPACK")
#endif

extern void cblas_sgemv_newlapack(const enum CBLAS_ORDER Order,
                                  const enum CBLAS_TRANSPOSE TransA,
                                  const int M, const int N, const float alpha,
                                  const float* A, const int lda, const float* X,
                                  const int incX, const float beta, float* Y,
                                  const int incY) BLAS_TEST_NEWLAPACK_ASM(cblas_sgemv);

extern void cblas_ssyrk_newlapack(const enum CBLAS_ORDER Order,
                                  const enum CBLAS_UPLO Uplo,
                                  const enum CBLAS_TRANSPOSE Trans,
                                  const int N, const int K, const float alpha,
                                  const float* A, const int lda,
                                  const float beta, float* C,
                                  const int ldc) BLAS_TEST_NEWLAPACK_ASM(cblas_ssyrk);

typedef void (*sgemv_fn_t)(enum CBLAS_ORDER, enum CBLAS_TRANSPOSE,
                           int, int, float, const float*, int,
                           const float*, int, float, float*, int);
typedef void (*ssyrk_fn_t)(enum CBLAS_ORDER, enum CBLAS_UPLO,
                           enum CBLAS_TRANSPOSE, int, int, float,
                           const float*, int, float, float*, int);

static int g_failures = 0;

static void check_near(const char* label, int idx, float got, float want, float tol)
{
	if (isnan(got) || fabsf(got - want) > tol)
	{
		printf("FAIL %s[%d]: got %g, expected %g\n", label, idx, (double)got, (double)want);
		g_failures++;
	}
}

static void check_exact(const char* label, int idx, float got, float want)
{
	uint32_t bgot, bwant;
	memcpy(&bgot, &got, sizeof(bgot));
	memcpy(&bwant, &want, sizeof(bwant));
	if (bgot != bwant)
	{
		printf("FAIL %s[%d]: got 0x%08x (%g), expected 0x%08x (%g)\n",
		       label, idx, bgot, (double)got, bwant, (double)want);
		g_failures++;
	}
}

static void test_sgemv_impl(const char* variant, sgemv_fn_t fn)
{
	const float nanv = NAN;
	const float infv = INFINITY;
	const float sent = -999.25f;

	/* 1. RowMajor + NoTrans, non-unit lda, positive strides */
	{
		float A[10] = { 1, 2, 3, nanv, nanv, 4, 5, 6, nanv, nanv };
		float X[5] = { 10, sent, 20, sent, 30 };
		float Y[2] = { 4, -6 };
		fn(CblasRowMajor, CblasNoTrans, 2, 3, 2.0f, A, 5, X, 2, -0.5f, Y, 1);
		check_near(variant, 0, Y[0], 278.0f, 1e-5f);
		check_near(variant, 1, Y[1], 643.0f, 1e-5f);
	}

	/* 2. ColMajor + NoTrans, non-unit lda, incY=2 */
	{
		float A[12] = { 1, 4, nanv, nanv, 2, 5, nanv, nanv, 3, 6, nanv, nanv };
		float X[3] = { 10, 20, 30 };
		float Y[4] = { 4, sent, -6, sent };
		fn(CblasColMajor, CblasNoTrans, 2, 3, 1.5f, A, 4, X, 1, 1.0f, Y, 2);
		check_near(variant, 2, Y[0], 214.0f, 1e-5f);
		check_exact(variant, 3, Y[1], sent);
		check_near(variant, 4, Y[2], 474.0f, 1e-5f);
		check_exact(variant, 5, Y[3], sent);
	}

	/* 3. RowMajor + Trans/ConjTrans, negative incX and incY */
	for (int t = 0; t < 2; t++)
	{
		enum CBLAS_TRANSPOSE tr = (t == 0) ? CblasTrans : CblasConjTrans;
		float A[12] = { 1, 4, nanv, nanv, 2, 5, nanv, nanv, 3, 6, nanv, nanv };
		float X[5] = { 30, sent, 20, sent, 10 };
		float Y[2] = { -6, 4 };
		fn(CblasRowMajor, tr, 3, 2, 2.0f, A, 4, X, -2, 0.5f, Y, -1);
		check_near(variant, 6, Y[1], 282.0f, 1e-5f);
		check_near(variant, 7, Y[0], 637.0f, 1e-5f);
	}

	/* 4. ColMajor + Trans/ConjTrans, negative incX and incY */
	for (int t = 0; t < 2; t++)
	{
		enum CBLAS_TRANSPOSE tr = (t == 0) ? CblasTrans : CblasConjTrans;
		float A[10] = { 1, 2, 3, nanv, nanv, 4, 5, 6, nanv, nanv };
		float X[3] = { 30, 20, 10 };
		float Y[4] = { -6, sent, 4, sent };
		fn(CblasColMajor, tr, 3, 2, 2.0f, A, 5, X, -1, 0.5f, Y, -2);
		check_near(variant, 8, Y[2], 282.0f, 1e-5f);
		check_exact(variant, 9, Y[1], sent);
		check_near(variant, 10, Y[0], 637.0f, 1e-5f);
		check_exact(variant, 11, Y[3], sent);
	}

	/* 5. beta == 0 clears NaN/Inf without reading Y */
	{
		float A[4] = { 1, 2, 3, 4 };
		float X[2] = { 5, 6 };
		float Y[2] = { nanv, infv };
		fn(CblasRowMajor, CblasNoTrans, 2, 2, 1.0f, A, 2, X, 1, 0.0f, Y, 1);
		check_near(variant, 12, Y[0], 17.0f, 1e-5f);
		check_near(variant, 13, Y[1], 39.0f, 1e-5f);
	}

	/* 6. alpha == 0 with NULL A/X and beta=0, beta=2, beta=1 */
	{
		float Y0[2] = { nanv, infv };
		fn(CblasColMajor, CblasNoTrans, 2, 3, 0.0f, NULL, 2, NULL, 1, 0.0f, Y0, 1);
		check_exact(variant, 14, Y0[0], 0.0f);
		check_exact(variant, 15, Y0[1], 0.0f);

		float Y2[2] = { 3.0f, -5.0f };
		fn(CblasRowMajor, CblasTrans, 3, 2, 0.0f, NULL, 2, NULL, -1, 2.0f, Y2, -1);
		check_near(variant, 16, Y2[0], 6.0f, 1e-5f);
		check_near(variant, 17, Y2[1], -10.0f, 1e-5f);

		float Y1[2] = { 7.0f, 8.0f };
		fn(CblasRowMajor, CblasNoTrans, 2, 2, 0.0f, NULL, 2, NULL, 1, 1.0f, Y1, 1);
		fn(CblasRowMajor, CblasNoTrans, 2, 2, 0.0f, NULL, 2, NULL, 1, 1.0f, NULL, 1);
		check_exact(variant, 18, Y1[0], 7.0f);
		check_exact(variant, 19, Y1[1], 8.0f);
	}

	/* 7. Empty dimensions M == 0 / N == 0 */
	{
		float Y[1] = { sent };
		fn(CblasRowMajor, CblasNoTrans, 0, 3, 1.0f, NULL, 3, NULL, 1, 0.0f, NULL, 1);
		fn(CblasColMajor, CblasNoTrans, 3, 0, 1.0f, NULL, 3, NULL, 1, 2.0f, Y, 1);
		check_exact(variant, 20, Y[0], sent);
	}

	/* 8. Double-precision dot accumulation */
	{
		float A[3] = { 1e7f, 1.0f, -1e7f };
		float X[3] = { 1.0f, 1.0f, 1.0f };
		float Y[1] = { 0.0f };
		fn(CblasRowMajor, CblasNoTrans, 1, 3, 1.0f, A, 3, X, 1, 0.0f, Y, 1);
		check_near(variant, 21, Y[0], 1.0f, 1e-5f);
	}

	/* 9. Invalid parameter early return */
	{
		float Y[2] = { sent, sent };
		fn((enum CBLAS_ORDER)99, CblasNoTrans, 2, 2, 1.0f, NULL, 2, NULL, 1, 0.0f, Y, 1);
		fn(CblasRowMajor, CblasNoTrans, -1, 2, 1.0f, NULL, 2, NULL, 1, 0.0f, Y, 1);
		fn(CblasRowMajor, CblasNoTrans, 2, 2, 1.0f, NULL, 1, NULL, 1, 0.0f, Y, 1);
		fn(CblasRowMajor, CblasNoTrans, 2, 2, 1.0f, NULL, 2, NULL, 0, 0.0f, Y, 1);
		check_exact(variant, 22, Y[0], sent);
		check_exact(variant, 23, Y[1], sent);
	}
}

static void test_ssyrk_impl(const char* variant, ssyrk_fn_t fn)
{
	const float nanv = NAN;
	const float infv = INFINITY;
	const float sent = -888.5f;

	/* 1. RowMajor, Upper, NoTrans, non-unit lda/ldc, preserve lower + padding */
	{
		float A[12] = { 1, 2, nanv, nanv, 3, 4, nanv, nanv, 5, 6, nanv, nanv };
		float C[15] = {
			2, 4, 6, sent, sent,
			sent, 8, 10, sent, sent,
			sent, sent, 12, sent, sent,
		};
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 3, 2, 2.0f, A, 4, 0.5f, C, 5);
		check_near(variant, 0, C[0], 11.0f, 1e-5f);
		check_near(variant, 1, C[1], 24.0f, 1e-5f);
		check_near(variant, 2, C[2], 37.0f, 1e-5f);
		check_near(variant, 3, C[6], 54.0f, 1e-5f);
		check_near(variant, 4, C[7], 83.0f, 1e-5f);
		check_near(variant, 5, C[12], 128.0f, 1e-5f);
		check_exact(variant, 6, C[5], sent);
		check_exact(variant, 7, C[10], sent);
		check_exact(variant, 8, C[11], sent);
		check_exact(variant, 9, C[3], sent);
		check_exact(variant, 10, C[14], sent);
	}

	/* 2. RowMajor, Lower, Trans and ConjTrans */
	for (int t = 0; t < 2; t++)
	{
		enum CBLAS_TRANSPOSE tr = (t == 0) ? CblasTrans : CblasConjTrans;
		float A[8] = { 1, 3, 5, nanv, 2, 4, 6, nanv };
		float C[12] = {
			10, sent, sent, sent,
			20, 30, sent, sent,
			40, 50, 60, sent,
		};
		fn(CblasRowMajor, CblasLower, tr, 3, 2, -1.0f, A, 4, 1.0f, C, 4);
		check_near(variant, 11, C[0], 5.0f, 1e-5f);
		check_near(variant, 12, C[4], 9.0f, 1e-5f);
		check_near(variant, 13, C[5], 5.0f, 1e-5f);
		check_near(variant, 14, C[8], 23.0f, 1e-5f);
		check_near(variant, 15, C[9], 11.0f, 1e-5f);
		check_near(variant, 16, C[10], -1.0f, 1e-5f);
		check_exact(variant, 17, C[1], sent);
		check_exact(variant, 18, C[2], sent);
		check_exact(variant, 19, C[6], sent);
		check_exact(variant, 20, C[3], sent);
		check_exact(variant, 21, C[11], sent);
	}

	/* 3. ColMajor, Upper, Trans and ConjTrans */
	for (int t = 0; t < 2; t++)
	{
		enum CBLAS_TRANSPOSE tr = (t == 0) ? CblasTrans : CblasConjTrans;
		float A[12] = { 1, 2, nanv, nanv, 3, 4, nanv, nanv, 5, 6, nanv, nanv };
		float C[12] = {
			1, sent, sent, sent,
			2, 3, sent, sent,
			4, 5, 6, sent,
		};
		fn(CblasColMajor, CblasUpper, tr, 3, 2, 1.5f, A, 4, 2.0f, C, 4);
		check_near(variant, 22, C[0], 9.5f, 1e-5f);
		check_near(variant, 23, C[4], 20.5f, 1e-5f);
		check_near(variant, 24, C[5], 43.5f, 1e-5f);
		check_near(variant, 25, C[8], 33.5f, 1e-5f);
		check_near(variant, 26, C[9], 68.5f, 1e-5f);
		check_near(variant, 27, C[10], 103.5f, 1e-5f);
		check_exact(variant, 28, C[1], sent);
		check_exact(variant, 29, C[2], sent);
		check_exact(variant, 30, C[6], sent);
		check_exact(variant, 31, C[3], sent);
		check_exact(variant, 32, C[11], sent);
	}

	/* 4. ColMajor, Lower, NoTrans */
	{
		float A[8] = { 1, 3, 5, nanv, 2, 4, 6, nanv };
		float C[15] = {
			2, 4, 6, sent, sent,
			sent, 8, 10, sent, sent,
			sent, sent, 12, sent, sent,
		};
		fn(CblasColMajor, CblasLower, CblasNoTrans, 3, 2, 0.5f, A, 4, -1.0f, C, 5);
		check_near(variant, 33, C[0], 0.5f, 1e-5f);
		check_near(variant, 34, C[1], 1.5f, 1e-5f);
		check_near(variant, 35, C[2], 2.5f, 1e-5f);
		check_near(variant, 36, C[6], 4.5f, 1e-5f);
		check_near(variant, 37, C[7], 9.5f, 1e-5f);
		check_near(variant, 38, C[12], 18.5f, 1e-5f);
		check_exact(variant, 39, C[5], sent);
		check_exact(variant, 40, C[10], sent);
		check_exact(variant, 41, C[11], sent);
	}

	/* 5. beta == 0 clears NaN/Inf in target triangle and preserves opposite */
	{
		float A[4] = { 1, 2, 3, 4 };
		float C[4] = { nanv, infv, sent, nanv };
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, 2, 1.0f, A, 2, 0.0f, C, 2);
		check_near(variant, 42, C[0], 5.0f, 1e-5f);
		check_near(variant, 43, C[1], 11.0f, 1e-5f);
		check_exact(variant, 44, C[2], sent);
		check_near(variant, 45, C[3], 25.0f, 1e-5f);
	}

	/* 6. alpha == 0 and K == 0 with A == NULL */
	{
		float C0[4] = { nanv, sent, infv, nanv };
		fn(CblasRowMajor, CblasLower, CblasNoTrans, 2, 3, 0.0f, NULL, 3, 0.0f, C0, 2);
		check_exact(variant, 46, C0[0], 0.0f);
		check_exact(variant, 47, C0[1], sent);
		check_exact(variant, 48, C0[2], 0.0f);
		check_exact(variant, 49, C0[3], 0.0f);

		float Ck[4] = { 2, 3, sent, 4 };
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, 0, 5.0f, NULL, 1, 2.0f, Ck, 2);
		check_near(variant, 50, Ck[0], 4.0f, 1e-5f);
		check_near(variant, 51, Ck[1], 6.0f, 1e-5f);
		check_exact(variant, 52, Ck[2], sent);
		check_near(variant, 53, Ck[3], 8.0f, 1e-5f);

		float Cq[4] = { 9, 8, 7, 6 };
		fn(CblasColMajor, CblasUpper, CblasTrans, 2, 0, 4.0f, NULL, 1, 1.0f, Cq, 2);
		fn(CblasColMajor, CblasUpper, CblasTrans, 2, 2, 0.0f, NULL, 2, 1.0f, NULL, 2);
		fn(CblasColMajor, CblasUpper, CblasTrans, 2, 0, 4.0f, NULL, 1, 1.0f, NULL, 2);
		check_exact(variant, 54, Cq[0], 9.0f);
		check_exact(variant, 55, Cq[1], 8.0f);
		check_exact(variant, 56, Cq[2], 7.0f);
		check_exact(variant, 57, Cq[3], 6.0f);
	}

	/* 7. Empty N == 0 */
	fn(CblasRowMajor, CblasUpper, CblasNoTrans, 0, 3, 1.0f, NULL, 3, 0.0f, NULL, 1);

	/* 8. Double-precision accumulation */
	{
		float A_pair[6] = { 1e7f, 1.0f, 1e7f, 1.0f, 1.0f, -1.0f };
		float C[4] = { 0, 0, sent, 0 };
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, 3, 1.0f, A_pair, 3, 0.0f, C, 2);
		check_near(variant, 58, C[1], 1.0f, 1e-5f);
		check_exact(variant, 59, C[2], sent);
	}

	/* 9. Invalid parameter early return */
	{
		float C[4] = { sent, sent, sent, sent };
		fn(CblasRowMajor, (enum CBLAS_UPLO)99, CblasNoTrans, 2, 2, 1.0f, NULL, 2, 0.0f, C, 2);
		fn(CblasRowMajor, CblasUpper, AtlasConj, 2, 2, 1.0f, NULL, 2, 0.0f, C, 2);
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, -1, 2, 1.0f, NULL, 2, 0.0f, C, 2);
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, -1, 1.0f, NULL, 2, 0.0f, C, 2);
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, 3, 1.0f, NULL, 2, 0.0f, C, 2);
		fn(CblasRowMajor, CblasUpper, CblasNoTrans, 2, 2, 1.0f, NULL, 2, 0.0f, C, 1);
		check_exact(variant, 60, C[0], sent);
		check_exact(variant, 61, C[1], sent);
		check_exact(variant, 62, C[2], sent);
		check_exact(variant, 63, C[3], sent);
	}
}

/* Without one, a call with a wrong argument prints a message and exits */
static void ignore_wrong_argument(const char *function, const char *parameter, const int *position, const int *value)
{
}

int main(void)
{
	SetBLASParamErrorProc(ignore_wrong_argument);

	sgemv_fn_t dyn_sgemv = (sgemv_fn_t)dlsym(RTLD_DEFAULT, "cblas_sgemv$NEWLAPACK");
	ssyrk_fn_t dyn_ssyrk = (ssyrk_fn_t)dlsym(RTLD_DEFAULT, "cblas_ssyrk$NEWLAPACK");

	if (!dyn_sgemv)
	{
		printf("FAIL: dlsym(RTLD_DEFAULT, \"cblas_sgemv$NEWLAPACK\") returned NULL: %s\n", dlerror());
		g_failures++;
	}
	if (!dyn_ssyrk)
	{
		printf("FAIL: dlsym(RTLD_DEFAULT, \"cblas_ssyrk$NEWLAPACK\") returned NULL: %s\n", dlerror());
		g_failures++;
	}

	test_sgemv_impl("cblas_sgemv", cblas_sgemv);
	test_sgemv_impl("cblas_sgemv$NEWLAPACK(asm)", cblas_sgemv_newlapack);
	if (dyn_sgemv)
		test_sgemv_impl("cblas_sgemv$NEWLAPACK(dlsym)", dyn_sgemv);

	test_ssyrk_impl("cblas_ssyrk", cblas_ssyrk);
	test_ssyrk_impl("cblas_ssyrk$NEWLAPACK(asm)", cblas_ssyrk_newlapack);
	if (dyn_ssyrk)
		test_ssyrk_impl("cblas_ssyrk$NEWLAPACK(dlsym)", dyn_ssyrk);

	if (g_failures)
	{
		printf("blas_newlapack: %d failures\n", g_failures);
		return 1;
	}
	printf("blas_newlapack: OK\n");
	return 0;
}
