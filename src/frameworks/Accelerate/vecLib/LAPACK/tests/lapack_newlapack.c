/*
 * Clean-room unit tests for LAPACK sposv, ssyev, dsysv, dgesvd (_, legacy, $NEWLAPACK).
 */

#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
        return 1; \
    } \
} while (0)

typedef void (*sposv_fn)(const char *, const int *, const int *, float *, const int *, float *, const int *, int *);
typedef void (*ssyev_fn)(const char *, const char *, const int *, float *, const int *, float *, float *, const int *, int *);
typedef void (*dsysv_fn)(const char *, const int *, const int *, double *, const int *, int *, double *, const int *, double *, const int *, int *);
typedef void (*dgesvd_fn)(const char *, const char *, const int *, const int *, double *, const int *, double *, double *, const int *, double *, const int *, double *, const int *, int *);

static void *resolve_sym(void *lib, const char *name)
{
    void *p = dlsym(lib ? lib : RTLD_DEFAULT, name);
    if (!p)
        fprintf(stderr, "Missing symbol: %s (%s)\n", name, dlerror());
    return p;
}

static int test_sposv(sposv_fn fn)
{
    int n = 3, nrhs = 2, lda = 4, ldb = 4, info = -99;
    float a_orig[12] = {
        4.0f, 2.0f, -2.0f, 77.0f,
        2.0f, 10.0f, 5.0f, 77.0f,
        -2.0f, 5.0f, 14.0f, 77.0f
    };
    float a[12], b[8] = {
        6.0f, 21.0f, 23.0f, 88.0f,
        -4.0f, 23.0f, 55.0f, 88.0f
    };
    float b_orig[8];
    memcpy(a, a_orig, sizeof(a));
    memcpy(b_orig, b, sizeof(b));

    fn("l", &n, &nrhs, a, &lda, b, &ldb, &info);
    CHECK(info == 0);
    CHECK(a[0 + 1 * lda] == 2.0f && a[0 + 2 * lda] == -2.0f && a[1 + 2 * lda] == 5.0f);
    CHECK(a[3] == 77.0f && b[3] == 88.0f && b[7] == 88.0f);
    for (int col = 0; col < nrhs; ++col) {
        for (int i = 0; i < n; ++i) {
            double ax = 0.0;
            for (int j = 0; j < n; ++j)
                ax += (double)a_orig[i + j * lda] * (double)b[j + col * ldb];
            CHECK(fabs(ax - (double)b_orig[i + col * ldb]) < 1e-4);
        }
    }

    memcpy(a, a_orig, sizeof(a));
    memcpy(b, b_orig, sizeof(b));
    fn("U", &n, &nrhs, a, &lda, b, &ldb, &info);
    CHECK(info == 0);
    CHECK(a[1 + 0 * lda] == 2.0f && a[2 + 0 * lda] == -2.0f && a[2 + 1 * lda] == 5.0f);
    for (int col = 0; col < nrhs; ++col) {
        for (int i = 0; i < n; ++i) {
            double ax = 0.0;
            for (int j = 0; j < n; ++j)
                ax += (double)a_orig[i + j * lda] * (double)b[j + col * ldb];
            CHECK(fabs(ax - (double)b_orig[i + col * ldb]) < 1e-4);
        }
    }

    float nonspd[4] = {1.0f, 2.0f, 2.0f, 1.0f};
    float b2[2] = {1.0f, 1.0f};
    int n2 = 2, r1 = 1, ld2 = 2;
    fn("L", &n2, &r1, nonspd, &ld2, b2, &ld2, &info);
    CHECK(info == 2);

    int z = 0;
    fn("U", &z, &r1, NULL, &r1, NULL, &r1, &info);
    CHECK(info == 0);
    fn("X", &n2, &r1, nonspd, &ld2, b2, &ld2, &info);
    CHECK(info == -1);
    int neg = -1;
    fn("U", &neg, &r1, nonspd, &ld2, b2, &ld2, &info);
    CHECK(info == -2);
    fn("U", &n2, &neg, nonspd, &ld2, b2, &ld2, &info);
    CHECK(info == -3);
    fn("U", &n2, &r1, nonspd, &r1, b2, &ld2, &info);
    CHECK(info == -5);
    fn("U", &n2, &r1, nonspd, &ld2, b2, &r1, &info);
    CHECK(info == -7);
    return 0;
}

