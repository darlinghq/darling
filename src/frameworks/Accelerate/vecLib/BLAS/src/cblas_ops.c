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

/*
 * Clean-room CBLAS implementations for cblas_sgemv, cblas_ssyrk, cblas_daxpy,
 * cblas_ddot and cblas_dgemm, exporting both standard and $NEWLAPACK symbols per the
 * public Xcode 26.3 macOS SDK vecLib cblas_new.h and Netlib CBLAS spec.
 */

#include <BLAS/BLAS.h>

#include <stddef.h>
#include <stdio.h>

#if defined(__APPLE__)
#define BLAS_NEWLAPACK_ASM(sym) __asm__("_" #sym "$NEWLAPACK")
#else
#define BLAS_NEWLAPACK_ASM(sym) __asm__(#sym "$NEWLAPACK")
#endif

static void blas_report_param_error(const char* func, const char* param, int value)
{
	fprintf(stderr, "vecLib BLAS: %s invalid parameter %s (%d)\n", func, param, value);
}

static void blas_report_null_error(const char* func, const char* param)
{
	fprintf(stderr, "vecLib BLAS: %s unexpected NULL pointer for %s\n", func, param);
}

static inline int blas_max1(int n)
{
	return n > 1 ? n : 1;
}

static inline int blas_valid_order(enum CBLAS_ORDER order)
{
	return order == CblasRowMajor || order == CblasColMajor;
}

static inline int blas_valid_trans(enum CBLAS_TRANSPOSE trans)
{
	return trans == CblasNoTrans || trans == CblasTrans || trans == CblasConjTrans;
}

static inline int blas_valid_uplo(enum CBLAS_UPLO uplo)
{
	return uplo == CblasUpper || uplo == CblasLower;
}

static inline ptrdiff_t blas_vec_start(int len, int inc)
{
	if (inc > 0)
		return 0;
	return (ptrdiff_t)(len - 1) * (-(ptrdiff_t)inc);
}

static inline float blas_mat_get(enum CBLAS_ORDER order, const float* mat,
                                 int ld, int row, int col)
{
	if (order == CblasColMajor)
		return mat[(ptrdiff_t)row + (ptrdiff_t)col * ld];
	return mat[(ptrdiff_t)row * ld + (ptrdiff_t)col];
}

static inline float* blas_mat_ptr(enum CBLAS_ORDER order, float* mat,
                                  int ld, int row, int col)
{
	if (order == CblasColMajor)
		return &mat[(ptrdiff_t)row + (ptrdiff_t)col * ld];
	return &mat[(ptrdiff_t)row * ld + (ptrdiff_t)col];
}

static inline void blas_scale_elem(float* dst, float beta)
{
	if (beta == 0.0f)
		*dst = 0.0f;
	else
		*dst = (float)((double)beta * (double)(*dst));
}

static inline void blas_axpy_elem(float* dst, float alpha, double sum, float beta)
{
	double scaled = (double)alpha * sum;
	if (beta == 0.0f)
		*dst = (float)scaled;
	else if (beta == 1.0f)
		*dst = (float)(scaled + (double)(*dst));
	else
		*dst = (float)(scaled + (double)beta * (double)(*dst));
}

