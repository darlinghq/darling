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

#include <LAPACK/LAPACK.h>
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

static char norm_uplo(const char *uplo)
{
    if (!uplo)
        return '\0';
    char c = (char)toupper((unsigned char)*uplo);
    return (c == 'U' || c == 'L') ? c : '\0';
}

static int sposv_factor(char u, int n, float *a, int lda)
{
    for (int j = 0; j < n; ++j) {
        if (u == 'U') {
            for (int i = 0; i < j; ++i) {
                double s = (double)a[i + j * lda];
                for (int k = 0; k < i; ++k)
                    s -= (double)a[k + i * lda] * (double)a[k + j * lda];
                a[i + j * lda] = (float)(s / (double)a[i + i * lda]);
            }
            double d = (double)a[j + j * lda];
            for (int k = 0; k < j; ++k) {
                double v = (double)a[k + j * lda];
                d -= v * v;
            }
            if (!isfinite(d) || d <= 0.0) {
                a[j + j * lda] = (float)d;
                return j + 1;
            }
            a[j + j * lda] = (float)sqrt(d);
        } else {
            double d = (double)a[j + j * lda];
            for (int k = 0; k < j; ++k) {
                double v = (double)a[j + k * lda];
                d -= v * v;
            }
            if (!isfinite(d) || d <= 0.0) {
                a[j + j * lda] = (float)d;
                return j + 1;
            }
            double diag = sqrt(d);
            a[j + j * lda] = (float)diag;
            for (int i = j + 1; i < n; ++i) {
                double s = (double)a[i + j * lda];
                for (int k = 0; k < j; ++k)
                    s -= (double)a[i + k * lda] * (double)a[j + k * lda];
                a[i + j * lda] = (float)(s / diag);
            }
        }
    }
    return 0;
}

static void sposv_solve_col(char u, int n, const float *a, int lda, float *x)
{
    for (int i = 0; i < n; ++i) {
        double s = (double)x[i];
        for (int k = 0; k < i; ++k)
            s -= (double)(u == 'U' ? a[k + i * lda] : a[i + k * lda]) * (double)x[k];
        x[i] = (float)(s / (double)a[i + i * lda]);
    }
    for (int i = n - 1; i >= 0; --i) {
        double s = (double)x[i];
        for (int k = i + 1; k < n; ++k)
            s -= (double)(u == 'U' ? a[i + k * lda] : a[k + i * lda]) * (double)x[k];
        x[i] = (float)(s / (double)a[i + i * lda]);
    }
}

void sposv_(const char *uplo, const int *n, const int *nrhs,
            float *a, const int *lda, float *b, const int *ldb, int *info)
{
    if (!info)
        return;
    *info = 0;
    char u = norm_uplo(uplo);
    int nv = n ? *n : -1;
    int nrhsv = nrhs ? *nrhs : -1;
    int min_ld = nv > 1 ? nv : 1;
    if (!u) *info = -1;
    else if (nv < 0) *info = -2;
    else if (nrhsv < 0) *info = -3;
    else if (!lda || *lda < min_ld) *info = -5;
    else if (!ldb || *ldb < min_ld) *info = -7;
    if (*info != 0 || nv == 0)
        return;
    if (!a) { *info = -4; return; }
    if (nrhsv > 0 && !b) { *info = -6; return; }

    int ldav = *lda, ldbv = *ldb;
    int fact_info = sposv_factor(u, nv, a, ldav);
    if (fact_info != 0) {
        *info = fact_info;
        return;
    }
    for (int col = 0; col < nrhsv; ++col)
        sposv_solve_col(u, nv, a, ldav, b + (size_t)col * (size_t)ldbv);
}

void sposv(const char *uplo, const int *n, const int *nrhs,
           float *a, const int *lda, float *b, const int *ldb, int *info)
{
    sposv_(uplo, n, nrhs, a, lda, b, ldb, info);
}

void sposv_newlapack(const char *uplo, const int *n, const int *nrhs,
                     float *a, const int *lda, float *b, const int *ldb, int *info)
    __asm__("_sposv$NEWLAPACK");
void sposv_newlapack(const char *uplo, const int *n, const int *nrhs,
                     float *a, const int *lda, float *b, const int *ldb, int *info)
{
    sposv_(uplo, n, nrhs, a, lda, b, ldb, info);
}

static double sym_offdiag_norm(int n, const double *m)
{
    double off2 = 0.0;
    for (int q = 1; q < n; ++q)
        for (int p = 0; p < q; ++p)
            off2 += m[p + q * n] * m[p + q * n];
    return sqrt(2.0 * off2);
}

