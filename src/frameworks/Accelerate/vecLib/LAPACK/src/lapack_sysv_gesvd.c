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
static inline void dswap(double *a, double *b) { double t = *a; *a = *b; *b = t; }

static inline double *sym_ptr(int upper, int n, double *a, int lda, int i, int j)
{
    if (i < j) { int t = i; i = j; j = t; }
    return upper ? &a[idx2(n - 1 - i, n - 1 - j, lda)] : &a[idx2(i, j, lda)];
}

static inline double *b_ptr(int upper, int n, double *b, int ldb, int i, int col)
{
    return &b[idx2(upper ? (n - 1 - i) : i, col, ldb)];
}

static inline int decode_ipiv(int upper, int n, const int *ipiv, int k, int *kstep)
{
    int raw = ipiv[upper ? (n - 1 - k) : k];
    *kstep = raw > 0 ? 1 : 2;
    return raw > 0 ? (upper ? (n - raw) : (raw - 1)) : (upper ? (n + raw) : (-raw - 1));
}

static void sym_swap(int upper, int n, double *a, int lda, int kk, int kp)
{
    dswap(sym_ptr(upper, n, a, lda, kk, kk), sym_ptr(upper, n, a, lda, kp, kp));
    for (int i = kk + 1; i < kp; ++i)
        dswap(sym_ptr(upper, n, a, lda, i, kk), sym_ptr(upper, n, a, lda, kp, i));
    for (int i = kp + 1; i < n; ++i)
        dswap(sym_ptr(upper, n, a, lda, i, kk), sym_ptr(upper, n, a, lda, i, kp));
}

static void b_swap_rows(int upper, int n, int nrhs, double *b, int ldb, int r1, int r2)
{
    if (r1 == r2) return;
    for (int c = 0; c < nrhs; ++c)
        dswap(b_ptr(upper, n, b, ldb, r1, c), b_ptr(upper, n, b, ldb, r2, c));
}

static int dsysv_factor(int upper, int n, double *a, int lda, int *ipiv)
{
    const double alpha = (1.0 + sqrt(17.0)) / 8.0;
    for (int k = 0; k < n; ) {
        int phys_k = upper ? (n - 1 - k) : k;
        double absakk = fabs(*sym_ptr(upper, n, a, lda, k, k)), colmax = 0.0;
        int imax = k;
        for (int i = k + 1; i < n; ++i) {
            double v = fabs(*sym_ptr(upper, n, a, lda, i, k));
            if (!isfinite(v) || v > colmax) { colmax = v; imax = i; }
        }
        if (!isfinite(absakk) || !isfinite(colmax) || fmax(absakk, colmax) == 0.0) {
            ipiv[phys_k] = phys_k + 1;
            return phys_k + 1;
        }
        int kstep = 1, kp = k;
        if (absakk < alpha * colmax) {
            double rowmax = 0.0;
            for (int j = k; j < n; ++j) {
                if (j == imax) continue;
                double v = fabs(*sym_ptr(upper, n, a, lda, j, imax));
                if (!isfinite(v) || v > rowmax) rowmax = v;
            }
            double aimax = fabs(*sym_ptr(upper, n, a, lda, imax, imax));
            if (!isfinite(rowmax) || !isfinite(aimax)) return phys_k + 1;
            if (absakk >= alpha * colmax * (colmax / rowmax)) kp = k;
            else if (aimax >= alpha * rowmax) kp = imax;
            else { kstep = 2; kp = imax; }
        }
        int kk = k + kstep - 1;
        if (kp != kk) {
            sym_swap(upper, n, a, lda, kk, kp);
            if (kstep == 2)
                dswap(sym_ptr(upper, n, a, lda, kk, k), sym_ptr(upper, n, a, lda, kp, k));
        }
        if (kstep == 1) {
            double d11 = *sym_ptr(upper, n, a, lda, k, k);
            if (!isfinite(d11) || d11 == 0.0) return phys_k + 1;
            for (int j = k + 1; j < n; ++j) {
                double wk = *sym_ptr(upper, n, a, lda, j, k) / d11;
                for (int i = j; i < n; ++i)
                    *sym_ptr(upper, n, a, lda, i, j) -= *sym_ptr(upper, n, a, lda, i, k) * wk;
            }
            for (int i = k + 1; i < n; ++i) *sym_ptr(upper, n, a, lda, i, k) /= d11;
        } else {
            double d21 = *sym_ptr(upper, n, a, lda, k + 1, k);
            double d11 = *sym_ptr(upper, n, a, lda, k + 1, k + 1) / d21;
            double d22 = *sym_ptr(upper, n, a, lda, k, k) / d21;
            double denom = d11 * d22 - 1.0;
            if (!isfinite(d21) || !isfinite(denom) || denom == 0.0) return phys_k + 1;
            d21 = (1.0 / denom) / d21;
            for (int j = k + 2; j < n; ++j) {
                double ajk = *sym_ptr(upper, n, a, lda, j, k), ajk1 = *sym_ptr(upper, n, a, lda, j, k + 1);
                double wk = d21 * (d11 * ajk - ajk1), wkp1 = d21 * (d22 * ajk1 - ajk);
                for (int i = j; i < n; ++i)
                    *sym_ptr(upper, n, a, lda, i, j) -=
                        *sym_ptr(upper, n, a, lda, i, k) * wk + *sym_ptr(upper, n, a, lda, i, k + 1) * wkp1;
                *sym_ptr(upper, n, a, lda, j, k) = wk;
                *sym_ptr(upper, n, a, lda, j, k + 1) = wkp1;
            }
        }
        int pkp = upper ? (n - 1 - kp) : kp;
        if (kstep == 1) ipiv[phys_k] = pkp + 1;
        else { ipiv[phys_k] = -(pkp + 1); ipiv[upper ? (phys_k - 1) : (phys_k + 1)] = -(pkp + 1); }
        k += kstep;
    }
    return 0;
}