static void sgemv_core(enum CBLAS_ORDER Order, enum CBLAS_TRANSPOSE TransA,
                       int M, int N, float alpha, const float* A, int lda,
                       const float* X, int incX, float beta, float* Y, int incY)
{
	int expected_lda;
	int lenX;
	int lenY;
	ptrdiff_t ix0;
	ptrdiff_t iy0;

	if (!blas_valid_order(Order))
	{
		blas_report_param_error("cblas_sgemv", "Order", (int)Order);
		return;
	}
	if (!blas_valid_trans(TransA))
	{
		blas_report_param_error("cblas_sgemv", "TransA", (int)TransA);
		return;
	}
	if (M < 0)
	{
		blas_report_param_error("cblas_sgemv", "M", M);
		return;
	}
	if (N < 0)
	{
		blas_report_param_error("cblas_sgemv", "N", N);
		return;
	}
	if (incX == 0)
	{
		blas_report_param_error("cblas_sgemv", "incX", incX);
		return;
	}
	if (incY == 0)
	{
		blas_report_param_error("cblas_sgemv", "incY", incY);
		return;
	}
	expected_lda = blas_max1(Order == CblasColMajor ? M : N);
	if (lda < expected_lda)
	{
		blas_report_param_error("cblas_sgemv", "lda", lda);
		return;
	}

	if (M == 0 || N == 0 || (alpha == 0.0f && beta == 1.0f))
		return;

	lenX = (TransA == CblasNoTrans) ? N : M;
	lenY = (TransA == CblasNoTrans) ? M : N;
	ix0 = blas_vec_start(lenX, incX);
	iy0 = blas_vec_start(lenY, incY);

	if (Y == NULL)
	{
		blas_report_null_error("cblas_sgemv", "Y");
		return;
	}

	if (alpha == 0.0f)
	{
		for (int i = 0; i < lenY; i++)
			blas_scale_elem(&Y[iy0 + (ptrdiff_t)i * incY], beta);
		return;
	}

	if (A == NULL)
	{
		blas_report_null_error("cblas_sgemv", "A");
		return;
	}
	if (X == NULL)
	{
		blas_report_null_error("cblas_sgemv", "X");
		return;
	}

	for (int i = 0; i < lenY; i++)
	{
		double sum = 0.0;
		for (int j = 0; j < lenX; j++)
		{
			float a_ij = (TransA == CblasNoTrans)
				? blas_mat_get(Order, A, lda, i, j)
				: blas_mat_get(Order, A, lda, j, i);
			float x_j = X[ix0 + (ptrdiff_t)j * incX];
			sum += (double)a_ij * (double)x_j;
		}
		blas_axpy_elem(&Y[iy0 + (ptrdiff_t)i * incY], alpha, sum, beta);
	}
}

static void ssyrk_core(enum CBLAS_ORDER Order, enum CBLAS_UPLO Uplo,
                       enum CBLAS_TRANSPOSE Trans, int N, int K,
                       float alpha, const float* A, int lda,
                       float beta, float* C, int ldc)
{
	int nrowA;
	int expected_lda;
	int expected_ldc;

	if (!blas_valid_order(Order))
	{
		blas_report_param_error("cblas_ssyrk", "Order", (int)Order);
		return;
	}
	if (!blas_valid_uplo(Uplo))
	{
		blas_report_param_error("cblas_ssyrk", "Uplo", (int)Uplo);
		return;
	}
	if (!blas_valid_trans(Trans))
	{
		blas_report_param_error("cblas_ssyrk", "Trans", (int)Trans);
		return;
	}
	if (N < 0)
	{
		blas_report_param_error("cblas_ssyrk", "N", N);
		return;
	}
	if (K < 0)
	{
		blas_report_param_error("cblas_ssyrk", "K", K);
		return;
	}
	if (Order == CblasColMajor)
		nrowA = (Trans == CblasNoTrans) ? N : K;
	else
		nrowA = (Trans == CblasNoTrans) ? K : N;
	expected_lda = blas_max1(nrowA);
	if (lda < expected_lda)
	{
		blas_report_param_error("cblas_ssyrk", "lda", lda);
		return;
	}
	expected_ldc = blas_max1(N);
	if (ldc < expected_ldc)
	{
		blas_report_param_error("cblas_ssyrk", "ldc", ldc);
		return;
	}

	if (N == 0 || ((alpha == 0.0f || K == 0) && beta == 1.0f))
		return;

	if (C == NULL)
	{
		blas_report_null_error("cblas_ssyrk", "C");
		return;
	}

	if (alpha == 0.0f || K == 0)
	{
		for (int i = 0; i < N; i++)
		{
			int j_begin = (Uplo == CblasUpper) ? i : 0;
			int j_end = (Uplo == CblasUpper) ? N : (i + 1);
			for (int j = j_begin; j < j_end; j++)
				blas_scale_elem(blas_mat_ptr(Order, C, ldc, i, j), beta);
		}
		return;
	}

	if (A == NULL)
	{
		blas_report_null_error("cblas_ssyrk", "A");
		return;
	}

	for (int i = 0; i < N; i++)
	{
		int j_begin = (Uplo == CblasUpper) ? i : 0;
		int j_end = (Uplo == CblasUpper) ? N : (i + 1);
		for (int j = j_begin; j < j_end; j++)
		{
			double sum = 0.0;
			for (int p = 0; p < K; p++)
			{
				float a_ip = (Trans == CblasNoTrans)
					? blas_mat_get(Order, A, lda, i, p)
					: blas_mat_get(Order, A, lda, p, i);
				float a_jp = (Trans == CblasNoTrans)
					? blas_mat_get(Order, A, lda, j, p)
					: blas_mat_get(Order, A, lda, p, j);
				sum += (double)a_ip * (double)a_jp;
			}
			blas_axpy_elem(blas_mat_ptr(Order, C, ldc, i, j), alpha, sum, beta);
		}
	}
}

