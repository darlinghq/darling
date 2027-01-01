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
 * dgetrf, dgetri, dgtsv and dgels, after the public documentation of LAPACK
 * (https://netlib.org/lapack/explore-html/). The factors are left in the
 * arguments as described there. Nothing is blocked, so the optimal size of
 * a work array is its minimum.
 */

#include <LAPACK/LAPACK.h>
#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stddef.h>

static inline int max2(int a, int b)
{
    return a > b ? a : b;
}

static inline int min2(int a, int b)
{
    return a < b ? a : b;
}

static void swap_strided(int n, double *x, double *y, ptrdiff_t stride)
{
    for (int i = 0; i < n; ++i) {
        double t = x[i * stride];
        x[i * stride] = y[i * stride];
        y[i * stride] = t;
    }
}

void dgetrf_(const int *m, const int *n, double *a, const int *lda, int *ipiv, int *info)
{
    int rows = *m, cols = *n;
    ptrdiff_t ld = *lda;

    *info = rows < 0 ? -1 : cols < 0 ? -2 : *lda < max2(1, rows) ? -4 : 0;
    if (*info != 0)
        return;
    for (int j = 0; j < min2(rows, cols); ++j) {
        double *column = a + j * ld;
        int pivot = j;

        for (int i = j + 1; i < rows; ++i)
            if (fabs(column[i]) > fabs(column[pivot]))
                pivot = i;
        ipiv[j] = pivot + 1;
        if (column[pivot] == 0.0) {
            if (*info == 0)
                *info = j + 1;
            continue;
        }
        if (pivot != j)
            swap_strided(cols, a + j, a + pivot, ld);
        for (int i = j + 1; i < rows; ++i)
            column[i] /= column[j];
        for (int k = j + 1; k < cols; ++k) {
            double *other = a + k * ld, factor = other[j];
            if (factor != 0.0)
                for (int i = j + 1; i < rows; ++i)
                    other[i] -= factor * column[i];
        }
    }
}

void dgetri_(const int *n, double *a, const int *lda, const int *ipiv, double *work, const int *lwork, int *info)
{
    int size = *n;
    ptrdiff_t ld = *lda;

    *info = size < 0 ? -1 : *lda < max2(1, size) ? -3 : *lwork < max2(1, size) && *lwork != -1 ? -6 : 0;
    if (*info != 0)
        return;
    work[0] = max2(1, size);
    if (*lwork == -1)
        return;
    for (int j = 0; j < size; ++j)
        if (a[j + j * ld] == 0.0) {
            *info = j + 1;
            return;
        }

    /* The inverse of U, in place. */
    for (int j = 0; j < size; ++j) {
        double *column = a + j * ld;
        column[j] = 1.0 / column[j];
        for (int i = 0; i < j; ++i) {
            double sum = 0.0;
            for (int k = i; k < j; ++k)
                sum += a[i + k * ld] * column[k];
            column[i] = -sum * column[j];
        }
    }
    /* X from X L = inverse(U), then the columns in the order before pivoting. */
    for (int j = size - 2; j >= 0; --j) {
        double *column = a + j * ld;
        for (int i = j + 1; i < size; ++i) {
            work[i] = column[i];
            column[i] = 0.0;
        }
        for (int k = j + 1; k < size; ++k)
            for (int i = 0; i < size; ++i)
                column[i] -= work[k] * a[i + k * ld];
    }
    for (int j = size - 2; j >= 0; --j)
        if (ipiv[j] - 1 != j)
            swap_strided(size, a + j * ld, a + (ipiv[j] - 1) * ld, 1);
    work[0] = max2(1, size);
}

void dgtsv_(const int *n, const int *nrhs, double *dl, double *d, double *du, double *b, const int *ldb, int *info)
{
    int size = *n, columns = *nrhs;
    ptrdiff_t ld = *ldb;

    *info = size < 0 ? -1 : columns < 0 ? -2 : *ldb < max2(1, size) ? -7 : 0;
    if (*info != 0)
        return;
    for (int k = 0; k < size - 1; ++k) {
        if (dl[k] == 0.0) {
            if (d[k] == 0.0) {
                *info = k + 1;
                return;
            }
        } else if (fabs(d[k]) >= fabs(dl[k])) {
            double factor = dl[k] / d[k];
            d[k + 1] -= factor * du[k];
            for (int j = 0; j < columns; ++j)
                b[k + 1 + j * ld] -= factor * b[k + j * ld];
            dl[k] = 0.0;
        } else { /* rows k and k + 1 change places; dl[k] becomes the second superdiagonal */
            double factor = d[k] / dl[k], next = d[k + 1];
            d[k] = dl[k];
            d[k + 1] = du[k] - factor * next;
            dl[k] = 0.0;
            if (k < size - 2) {
                dl[k] = du[k + 1];
                du[k + 1] = -factor * dl[k];
            }
            du[k] = next;
            for (int j = 0; j < columns; ++j) {
                double *x = b + k + j * ld, top = x[0];
                x[0] = x[1];
                x[1] = top - factor * x[1];
            }
        }
    }
    if (size > 0 && d[size - 1] == 0.0) {
        *info = size;
        return;
    }
    for (int j = 0; j < columns; ++j) {
        double *x = b + j * ld;
        for (int k = size - 1; k >= 0; --k) {
            if (k < size - 1)
                x[k] -= du[k] * x[k + 1];
            if (k < size - 2)
                x[k] -= dl[k] * x[k + 2];
            x[k] /= d[k];
        }
    }
}

/* Scales the matrix so that its products neither overflow nor vanish, and returns the factor. */
static double scale_matrix(int rows, int cols, double *a, ptrdiff_t ld)
{
    const double small = DBL_MIN / DBL_EPSILON, big = 1.0 / small;
    double largest = 0.0, factor;

    for (int j = 0; j < cols; ++j)
        for (int i = 0; i < rows; ++i)
            if (!isnan(largest) && !(fabs(a[i + j * ld]) <= largest)) /* the first NaN stays */
                largest = fabs(a[i + j * ld]);
    if (!isfinite(largest))
        return 1.0;
    if (largest == 0.0 || (largest >= small && largest <= big))
        return largest == 0.0 ? 0.0 : 1.0;
    factor = largest < small ? small / largest : big / largest;
    for (int j = 0; j < cols; ++j)
        for (int i = 0; i < rows; ++i)
            a[i + j * ld] *= factor;
    return factor;
}

static double norm(int n, const double *x, ptrdiff_t stride)
{
    double result = 0.0;
    for (int i = 0; i < n; ++i)
        result = hypot(result, x[i * stride]);
    return result;
}

/* Applies I - tau v v' to x, where v[0] is 1 and not stored. */
static void reflect(int n, const double *v, ptrdiff_t stride, double tau, double *x, ptrdiff_t xstride)
{
    double sum = x[0];
    for (int i = 1; i < n; ++i)
        sum += v[i * stride] * x[i * xstride];
    sum *= tau;
    x[0] -= sum;
    for (int i = 1; i < n; ++i)
        x[i * xstride] -= sum * v[i * stride];
}

/*
 * dgels works on the tall one of A and A', called T here: element (i, j) of T is a[i * down + j * right]. T = Q R
 * gives both the QR factors of a tall A and the LQ factors of a wide A in the places that LAPACK documents.
 */
void dgels_(const char *trans, const int *m, const int *n, const int *nrhs, double *a, const int *lda, double *b,
            const int *ldb, double *work, const int *lwork, int *info)
{
    int transposed = toupper((unsigned char)*trans) == 'T', tall = *m >= *n;
    int large = max2(*m, *n), small = min2(*m, *n), columns = *nrhs, needed = max2(1, small + max2(small, columns));
    ptrdiff_t ld = *ldb, down = tall ? 1 : *lda, right = tall ? *lda : 1;

    *info = !transposed && toupper((unsigned char)*trans) != 'N' ? -1 : *m < 0 ? -2 : *n < 0 ? -3 : columns < 0 ? -4 :
            *lda < max2(1, *m) ? -6 : *ldb < max2(1, large) ? -8 : *lwork < needed && *lwork != -1 ? -10 : 0;
    if (*info != 0 && *info != -10)
        return;
    work[0] = needed;
    if (*info != 0 || *lwork == -1)
        return;

    double ascale = scale_matrix(*m, *n, a, *lda);
    if (small == 0 || columns == 0 || ascale == 0.0) {
        for (int j = 0; j < columns; ++j)
            for (int i = 0; i < large; ++i)
                b[i + j * ld] = 0.0;
        return;
    }
    double bscale = scale_matrix(transposed ? *n : *m, columns, b, ld);
    if (bscale == 0.0)
        bscale = 1.0;

    double *tau = work;
    for (int j = 0; j < small; ++j) {
        double *v = a + j * down + j * right, rest = norm(large - j - 1, v + down, down);
        tau[j] = 0.0;
        if (rest == 0.0)
            continue;
        double diagonal = -copysign(hypot(v[0], rest), v[0]);
        tau[j] = (diagonal - v[0]) / diagonal;
        for (int i = 1; i < large - j; ++i)
            v[i * down] /= v[0] - diagonal;
        for (int k = j + 1; k < small; ++k)
            reflect(large - j, v, down, tau[j], a + j * down + k * right, down);
        v[0] = diagonal;
    }

    int least_squares = transposed != tall;
    for (int c = 0; c < columns && least_squares; ++c)
        for (int j = 0; j < small; ++j)
            reflect(large - j, a + j * down + j * right, down, tau[j], b + j + c * ld, 1);
    for (int j = 0; j < small; ++j)
        if (a[j * down + j * right] == 0.0) {
            *info = j + 1;
            work[0] = needed;
            return;
        }
    for (int c = 0; c < columns; ++c) {
        double *x = b + c * ld;
        if (least_squares) { /* R x = Q' b */
            for (int i = small - 1; i >= 0; --i) {
                for (int k = i + 1; k < small; ++k)
                    x[i] -= a[i * down + k * right] * x[k];
                x[i] /= a[i * down + i * right];
            }
        } else { /* the shortest solution, x = Q y with R' y = b */
            for (int i = 0; i < small; ++i) {
                for (int k = 0; k < i; ++k)
                    x[i] -= a[k * down + i * right] * x[k];
                x[i] /= a[i * down + i * right];
            }
            for (int i = small; i < large; ++i)
                x[i] = 0.0;
            for (int j = small - 1; j >= 0; --j)
                reflect(large - j, a + j * down + j * right, down, tau[j], x + j, 1);
        }
        int length = least_squares ? small : large;
        for (int i = 0; i < length; ++i)
            x[i] = x[i] * ascale / bscale;
    }
    work[0] = needed;
}

void dgetrf(const int *m, const int *n, double *a, const int *lda, int *ipiv, int *info)
{
    dgetrf_(m, n, a, lda, ipiv, info);
}

void dgetrf_newlapack(const int *m, const int *n, double *a, const int *lda, int *ipiv, int *info)
    __asm__("_dgetrf$NEWLAPACK");
void dgetrf_newlapack(const int *m, const int *n, double *a, const int *lda, int *ipiv, int *info)
{
    dgetrf_(m, n, a, lda, ipiv, info);
}

void dgetri(const int *n, double *a, const int *lda, const int *ipiv, double *work, const int *lwork, int *info)
{
    dgetri_(n, a, lda, ipiv, work, lwork, info);
}

void dgetri_newlapack(const int *n, double *a, const int *lda, const int *ipiv, double *work, const int *lwork, int *info)
    __asm__("_dgetri$NEWLAPACK");
void dgetri_newlapack(const int *n, double *a, const int *lda, const int *ipiv, double *work, const int *lwork, int *info)
{
    dgetri_(n, a, lda, ipiv, work, lwork, info);
}

void dgtsv(const int *n, const int *nrhs, double *dl, double *d, double *du, double *b, const int *ldb, int *info)
{
    dgtsv_(n, nrhs, dl, d, du, b, ldb, info);
}

void dgtsv_newlapack(const int *n, const int *nrhs, double *dl, double *d, double *du, double *b, const int *ldb, int *info)
    __asm__("_dgtsv$NEWLAPACK");
void dgtsv_newlapack(const int *n, const int *nrhs, double *dl, double *d, double *du, double *b, const int *ldb, int *info)
{
    dgtsv_(n, nrhs, dl, d, du, b, ldb, info);
}

void dgels(const char *trans, const int *m, const int *n, const int *nrhs, double *a, const int *lda, double *b,
           const int *ldb, double *work, const int *lwork, int *info)
{
    dgels_(trans, m, n, nrhs, a, lda, b, ldb, work, lwork, info);
}

void dgels_newlapack(const char *trans, const int *m, const int *n, const int *nrhs, double *a, const int *lda, double *b,
           const int *ldb, double *work, const int *lwork, int *info)
    __asm__("_dgels$NEWLAPACK");
void dgels_newlapack(const char *trans, const int *m, const int *n, const int *nrhs, double *a, const int *lda, double *b,
           const int *ldb, double *work, const int *lwork, int *info)
{
    dgels_(trans, m, n, nrhs, a, lda, b, ldb, work, lwork, info);
}