static void dsysv_solve(int upper, int n, int nrhs, double *a, int lda, const int *ipiv, double *b, int ldb)
{
    int kstep;
    for (int k = 0; k < n; k += kstep) {
        int kp = decode_ipiv(upper, n, ipiv, k, &kstep);
        b_swap_rows(upper, n, nrhs, b, ldb, k + kstep - 1, kp);
        for (int c = 0; c < nrhs; ++c) {
            for (int r = 0; r < kstep; ++r) {
                double br = *b_ptr(upper, n, b, ldb, k + r, c);
                for (int i = k + kstep; i < n; ++i)
                    *b_ptr(upper, n, b, ldb, i, c) -= *sym_ptr(upper, n, a, lda, i, k + r) * br;
            }
        }
    }
    for (int k = 0; k < n; k += kstep) {
        decode_ipiv(upper, n, ipiv, k, &kstep);
        if (kstep == 1) {
            double invd = 1.0 / *sym_ptr(upper, n, a, lda, k, k);
            for (int c = 0; c < nrhs; ++c) *b_ptr(upper, n, b, ldb, k, c) *= invd;
        } else {
            double akm1k = *sym_ptr(upper, n, a, lda, k + 1, k);
            double akm1 = *sym_ptr(upper, n, a, lda, k, k) / akm1k;
            double ak = *sym_ptr(upper, n, a, lda, k + 1, k + 1) / akm1k;
            double denom = akm1 * ak - 1.0;
            for (int c = 0; c < nrhs; ++c) {
                double *p0 = b_ptr(upper, n, b, ldb, k, c), *p1 = b_ptr(upper, n, b, ldb, k + 1, c);
                double bkm1 = *p0 / akm1k, bk = *p1 / akm1k;
                *p0 = (ak * bkm1 - bk) / denom;
                *p1 = (akm1 * bk - bkm1) / denom;
            }
        }
    }
    for (int k = n - 1; k >= 0; k -= kstep) {
        int kp = decode_ipiv(upper, n, ipiv, k, &kstep);
        int base = k - kstep + 1;
        for (int c = 0; c < nrhs; ++c) {
            for (int r = 0; r < kstep; ++r) {
                double s = *b_ptr(upper, n, b, ldb, base + r, c);
                for (int i = k + 1; i < n; ++i)
                    s -= *sym_ptr(upper, n, a, lda, i, base + r) * *b_ptr(upper, n, b, ldb, i, c);
                *b_ptr(upper, n, b, ldb, base + r, c) = s;
            }
        }
        b_swap_rows(upper, n, nrhs, b, ldb, k, kp);
    }
}