static int test_ssyev(ssyev_fn fn)
{
    int n = 4, lda = 5, lwork = -1, info = -99;
    float w[4], work[32];
    fn("V", "L", &n, NULL, &lda, NULL, work, &lwork, &info);
    CHECK(info == 0 && work[0] >= 11.0f);

    float a_orig[20] = {
        4.0f, 1.0f, -2.0f, 2.0f, 99.0f,
        1.0f, 2.0f, 0.0f, 1.0f, 99.0f,
        -2.0f, 0.0f, 3.0f, -2.0f, 99.0f,
        2.0f, 1.0f, -2.0f, -1.0f, 99.0f
    };
    float a[20];
    memcpy(a, a_orig, sizeof(a));
    lwork = 32;
    fn("V", "U", &n, a, &lda, w, work, &lwork, &info);
    CHECK(info == 0);
    for (int i = 0; i < n - 1; ++i)
        CHECK(w[i] <= w[i + 1]);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double vtv = 0.0, av = 0.0;
            for (int k = 0; k < n; ++k) {
                vtv += (double)a[k + i * lda] * (double)a[k + j * lda];
                av += (double)a_orig[i + k * lda] * (double)a[k + j * lda];
            }
            CHECK(fabs(vtv - (i == j ? 1.0 : 0.0)) < 1e-5);
            CHECK(fabs(av - (double)w[j] * (double)a[i + j * lda]) < 1e-5);
        }
    }

    float w_novec[4];
    memcpy(a, a_orig, sizeof(a));
    fn("n", "l", &n, a, &lda, w_novec, work, &lwork, &info);
    CHECK(info == 0);
    for (int i = 0; i < n; ++i)
        CHECK(fabs(w[i] - w_novec[i]) < 1e-5);

    float one = 7.5f, w1 = 0.0f;
    int n1 = 1, lw2 = 2;
    fn("V", "U", &n1, &one, &n1, &w1, work, &lw2, &info);
    CHECK(info == 0 && w1 == 7.5f && one == 1.0f);

    int lw_bad = 2;
    fn("Z", "U", &n, a, &lda, w, work, &lwork, &info); CHECK(info == -1);
    fn("V", "Q", &n, a, &lda, w, work, &lwork, &info); CHECK(info == -2);
    fn("V", "U", &n, a, &lda, w, work, &lw_bad, &info); CHECK(info == -8);
    return 0;
}

static int test_dsysv(dsysv_fn fn)
{
    int n = 2, nrhs = 2, lda = 3, ldb = 3, lwork = -1, info = -99;
    int ipiv[4];
    double work[16];
    fn("U", &n, &nrhs, NULL, &lda, NULL, NULL, &ldb, work, &lwork, &info);
    CHECK(info == 0 && work[0] >= 1.0);

    double swap_orig[6] = {0.0, 1.0, 55.0, 1.0, 0.0, 55.0};
    double swap_a[6], swap_b[6] = {5.0, 7.0, 66.0, -2.0, 3.0, 66.0};
    double swap_b0[6];
    memcpy(swap_b0, swap_b, sizeof(swap_b));
    const char *uplos[2] = {"U", "L"};
    for (int u = 0; u < 2; ++u) {
        memcpy(swap_a, swap_orig, sizeof(swap_a));
        memcpy(swap_b, swap_b0, sizeof(swap_b));
        lwork = 16;
        fn(uplos[u], &n, &nrhs, swap_a, &lda, ipiv, swap_b, &ldb, work, &lwork, &info);
        CHECK(info == 0);
        CHECK(fabs(swap_b[0] - 7.0) < 1e-11 && fabs(swap_b[1] - 5.0) < 1e-11);
        CHECK(fabs(swap_b[3] - 3.0) < 1e-11 && fabs(swap_b[4] + 2.0) < 1e-11);
        CHECK(swap_a[2] == 55.0 && swap_b[2] == 66.0);
    }

    int n4 = 4, ld4 = 5;
    double a4_orig[20] = {
        0.0, 2.0, -1.0, 3.0, 9.0,
        2.0, 0.0, 4.0, -2.0, 9.0,
        -1.0, 4.0, 1.0, 5.0, 9.0,
        3.0, -2.0, 5.0, -3.0, 9.0
    };
    double b4_orig[10] = {1.0, 2.0, 3.0, 4.0, 8.0, -1.0, 0.5, 2.5, -3.0, 8.0};
    double k1_orig[20] = {
        10.0, 1.0, 2.0, -1.0, 9.0,
        1.0, 0.0, 0.0, 3.0, 9.0,
        2.0, 0.0, 0.0, 2.0, 9.0,
        -1.0, 3.0, 2.0, 0.0, 9.0
    };
    const double *mats[2] = {a4_orig, k1_orig};
    double a4[20], b4[10];
    for (int m = 0; m < 2; ++m) {
        for (int u = 0; u < 2; ++u) {
            memcpy(a4, mats[m], sizeof(a4));
            for (int j = 0; j < n4; ++j)
                for (int i = 0; i < n4; ++i)
                    if ((u == 0 && i > j) || (u == 1 && i < j)) a4[i + j * ld4] = 9999.0;
            memcpy(b4, b4_orig, sizeof(b4));
            fn(uplos[u], &n4, &nrhs, a4, &ld4, ipiv, b4, &ld4, work, &lwork, &info);
            CHECK(info == 0);
            for (int j = 0; j < n4; ++j)
                for (int i = 0; i < n4; ++i)
                    if ((u == 0 && i > j) || (u == 1 && i < j)) CHECK(a4[i + j * ld4] == 9999.0);
            for (int c = 0; c < nrhs; ++c) {
                for (int i = 0; i < n4; ++i) {
                    double ax = 0.0;
                    for (int j = 0; j < n4; ++j)
                        ax += mats[m][i + j * ld4] * b4[j + c * ld4];
                    CHECK(fabs(ax - b4_orig[i + c * ld4]) < 1e-11);
                }
            }
        }
    }

    double sing[4] = {1.0, 1.0, 1.0, 1.0}, bs[2] = {1.0, 2.0};
    int r1 = 1, ld2 = 2;
    fn("L", &n, &r1, sing, &ld2, ipiv, bs, &ld2, work, &lwork, &info);
    CHECK(info > 0);
    int lw0 = 0;
    fn("U", &n, &r1, sing, &ld2, ipiv, bs, &ld2, work, &lw0, &info);
    CHECK(info == -10);
    return 0;
}

