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

static inline size_t idx2(int r, int c, int ld)
{
    return (size_t)r + (size_t)c * (size_t)ld;
}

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
                double s = (double)a[idx2(i, j, lda)];
                for (int k = 0; k < i; ++k)
                    s -= (double)a[idx2(k, i, lda)] * (double)a[idx2(k, j, lda)];
                a[idx2(i, j, lda)] = (float)(s / (double)a[idx2(i, i, lda)]);
            }
            double d = (double)a[idx2(j, j, lda)];
            for (int k = 0; k < j; ++k) {
                double v = (double)a[idx2(k, j, lda)];
                d -= v * v;
            }
            float diag = (float)sqrt(d);
            if (!isfinite(d) || !isfinite(diag) || diag <= 0.0f) {
                a[idx2(j, j, lda)] = (float)d;
                return j + 1;
            }
            a[idx2(j, j, lda)] = diag;
        } else {
            double d = (double)a[idx2(j, j, lda)];
            for (int k = 0; k < j; ++k) {
                double v = (double)a[idx2(j, k, lda)];
                d -= v * v;
            }
            float diag = (float)sqrt(d);
            if (!isfinite(d) || !isfinite(diag) || diag <= 0.0f) {
                a[idx2(j, j, lda)] = (float)d;
                return j + 1;
            }
            a[idx2(j, j, lda)] = diag;
            for (int i = j + 1; i < n; ++i) {
                double s = (double)a[idx2(i, j, lda)];
                for (int k = 0; k < j; ++k)
                    s -= (double)a[idx2(i, k, lda)] * (double)a[idx2(j, k, lda)];
                a[idx2(i, j, lda)] = (float)(s / (double)diag);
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
            s -= (double)a[u == 'U' ? idx2(k, i, lda) : idx2(i, k, lda)] * (double)x[k];
        x[i] = (float)(s / (double)a[idx2(i, i, lda)]);
    }
    for (int i = n - 1; i >= 0; --i) {
        double s = (double)x[i];
        for (int k = i + 1; k < n; ++k)
            s -= (double)a[u == 'U' ? idx2(i, k, lda) : idx2(k, i, lda)] * (double)x[k];
        x[i] = (float)(s / (double)a[idx2(i, i, lda)]);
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

static int ssyev_jacobi(int n, double *m, double *v)
{
    for (int sweep = 0; sweep < 100; ++sweep) {
        int rotated = 0;
        for (int p = 0; p < n - 1; ++p) {
            for (int q = p + 1; q < n; ++q) {
                double apq = m[idx2(p, q, n)];
                if (apq == 0.0)
                    continue;
                double app = m[idx2(p, p, n)], aqq = m[idx2(q, q, n)];
                double aa = fabs(app), aq = fabs(aqq);
                double thresh = (aa > 0.0 && aq > 0.0)
                    ? (1e-15 * sqrt(aa) * sqrt(aq)) : (1e-15 * fmax(aa, aq));
                if (fabs(apq) <= thresh)
                    continue;
                rotated = 1;
                double diff = aqq - app, t;
                if (fabs(diff) > 1e16 * fabs(apq)) {
                    t = apq / diff;
                } else {
                    double tau = diff / (2.0 * apq);
                    t = (tau >= 0.0) ? (1.0 / (tau + sqrt(1.0 + tau * tau)))
                                     : (-1.0 / (-tau + sqrt(1.0 + tau * tau)));
                }
                double c = 1.0 / sqrt(1.0 + t * t), s = t * c;
                m[idx2(p, p, n)] = app - t * apq;
                m[idx2(q, q, n)] = aqq + t * apq;
                m[idx2(p, q, n)] = 0.0;
                m[idx2(q, p, n)] = 0.0;
                for (int k = 0; k < n; ++k) {
                    if (k == p || k == q)
                        continue;
                    double mkp = m[idx2(k, p, n)], mkq = m[idx2(k, q, n)];
                    double nkp = c * mkp - s * mkq, nkq = s * mkp + c * mkq;
                    m[idx2(k, p, n)] = nkp; m[idx2(p, k, n)] = nkp;
                    m[idx2(k, q, n)] = nkq; m[idx2(q, k, n)] = nkq;
                }
                if (v) {
                    for (int k = 0; k < n; ++k) {
                        double vkp = v[idx2(k, p, n)], vkq = v[idx2(k, q, n)];
                        v[idx2(k, p, n)] = c * vkp - s * vkq;
                        v[idx2(k, q, n)] = s * vkp + c * vkq;
                    }
                }
            }
        }
        if (!rotated)
            return 0;
    }
    return 1;
}

static int syev_validate(const char *jobz, const char *uplo, const int *n,
                         const int *lda, const int *lwork,
                         char *jz_out, char *u_out, int *nv_out, int64_t *min_lwork_out)
{
    char jz = jobz ? (char)toupper((unsigned char)*jobz) : '\0';
    char u = norm_uplo(uplo);
    int nv = n ? *n : -1;
    int min_ld = nv > 1 ? nv : 1;
    int64_t min_lwork = nv > 0 ? 3LL * (int64_t)nv - 1 : 1;
    if (jz != 'N' && jz != 'V') return -1;
    if (!u) return -2;
    if (nv < 0) return -3;
    if (!lda || *lda < min_ld) return -5;
    if (!lwork || (*lwork != -1 && (int64_t)*lwork < min_lwork)) return -8;
    *jz_out = jz;
    *u_out = u;
    *nv_out = nv;
    *min_lwork_out = min_lwork;
    return 0;
}

static double *syev_alloc_buffers(int nv, int wantz, double **v_out)
{
    size_t mult = wantz ? 2u : 1u;
    size_t max_d = SIZE_MAX / sizeof(double);
    if ((size_t)nv > max_d / (mult * (size_t)nv))
        return NULL;
    size_t nn = (size_t)nv * (size_t)nv;
    double *m = (double *)malloc(mult * nn * sizeof(double));
    if (!m)
        return NULL;
    double *v = wantz ? (m + nn) : NULL;
    if (v) {
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nv; ++i)
                v[idx2(i, j, nv)] = (i == j) ? 1.0 : 0.0;
    }
    *v_out = v;
    return m;
}

static int syev_solve_sorted(int nv, double *m, double *v)
{
    if (ssyev_jacobi(nv, m, v) != 0)
        return 1;
    for (int i = 0; i < nv - 1; ++i) {
        int min_idx = i;
        for (int k = i + 1; k < nv; ++k) {
            if (m[idx2(k, k, nv)] < m[idx2(min_idx, min_idx, nv)])
                min_idx = k;
        }
        if (min_idx != i) {
            double tmp = m[idx2(i, i, nv)];
            m[idx2(i, i, nv)] = m[idx2(min_idx, min_idx, nv)];
            m[idx2(min_idx, min_idx, nv)] = tmp;
            if (v) {
                for (int r = 0; r < nv; ++r) {
                    double tv = v[idx2(r, i, nv)];
                    v[idx2(r, i, nv)] = v[idx2(r, min_idx, nv)];
                    v[idx2(r, min_idx, nv)] = tv;
                }
            }
        }
    }
    return 0;
}

void ssyev_(const char *jobz, const char *uplo, const int *n,
            float *a, const int *lda, float *w,
            float *work, const int *lwork, int *info)
{
    if (!info)
        return;
    char jz = '\0', u = '\0';
    int nv = 0;
    int64_t min_lwork = 1;
    *info = syev_validate(jobz, uplo, n, lda, lwork, &jz, &u, &nv, &min_lwork);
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

    double *v = NULL;
    double *m = syev_alloc_buffers(nv, jz == 'V', &v);
    if (!m) { *info = -7; return; }

    int ldav = *lda;
    for (int j = 0; j < nv; ++j) {
        for (int i = 0; i <= j; ++i) {
            double val = (u == 'U') ? (double)a[idx2(i, j, ldav)] : (double)a[idx2(j, i, ldav)];
            if (!isfinite(val)) { free(m); *info = 1; return; }
            m[idx2(i, j, nv)] = val;
            m[idx2(j, i, nv)] = val;
        }
    }
    if (syev_solve_sorted(nv, m, v) != 0) {
        free(m);
        *info = 1;
        return;
    }
    for (int i = 0; i < nv; ++i)
        w[i] = (float)m[idx2(i, i, nv)];
    if (v) {
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nv; ++i)
                a[idx2(i, j, ldav)] = (float)v[idx2(i, j, nv)];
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

void dsyev_(const char *jobz, const char *uplo, const int *n,
            double *a, const int *lda, double *w,
            double *work, const int *lwork, int *info)
{
    if (!info)
        return;
    char jz = '\0', u = '\0';
    int nv = 0;
    int64_t min_lwork = 1;
    *info = syev_validate(jobz, uplo, n, lda, lwork, &jz, &u, &nv, &min_lwork);
    if (*info != 0)
        return;
    if (!work) { *info = -7; return; }
    if (*lwork == -1) { work[0] = (double)min_lwork; return; }
    if (nv == 0) { work[0] = 1.0; return; }
    if (!a) { *info = -4; return; }
    if (!w) { *info = -6; return; }
    if (nv == 1) {
        if (!isfinite(a[0])) { *info = 1; return; }
        w[0] = a[0];
        if (jz == 'V') a[0] = 1.0;
        work[0] = (double)min_lwork;
        return;
    }

    double *v = NULL;
    double *m = syev_alloc_buffers(nv, jz == 'V', &v);
    if (!m) { *info = -7; return; }

    int ldav = *lda;
    for (int j = 0; j < nv; ++j) {
        for (int i = 0; i <= j; ++i) {
            double val = (u == 'U') ? a[idx2(i, j, ldav)] : a[idx2(j, i, ldav)];
            if (!isfinite(val)) { free(m); *info = 1; return; }
            m[idx2(i, j, nv)] = val;
            m[idx2(j, i, nv)] = val;
        }
    }
    if (syev_solve_sorted(nv, m, v) != 0) {
        free(m);
        *info = 1;
        return;
    }
    for (int i = 0; i < nv; ++i)
        w[i] = m[idx2(i, i, nv)];
    if (v) {
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nv; ++i)
                a[idx2(i, j, ldav)] = v[idx2(i, j, nv)];
    }
    work[0] = (double)min_lwork;
    free(m);
}

void dsyev(const char *jobz, const char *uplo, const int *n,
           double *a, const int *lda, double *w,
           double *work, const int *lwork, int *info)
{
    dsyev_(jobz, uplo, n, a, lda, w, work, lwork, info);
}

void dsyev_newlapack(const char *jobz, const char *uplo, const int *n,
                     double *a, const int *lda, double *w,
                     double *work, const int *lwork, int *info)
    __asm__("_dsyev$NEWLAPACK");
void dsyev_newlapack(const char *jobz, const char *uplo, const int *n,
                     double *a, const int *lda, double *w,
                     double *work, const int *lwork, int *info)
{
    dsyev_(jobz, uplo, n, a, lda, w, work, lwork, info);
}