void dsysv_(const char *uplo, const int *n, const int *nrhs, double *a, const int *lda, int *ipiv,
            double *b, const int *ldb, double *work, const int *lwork, int *info)
{
    if (!info) return;
    *info = 0;
    char u = uplo ? (char)toupper((unsigned char)*uplo) : '\0';
    int nv = n ? *n : -1, nrhsv = nrhs ? *nrhs : -1, min_ld = nv > 1 ? nv : 1;
    if (u != 'U' && u != 'L') *info = -1;
    else if (nv < 0) *info = -2;
    else if (nrhsv < 0) *info = -3;
    else if (!lda || *lda < min_ld) *info = -5;
    else if (!ldb || *ldb < min_ld) *info = -8;
    else if (!lwork || (*lwork != -1 && *lwork < 1)) *info = -10;
    if (*info != 0) return;
    if (!work) { *info = -9; return; }
    if (*lwork == -1) { work[0] = (double)(nv > 0 ? nv : 1); return; }
    if (nv == 0) { work[0] = 1.0; return; }
    if (!a) { *info = -4; return; }
    if (!ipiv) { *info = -6; return; }
    if (nrhsv > 0 && !b) { *info = -7; return; }

    int upper = (u == 'U'), fact_info = dsysv_factor(upper, nv, a, *lda, ipiv);
    if (fact_info != 0) *info = fact_info;
    else if (nrhsv > 0) dsysv_solve(upper, nv, nrhsv, a, *lda, ipiv, b, *ldb);
    work[0] = (double)nv;
}

void dsysv(const char *uplo, const int *n, const int *nrhs, double *a, const int *lda, int *ipiv,
           double *b, const int *ldb, double *work, const int *lwork, int *info) { dsysv_(uplo, n, nrhs, a, lda, ipiv, b, ldb, work, lwork, info); }
void dsysv_newlapack(const char *uplo, const int *n, const int *nrhs, double *a, const int *lda, int *ipiv,
                     double *b, const int *ldb, double *work, const int *lwork, int *info) __asm__("_dsysv$NEWLAPACK");
void dsysv_newlapack(const char *uplo, const int *n, const int *nrhs, double *a, const int *lda, int *ipiv,
                     double *b, const int *ldb, double *work, const int *lwork, int *info) { dsysv_(uplo, n, nrhs, a, lda, ipiv, b, ldb, work, lwork, info); }

static char norm_job(const char *job)
{
    if (!job) return '\0';
    char c = (char)toupper((unsigned char)*job);
    return (c == 'A' || c == 'S' || c == 'O' || c == 'N') ? c : '\0';
}

static void mgs_orth(int rows, int u_cols, double *u, const unsigned char *done, double *col)
{
    for (int pass = 0; pass < 2; ++pass)
        for (int p = 0; p < u_cols; ++p) if (done[p]) {
            double dot = 0.0;
            for (int i = 0; i < rows; ++i) dot += col[i] * u[idx2(i, p, rows)];
            for (int i = 0; i < rows; ++i) col[i] -= dot * u[idx2(i, p, rows)];
        }
}
static double vec_norm2(int n, const double *x)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += x[i] * x[i];
    return sqrt(s);
}
static void copy_mat(int r, int c, double *dst, int ldd, const double *src, int lds, int trans)
{
    for (int j = 0; j < c; ++j) for (int i = 0; i < r; ++i)
        dst[idx2(i, j, ldd)] = trans ? src[idx2(j, i, lds)] : src[idx2(i, j, lds)];
}