static int check_svd_case(dgesvd_fn fn, int m, int n, const double *a_in, const char *ju, const char *jvt)
{
    int lda = m + 1, ldu = m, ldvt = (jvt[0] == 'A') ? n : (m < n ? m : n);
    int u_cols = (ju[0] == 'A') ? m : ((m < n ? m : n));
    int vt_rows = (jvt[0] == 'A') ? n : ((m < n ? m : n));
    double *a = calloc((size_t)lda * n, sizeof(double));
    double *s = calloc((size_t)(m < n ? m : n), sizeof(double));
    double *u = (ju[0] == 'A' || ju[0] == 'S') ? calloc((size_t)ldu * u_cols, sizeof(double)) : NULL;
    double *vt = (jvt[0] == 'A' || jvt[0] == 'S') ? calloc((size_t)ldvt * n, sizeof(double)) : NULL;
    double work[64];
    int lwork = 64, info = -99;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i)
            a[i + j * lda] = a_in[i + j * m];

    fn(ju, jvt, &m, &n, a, &lda, s, u, &ldu, vt, &ldvt, work, &lwork, &info);
    CHECK(info == 0);
    int minmn = m < n ? m : n;
    for (int i = 0; i < minmn - 1; ++i)
        CHECK(s[i] >= s[i + 1] && s[i + 1] >= 0.0);

    const double *up = (ju[0] == 'O') ? a : u;
    int u_ld = (ju[0] == 'O') ? lda : ldu;
    const double *vtp = (jvt[0] == 'O') ? a : vt;
    int vt_ld = (jvt[0] == 'O') ? lda : ldvt;
    if (up) {
        for (int i = 0; i < u_cols; ++i)
            for (int j = 0; j < u_cols; ++j) {
                double dot = 0.0;
                for (int r = 0; r < m; ++r)
                    dot += up[r + i * u_ld] * up[r + j * u_ld];
                CHECK(fabs(dot - (i == j ? 1.0 : 0.0)) < 1e-11);
            }
    }
    if (vtp) {
        for (int i = 0; i < vt_rows; ++i)
            for (int j = 0; j < vt_rows; ++j) {
                double dot = 0.0;
                for (int c = 0; c < n; ++c)
                    dot += vtp[i + c * vt_ld] * vtp[j + c * vt_ld];
                CHECK(fabs(dot - (i == j ? 1.0 : 0.0)) < 1e-11);
            }
    }
    if (up && vtp) {
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j) {
                double rec = 0.0;
                for (int k = 0; k < minmn; ++k)
                    rec += up[i + k * u_ld] * s[k] * vtp[k + j * vt_ld];
                CHECK(fabs(rec - a_in[i + j * m]) < 1e-11);
            }
    }
    free(a); free(s); free(u); free(vt);
    return 0;
}

