/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/* The functions of Accelerate's BLAS that are not in the standard ones */

#include <BLAS/BLAS.h>

#include <ctype.h>
#include <math.h>
#include <stddef.h>

#include "blas_errors.h"

/* in OpenBLAS, not exported */
void cblas_saxpby(int N, float alpha, const float *X, int incX, float beta, float *Y, int incY);
void cblas_daxpby(int N, double alpha, const double *X, int incX, double beta, double *Y, int incY);
void cblas_caxpby(int N, const void *alpha, const void *X, int incX, const void *beta, void *Y, int incY);
void cblas_zaxpby(int N, const void *alpha, const void *X, int incX, const void *beta, void *Y, int incY);

/* y = alpha * x + beta * y */
void catlas_saxpby(const int N, const float alpha, const float *X, const int incX, const float beta, float *Y, const int incY)
{
	cblas_saxpby(N, alpha, X, incX, beta, Y, incY);
}

void catlas_daxpby(const int N, const double alpha, const double *X, const int incX, const double beta, double *Y, const int incY)
{
	cblas_daxpby(N, alpha, X, incX, beta, Y, incY);
}

void catlas_caxpby(const int N, const void *alpha, const void *X, const int incX, const void *beta, void *Y, const int incY)
{
	cblas_caxpby(N, alpha, X, incX, beta, Y, incY);
}

void catlas_zaxpby(const int N, const void *alpha, const void *X, const int incX, const void *beta, void *Y, const int incY)
{
	cblas_zaxpby(N, alpha, X, incX, beta, Y, incY);
}

/*
 * x = alpha. Which end a negative stride starts at makes no difference.
 *
 * QUIRK: the functions for real types report a stride below 1 as a wrong argument, those for complex types take a
 * negative one. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
 * Test: testWrongArguments() in tests/src/accelerate_blas_interface.c
 */
#define SET(name, type, value_type, value, COUNT) \
	void name(const int N, const value_type alpha, void_or(type) *X, const int incX) \
	{ \
		const ptrdiff_t stride = incX < 0 ? -(ptrdiff_t) incX : incX; \
		type *x = X; \
		if (COUNT == 1 && incX < 1) \
		{ \
			blas_parameter_error(#name, 4); \
			return; \
		} \
		for (int i = 0; i < N; i++, x += stride * COUNT) \
		{ \
			for (int part = 0; part < COUNT; part++) \
				x[part] = value; \
		} \
	}
#define void_or(type) type
SET(catlas_sset, float, float, alpha, 1)
SET(catlas_dset, double, double, alpha, 1)
#undef void_or
#define void_or(type) void
SET(catlas_cset, float, void *, ((const float *) alpha)[part], 2)
SET(catlas_zset, double, void *, ((const double *) alpha)[part], 2)

/*
 * C = alpha * op(A) + beta * op(B), where C has M rows and N columns. A matrix whose factor is zero is not read.
 * C may be A or B when that one is not transposed.
 */
#define GEADD(name, type) \
	void name(const enum CBLAS_ORDER Order, const enum CBLAS_TRANSPOSE TransA, const enum CBLAS_TRANSPOSE TransB, \
		const int M, const int N, const type alpha, const type *A, const int lda, const type beta, const type *B, \
		const int ldb, type *C, const int ldc) \
	{ \
		const int rows = Order == CblasRowMajor; \
		const ptrdiff_t lines = rows ? M : N, length = rows ? N : M; \
		const int turnA = TransA != CblasNoTrans, turnB = TransB != CblasNoTrans; \
		const int wrong = Order != CblasRowMajor && Order != CblasColMajor ? 1 \
			: TransA < CblasNoTrans || TransA > CblasConjTrans ? 2 \
			: TransB < CblasNoTrans || TransB > CblasConjTrans ? 3 \
			: M < 0 ? 4 : N < 0 ? 5 \
			: lda < (turnA ? lines : length) || lda < 1 ? 8 \
			: ldb < (turnB ? lines : length) || ldb < 1 ? 11 \
			: ldc < length || ldc < 1 ? 13 : 0; \
		if (wrong) \
		{ \
			blas_parameter_error(#name, wrong); \
			return; \
		} \
		for (ptrdiff_t i = 0; i < lines; i++) \
		{ \
			const type *a = A + i * (turnA ? 1 : lda), *b = B + i * (turnB ? 1 : ldb); \
			const ptrdiff_t stepA = turnA ? lda : 1, stepB = turnB ? ldb : 1; \
			type *c = C + i * ldc; \
			for (ptrdiff_t j = 0; j < length; j++) \
				c[j] = (alpha == 0 ? 0 : alpha * a[j * stepA]) + (beta == 0 ? 0 : beta * b[j * stepB]); \
		} \
	}
GEADD(appleblas_sgeadd, float)
GEADD(appleblas_dgeadd, double)

/* |re| + |im| */
double dcabs1_(const double *z)
{
	return fabs(z[0]) + fabs(z[1]);
}

/* Whether two letters are the same, regardless of case */
int lsame_(const char *a, const char *b)
{
	return toupper((unsigned char) *a) == toupper((unsigned char) *b);
}