static int svd_tall(int rows, int cols, double *b, double *v, int u_cols, double *u_out, double *s)
{
    for (int sweep = 0; sweep < 64; ++sweep) {
        int changed = 0;
        for (int p = 0; p < cols - 1; ++p) {
            for (int q = p + 1; q < cols; ++q) {
                double alpha = 0.0, beta = 0.0, gamma = 0.0;
                for (int i = 0; i < rows; ++i) {
                    double xi = b[idx2(i, p, rows)], yi = b[idx2(i, q, rows)];
                    alpha += xi * xi; beta += yi * yi; gamma += xi * yi;
                }
                double prod = sqrt(alpha) * sqrt(beta);
                if (fabs(gamma) <= 1e-14 * prod || (sweep >= 32 && alpha <= 1e-30 && beta <= 1e-30))
                    continue;
                changed = 1;
                double diff = beta - alpha, t;
                if (fabs(diff) > 1e16 * fabs(gamma)) t = gamma / diff;
                else {
                    double zeta = diff / (2.0 * gamma);
                    t = (zeta >= 0.0) ? (1.0 / (zeta + sqrt(1.0 + zeta * zeta)))
                                      : (-1.0 / (-zeta + sqrt(1.0 + zeta * zeta)));
                }
                double c = 1.0 / sqrt(1.0 + t * t), sn = t * c;
                for (int i = 0; i < rows; ++i) {
                    double xi = b[idx2(i, p, rows)], yi = b[idx2(i, q, rows)];
                    b[idx2(i, p, rows)] = c * xi - sn * yi;
                    b[idx2(i, q, rows)] = sn * xi + c * yi;
                }
                if (v) {
                    for (int i = 0; i < cols; ++i) {
                        double vp = v[idx2(i, p, cols)], vq = v[idx2(i, q, cols)];
                        v[idx2(i, p, cols)] = c * vp - sn * vq;
                        v[idx2(i, q, cols)] = sn * vp + c * vq;
                    }
                }
            }
        }
        if (!changed) break;
    }
    for (int j = 0; j < cols; ++j) s[j] = vec_norm2(rows, b + (size_t)j * (size_t)rows);
    for (int i = 0; i < cols - 1; ++i) {
        int best = i;
        for (int k = i + 1; k < cols; ++k) if (s[k] > s[best]) best = k;
        if (best != i) {
            dswap(&s[i], &s[best]);
            for (int r = 0; r < rows; ++r) dswap(&b[idx2(r, i, rows)], &b[idx2(r, best, rows)]);
            if (v) for (int r = 0; r < cols; ++r) dswap(&v[idx2(r, i, cols)], &v[idx2(r, best, cols)]);
        }
    }
    if (u_cols <= 0) return 0;
    unsigned char *done = (unsigned char *)calloc((size_t)u_cols, 1);
    if (!done) return -1;
    for (int j = 0; j < cols; ++j) {
        if (s[j] <= 0.0) continue;
        double *dst = u_out + (size_t)j * (size_t)rows;
        for (int i = 0; i < rows; ++i) dst[i] = b[idx2(i, j, rows)] / s[j];
        mgs_orth(rows, u_cols, u_out, done, dst);
        double nrm = vec_norm2(rows, dst);
        if (nrm >= 0.1) { for (int i = 0; i < rows; ++i) dst[i] /= nrm; done[j] = 1; }
    }
    for (int j = 0; j < u_cols; ++j) {
        if (done[j]) continue;
        int best_e = 0;
        double min_proj = 1e300;
        for (int r = 0; r < rows; ++r) {
            double proj = 0.0;
            for (int p = 0; p < u_cols; ++p) if (done[p]) proj += u_out[idx2(r, p, rows)] * u_out[idx2(r, p, rows)];
            if (proj < min_proj) { min_proj = proj; best_e = r; }
        }
        double *dst = u_out + (size_t)j * (size_t)rows;
        for (int i = 0; i < rows; ++i) dst[i] = (i == best_e) ? 1.0 : 0.0;
        mgs_orth(rows, u_cols, u_out, done, dst);
        double nrm = vec_norm2(rows, dst);
        for (int i = 0; i < rows; ++i) dst[i] /= nrm;
        done[j] = 1;
    }
    free(done);
    return 0;
}