static int test_dgesvd(dgesvd_fn fn)
{
    int m = 4, n = 2, lwork = -1, info = -99, one = 1;
    double work[64];
    fn("A", "A", &m, &n, NULL, &m, NULL, NULL, &m, NULL, &n, work, &lwork, &info);
    CHECK(info == 0 && work[0] >= 10.0);

    double tall[8] = {1.0, 2.0, 3.0, 4.0, -1.0, 0.5, 2.0, -3.0};
    double wide[8] = {1.0, -1.0, 2.0, 0.5, 3.0, 2.0, 4.0, -3.0};
    double rank1[9] = {1.0, 2.0, 3.0, 2.0, 4.0, 6.0, -1.0, -2.0, -3.0};
    double zeros[6] = {0.0};
    CHECK(check_svd_case(fn, 4, 2, tall, "A", "A") == 0);
    CHECK(check_svd_case(fn, 4, 2, tall, "S", "O") == 0);
    CHECK(check_svd_case(fn, 4, 2, tall, "O", "S") == 0);
    CHECK(check_svd_case(fn, 2, 4, wide, "A", "A") == 0);
    CHECK(check_svd_case(fn, 2, 4, wide, "S", "O") == 0);
    CHECK(check_svd_case(fn, 2, 4, wide, "O", "S") == 0);
    CHECK(check_svd_case(fn, 3, 3, rank1, "A", "A") == 0);
    CHECK(check_svd_case(fn, 3, 2, zeros, "A", "A") == 0);
    CHECK(check_svd_case(fn, 4, 2, tall, "N", "N") == 0);

    lwork = 64;
    fn("O", "O", &m, &n, NULL, &m, NULL, NULL, &one, NULL, &one, work, &lwork, &info);
    CHECK(info == -2);
    fn("X", "A", &m, &n, NULL, &m, NULL, NULL, &m, NULL, &n, work, &lwork, &info);
    CHECK(info == -1);
    lwork = 2;
    fn("A", "A", &m, &n, NULL, &m, NULL, NULL, &m, NULL, &n, work, &lwork, &info);
    CHECK(info == -13);
    return 0;
}

int main(void)
{
    const char *path = getenv("LAPACK_DYLIB");
    void *lib = path ? dlopen(path, RTLD_NOW) : NULL;
    sposv_fn p_new = (sposv_fn)resolve_sym(lib, "sposv$NEWLAPACK");
    sposv_fn p_us = (sposv_fn)resolve_sym(lib, "sposv_");
    sposv_fn p_leg = (sposv_fn)resolve_sym(lib, "sposv");
    ssyev_fn e_new = (ssyev_fn)resolve_sym(lib, "ssyev$NEWLAPACK");
    ssyev_fn e_us = (ssyev_fn)resolve_sym(lib, "ssyev_");
    ssyev_fn e_leg = (ssyev_fn)resolve_sym(lib, "ssyev");
    dsysv_fn y_new = (dsysv_fn)resolve_sym(lib, "dsysv$NEWLAPACK");
    dsysv_fn y_us = (dsysv_fn)resolve_sym(lib, "dsysv_");
    dsysv_fn y_leg = (dsysv_fn)resolve_sym(lib, "dsysv");
    dgesvd_fn g_new = (dgesvd_fn)resolve_sym(lib, "dgesvd$NEWLAPACK");
    dgesvd_fn g_us = (dgesvd_fn)resolve_sym(lib, "dgesvd_");
    dgesvd_fn g_leg = (dgesvd_fn)resolve_sym(lib, "dgesvd");
    CHECK(p_new && p_us && p_leg);
    CHECK(e_new && e_us && e_leg);
    CHECK(y_new && y_us && y_leg);
    CHECK(g_new && g_us && g_leg);

    CHECK(test_sposv(p_new) == 0 && test_sposv(p_us) == 0 && test_sposv(p_leg) == 0);
    CHECK(test_ssyev(e_new) == 0 && test_ssyev(e_us) == 0 && test_ssyev(e_leg) == 0);
    CHECK(test_dsysv(y_new) == 0 && test_dsysv(y_us) == 0 && test_dsysv(y_leg) == 0);
    CHECK(test_dgesvd(g_new) == 0 && test_dgesvd(g_us) == 0 && test_dgesvd(g_leg) == 0);
    puts("PASS lapack_newlapack");
    return 0;
}