static int ssyev_jacobi(int n, double *m, double *v, double fnorm)
{
    double tol = 1e-13 * fnorm;
    for (int sweep = 0; sweep < 64; ++sweep) {
        if (sym_offdiag_norm(n, m) <= tol)
            return 0;
        for (int p = 0; p < n - 1; ++p) {
            for (int q = p + 1; q < n; ++q) {
                double apq = m[p + q * n];
                if (apq == 0.0)
                    continue;
                double app = m[p + p * n], aqq = m[q + q * n];
                double diff = aqq - app, t;
                if (fabs(diff) > 1e16 * fabs(apq)) {
                    t = apq / diff;
                } else {
                    double tau = diff / (2.0 * apq);
                    t = (tau >= 0.0) ? (1.0 / (tau + sqrt(1.0 + tau * tau)))
                                     : (-1.0 / (-tau + sqrt(1.0 + tau * tau)));
                }
                double c = 1.0 / sqrt(1.0 + t * t), s = t * c;
                m[p + p * n] = app - t * apq;
                m[q + q * n] = aqq + t * apq;
                m[p + q * n] = 0.0;
                m[q + p * n] = 0.0;
                for (int k = 0; k < n; ++k) {
                    if (k == p || k == q)
                        continue;
                    double mkp = m[k + p * n], mkq = m[k + q * n];
                    double nkp = c * mkp - s * mkq, nkq = s * mkp + c * mkq;
                    m[k + p * n] = nkp; m[p + k * n] = nkp;
                    m[k + q * n] = nkq; m[q + k * n] = nkq;
                }
                if (v) {
                    for (int k = 0; k < n; ++k) {
                        double vkp = v[k + p * n], vkq = v[k + q * n];
                        v[k + p * n] = c * vkp - s * vkq;
                        v[k + q * n] = s * vkp + c * vkq;
                    }
                }
            }
        }
    }
    return sym_offdiag_norm(n, m) <= tol ? 0 : 1;
}

void ssyev_(const char *jobz, const char *uplo, const int *n,
            float *a, const int *lda, float *w,
            float *work, const int *lwork, int *info)
{
    if (!info)
        return;
    *info = 0;
    char jz = jobz ? (char)toupper((unsigned char)*jobz) : '\0';
    char u = norm_uplo(uplo);
    int nv = n ? *n : -1;
    int min_ld = nv > 1 ? nv : 1;
    int min_lwork = nv > 0 ? 3 * nv - 1 : 1;
    if (jz != 'N' && jz != 'V') *info = -1;
    else if (!u) *info = -2;
    else if (nv < 0) *info = -3;
    else if (!lda || *lda < min_ld) *info = -5;
    else if (!lwork || (*lwork != -1 && *lwork < min_lwork)) *info = -8;
    if (*info != 0)
        return;
    if (!work) { *info = -7; return; }
    if (*lwork == -1) { work[0] = (float)min_lwork; return; }
    if (nv == 0) { work[0] = 1.0f; return; }
    if (!a) { *info = -4; return; }
    if (!w) { *info = -6; return; }
    if (nv == 1) {
        if (!isfinite(a[0])) { *info = 1; return; }
        w[0] = a[0];
        if (jz == 'V') a[0] = 1.0f;
        work[0] = (float)min_lwork;
        return;
    }

    int wantz = (jz == 'V');
    size_t nn = (size_t)nv * (size_t)nv;
    size_t count = (wantz ? 2u : 1u) * nn;
    if (count / nn != (wantz ? 2u : 1u) || count > SIZE_MAX / sizeof(double)) {
        *info = -7;
        return;
    }
    double *m = (double *)malloc(count * sizeof(double));
    if (!m) { *info = -7; return; }
    double *v = wantz ? (m + nn) : NULL;

    int ldav = *lda;
    double fnorm2 = 0.0;
    for (int j = 0; j < nv; ++j) {
        for (int i = 0; i <= j; ++i) {
            double val = (u == 'U') ? (double)a[i + j * ldav] : (double)a[j + i * ldav];
            if (!isfinite(val)) { free(m); *info = 1; return; }
            m[i + j * nv] = val;
            m[j + i * nv] = val;
            fnorm2 += (i == j) ? (val * val) : (2.0 * val * val);
        }
    }
    if (v) {
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nv; ++i)
                v[i + j * nv] = (i == j) ? 1.0 : 0.0;
    }
    if (ssyev_jacobi(nv, m, v, sqrt(fnorm2)) != 0) {
        free(m);
        *info = 1;
        return;
    }
    for (int i = 0; i < nv - 1; ++i) {
        int min_idx = i;
        for (int k = i + 1; k < nv; ++k) {
            if (m[k + k * nv] < m[min_idx + min_idx * nv])
                min_idx = k;
        }
        if (min_idx != i) {
            double tmp = m[i + i * nv];
            m[i + i * nv] = m[min_idx + min_idx * nv];
            m[min_idx + min_idx * nv] = tmp;
            if (v) {
                for (int r = 0; r < nv; ++r) {
                    double tv = v[r + i * nv];
                    v[r + i * nv] = v[r + min_idx * nv];
                    v[r + min_idx * nv] = tv;
                }
            }
        }
    }
    for (int i = 0; i < nv; ++i)
        w[i] = (float)m[i + i * nv];
    if (v) {
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nv; ++i)
                a[i + j * ldav] = (float)v[i + j * nv];
    }
    work[0] = (float)min_lwork;
    free(m);
}

void ssyev(const char *jobz, const char *uplo, const int *n,
           float *a, const int *lda, float *w,
           float *work, const int *lwork, int *info)
{
    ssyev_(jobz, uplo, n, a, lda, w, work, lwork, info);
}

void ssyev_newlapack(const char *jobz, const char *uplo, const int *n,
                     float *a, const int *lda, float *w,
                     float *work, const int *lwork, int *info)
    __asm__("_ssyev$NEWLAPACK");
void ssyev_newlapack(const char *jobz, const char *uplo, const int *n,
                     float *a, const int *lda, float *w,
                     float *work, const int *lwork, int *info)
{
    ssyev_(jobz, uplo, n, a, lda, w, work, lwork, info);
}