void dgesvd_(const char *jobu, const char *jobvt, const int *m, const int *n, double *a, const int *lda,
             double *s, double *u, const int *ldu, double *vt, const int *ldvt,
             double *work, const int *lwork, int *info)
{
    if (!info) return;
    *info = 0;
    char ju = norm_job(jobu), jvt = norm_job(jobvt);
    int mv = m ? *m : -1, nv = n ? *n : -1;
    int minmn = mv < nv ? mv : nv, maxmn = mv > nv ? mv : nv;
    int min_lwork = (mv <= 0 || nv <= 0) ? 1 : ((3 * minmn + maxmn > 5 * minmn) ? (3 * minmn + maxmn) : (5 * minmn));
    if (!ju) *info = -1;
    else if (!jvt || (ju == 'O' && jvt == 'O')) *info = -2;
    else if (mv < 0) *info = -3;
    else if (nv < 0) *info = -4;
    else if (!lda || *lda < (mv > 1 ? mv : 1)) *info = -6;
    else if (!ldu || *ldu < 1 || ((ju == 'A' || ju == 'S') && *ldu < (mv > 1 ? mv : 1))) *info = -9;
    else if (!ldvt || *ldvt < 1 || (jvt == 'A' && *ldvt < (nv > 1 ? nv : 1)) ||
             (jvt == 'S' && *ldvt < (minmn > 1 ? minmn : 1))) *info = -11;
    else if (!lwork || (*lwork != -1 && *lwork < min_lwork)) *info = -13;
    if (*info != 0) return;
    if (!work) { *info = -12; return; }
    if (*lwork == -1) { work[0] = (double)min_lwork; return; }
    if (mv == 0 || nv == 0) { work[0] = 1.0; return; }
    if (!a) { *info = -5; return; }
    if (!s) { *info = -7; return; }
    if ((ju == 'A' || ju == 'S') && !u) { *info = -8; return; }
    if ((jvt == 'A' || jvt == 'S') && !vt) { *info = -10; return; }

    int trans = (mv < nv), rows = trans ? nv : mv, cols = trans ? mv : nv;
    char job_tu = trans ? jvt : ju, job_tv = trans ? ju : jvt;
    int u_cols = (job_tu == 'A') ? rows : ((job_tu == 'S' || job_tu == 'O') ? cols : 0);
    int want_v = (job_tv != 'N');
    size_t per_row = (SIZE_MAX / sizeof(double)) / (size_t)rows;
    if ((size_t)cols > per_row || (size_t)u_cols > per_row || (size_t)cols + (size_t)cols + (size_t)u_cols > per_row) { *info = -12; return; }
    size_t sz_b = (size_t)rows * (size_t)cols, sz_v = want_v ? (size_t)cols * (size_t)cols : 0;
    size_t sz_u = (size_t)rows * (size_t)u_cols;
    double *buf = (double *)malloc((sz_b + sz_v + sz_u) * sizeof(double));
    if (!buf) { *info = -12; return; }
    double *b = buf, *v = want_v ? (buf + sz_b) : NULL, *u_buf = u_cols > 0 ? (buf + sz_b + sz_v) : NULL;

    copy_mat(rows, cols, b, rows, a, *lda, trans);
    double max_abs = 0.0;
    for (size_t i = 0; i < sz_b; ++i) {
        if (!isfinite(b[i])) { free(buf); *info = 1; return; }
        if (fabs(b[i]) > max_abs) max_abs = fabs(b[i]);
    }
    if (max_abs > 0.0) for (size_t i = 0; i < sz_b; ++i) b[i] /= max_abs;
    if (v) for (int j = 0; j < cols; ++j) for (int i = 0; i < cols; ++i) v[idx2(i, j, cols)] = (i == j) ? 1.0 : 0.0;
    if (svd_tall(rows, cols, b, v, u_cols, u_buf, s) != 0) { free(buf); *info = -12; return; }
    for (int j = 0; j < cols; ++j) s[j] *= max_abs;

    if (!trans) {
        if (ju != 'N') copy_mat(mv, u_cols, (ju == 'O') ? a : u, (ju == 'O') ? *lda : *ldu, u_buf, rows, 0);
        if (jvt != 'N') copy_mat(nv, nv, (jvt == 'O') ? a : vt, (jvt == 'O') ? *lda : *ldvt, v, cols, 1);
    } else {
        if (ju != 'N') copy_mat(mv, mv, (ju == 'O') ? a : u, (ju == 'O') ? *lda : *ldu, v, cols, 0);
        if (jvt != 'N') copy_mat(u_cols, nv, (jvt == 'O') ? a : vt, (jvt == 'O') ? *lda : *ldvt, u_buf, rows, 1);
    }
    work[0] = (double)min_lwork;
    free(buf);
}

void dgesvd(const char *jobu, const char *jobvt, const int *m, const int *n, double *a, const int *lda,
            double *s, double *u, const int *ldu, double *vt, const int *ldvt,
            double *work, const int *lwork, int *info) { dgesvd_(jobu, jobvt, m, n, a, lda, s, u, ldu, vt, ldvt, work, lwork, info); }
void dgesvd_newlapack(const char *jobu, const char *jobvt, const int *m, const int *n, double *a, const int *lda,
                      double *s, double *u, const int *ldu, double *vt, const int *ldvt,
                      double *work, const int *lwork, int *info) __asm__("_dgesvd$NEWLAPACK");
void dgesvd_newlapack(const char *jobu, const char *jobvt, const int *m, const int *n, double *a, const int *lda,
                      double *s, double *u, const int *ldu, double *vt, const int *ldvt,
                      double *work, const int *lwork, int *info) { dgesvd_(jobu, jobvt, m, n, a, lda, s, u, ldu, vt, ldvt, work, lwork, info); }