void cblas_sgemv(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA,
                 const int M, const int N, const float alpha, const float* A,
                 const int lda, const float* X, const int incX, const float beta,
                 float* Y, const int incY)
{
	sgemv_core(Order, TransA, M, N, alpha, A, lda, X, incX, beta, Y, incY);
}

void cblas_sgemv_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA,
                           const int M, const int N, const float alpha, const float* A,
                           const int lda, const float* X, const int incX, const float beta,
                           float* Y, const int incY) BLAS_NEWLAPACK_ASM(cblas_sgemv);

void cblas_sgemv_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA,
                           const int M, const int N, const float alpha, const float* A,
                           const int lda, const float* X, const int incX, const float beta,
                           float* Y, const int incY)
{
	sgemv_core(Order, TransA, M, N, alpha, A, lda, X, incX, beta, Y, incY);
}

void cblas_ssyrk(const enum CBLAS_ORDER Order, const enum CBLAS_UPLO Uplo,
                 const enum CBLAS_TRANSPOSE Trans, const int N, const int K,
                 const float alpha, const float* A, const int lda, const float beta,
                 float* C, const int ldc)
{
	ssyrk_core(Order, Uplo, Trans, N, K, alpha, A, lda, beta, C, ldc);
}

void cblas_ssyrk_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_UPLO Uplo,
                           const enum CBLAS_TRANSPOSE Trans, const int N, const int K,
                           const float alpha, const float* A, const int lda, const float beta,
                           float* C, const int ldc) BLAS_NEWLAPACK_ASM(cblas_ssyrk);

void cblas_ssyrk_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_UPLO Uplo,
                           const enum CBLAS_TRANSPOSE Trans, const int N, const int K,
                           const float alpha, const float* A, const int lda, const float beta,
                           float* C, const int ldc)
{
	ssyrk_core(Order, Uplo, Trans, N, K, alpha, A, lda, beta, C, ldc);
}

static void daxpy_core(int N, double alpha, const double* X, int incX, double* Y, int incY)
{
	if (N <= 0 || alpha == 0.0)
		return;

	const double* x = X + blas_vec_start(N, incX);
	double* y = Y + blas_vec_start(N, incY);

	for (int i = 0; i < N; ++i)
		y[(ptrdiff_t)i * incY] += alpha * x[(ptrdiff_t)i * incX];
}

static double ddot_core(int N, const double* X, int incX, const double* Y, int incY)
{
	double sum = 0.0;

	if (N <= 0)
		return 0.0;

	const double* x = X + blas_vec_start(N, incX);
	const double* y = Y + blas_vec_start(N, incY);

	for (int i = 0; i < N; ++i)
		sum += x[(ptrdiff_t)i * incX] * y[(ptrdiff_t)i * incY];
	return sum;
}

static int dgemm_check(const char* param, int value, int valid)
{
	if (!valid)
		blas_report_param_error("cblas_dgemm", param, value);
	return valid;
}

static void dgemm_core(enum CBLAS_ORDER Order, enum CBLAS_TRANSPOSE TransA, enum CBLAS_TRANSPOSE TransB,
                       int M, int N, int K, double alpha, const double* A, int lda,
                       const double* B, int ldb, double beta, double* C, int ldc)
{
	if (!dgemm_check("Order", (int)Order, blas_valid_order(Order)) ||
	    !dgemm_check("TransA", (int)TransA, blas_valid_trans(TransA)) ||
	    !dgemm_check("TransB", (int)TransB, blas_valid_trans(TransB)) ||
	    !dgemm_check("M", M, M >= 0) || !dgemm_check("N", N, N >= 0) || !dgemm_check("K", K, K >= 0))
		return;

	int row = Order == CblasRowMajor;
	int ta = TransA != CblasNoTrans;
	int tb = TransB != CblasNoTrans;

	if (!dgemm_check("lda", lda, lda >= blas_max1(ta == row ? M : K)) ||
	    !dgemm_check("ldb", ldb, ldb >= blas_max1(tb == row ? K : N)) ||
	    !dgemm_check("ldc", ldc, ldc >= blas_max1(row ? N : M)))
		return;
	if (M == 0 || N == 0)
		return;

	/* C in row order is its transpose in column order: C' = op(B)' op(A)'. */
	if (row)
	{
		const double* matrix = A;
		int value = lda;
		A = B, lda = ldb, B = matrix, ldb = value;
		value = ta, ta = tb, tb = value;
		value = M, M = N, N = value;
	}

	for (int j = 0; j < N; ++j)
	{
		double* c = C + (ptrdiff_t)j * ldc;

		if (beta == 0.0)
			for (int i = 0; i < M; ++i)
				c[i] = 0.0;
		else if (beta != 1.0)
			for (int i = 0; i < M; ++i)
				c[i] *= beta;
		if (alpha == 0.0 || K == 0)
			continue;

		const double* b = tb ? B + j : B + (ptrdiff_t)j * ldb;
		int incB = tb ? ldb : 1;

		if (ta)
			for (int i = 0; i < M; ++i)
				c[i] += alpha * ddot_core(K, A + (ptrdiff_t)i * lda, 1, b, incB);
		else
			for (int l = 0; l < K; ++l)
			{
				double factor = alpha * b[(ptrdiff_t)l * incB];
				for (int i = 0; i < M; ++i)
					c[i] += factor * A[i + (ptrdiff_t)l * lda];
			}
	}
}

void cblas_daxpy(const int N, const double alpha, const double* X, const int incX, double* Y, const int incY)
{
	daxpy_core(N, alpha, X, incX, Y, incY);
}

void cblas_daxpy_newlapack(const int N, const double alpha, const double* X, const int incX, double* Y, const int incY) BLAS_NEWLAPACK_ASM(cblas_daxpy);

void cblas_daxpy_newlapack(const int N, const double alpha, const double* X, const int incX, double* Y, const int incY)
{
	daxpy_core(N, alpha, X, incX, Y, incY);
}

double cblas_ddot(const int N, const double* X, const int incX, const double* Y, const int incY)
{
	return ddot_core(N, X, incX, Y, incY);
}

double cblas_ddot_newlapack(const int N, const double* X, const int incX, const double* Y, const int incY) BLAS_NEWLAPACK_ASM(cblas_ddot);

double cblas_ddot_newlapack(const int N, const double* X, const int incX, const double* Y, const int incY)
{
	return ddot_core(N, X, incX, Y, incY);
}

void cblas_dgemm(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA, const enum CBLAS_TRANSPOSE TransB,
                 const int M, const int N, const int K, const double alpha, const double* A, const int lda,
                 const double* B, const int ldb, const double beta, double* C, const int ldc)
{
	dgemm_core(Order, TransA, TransB, M, N, K, alpha, A, lda, B, ldb, beta, C, ldc);
}

void cblas_dgemm_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA, const enum CBLAS_TRANSPOSE TransB,
                 const int M, const int N, const int K, const double alpha, const double* A, const int lda,
                 const double* B, const int ldb, const double beta, double* C, const int ldc) BLAS_NEWLAPACK_ASM(cblas_dgemm);

void cblas_dgemm_newlapack(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA, const enum CBLAS_TRANSPOSE TransB,
                 const int M, const int N, const int K, const double alpha, const double* A, const int lda,
                 const double* B, const int ldb, const double beta, double* C, const int ldc)
{
	dgemm_core(Order, TransA, TransB, M, N, K, alpha, A, lda, B, ldb, beta, C, ldc);
}
