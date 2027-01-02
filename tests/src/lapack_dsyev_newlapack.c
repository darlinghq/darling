/*
 * LAPACK dsyev / dsyev_ / dsyev$NEWLAPACK verification test.
 */
#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef void (*dsyev_fn)(const char *, const char *, const int *,
                         double *, const int *, double *,
                         double *, const int *, int *);

static int check_3x3(dsyev_fn fn, char uplo, int lda) {
    /* Symmetric matrix A = [[4,1,1],[1,4,1],[1,1,4]], eigenvalues 3, 3, 6. */
    const double orig[9] = {
        4.0, 1.0, 1.0,
        1.0, 4.0, 1.0,
        1.0, 1.0, 4.0
    };
    double a[15];
    for (int i = 0; i < 15; ++i) a[i] = -777.0;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r)
            a[r + lda * c] = orig[r + 3 * c];
    /* Corrupt the unused triangle to confirm only uplo is read. */
    if (uplo == 'U') {
        a[1 + lda * 0] = 999.0; a[2 + lda * 0] = -999.0; a[2 + lda * 1] = 777.0;
    } else {
        a[0 + lda * 1] = 999.0; a[0 + lda * 2] = -999.0; a[1 + lda * 2] = 777.0;
    }
    int n = 3, lwork = -1, info = -99;
    double w[3] = {0}, qwork = 0.0;
    char jobz = 'V';
    fn(&jobz, &uplo, &n, a, &lda, w, &qwork, &lwork, &info);
    if (info != 0 || qwork < 8.0) {
        fprintf(stderr, "query failed uplo=%c lda=%d info=%d qwork=%g\n", uplo, lda, info, qwork);
        return 1;
    }
    lwork = (int)qwork;
    double work[32];
    fn(&jobz, &uplo, &n, a, &lda, w, work, &lwork, &info);
    if (info != 0) {
        fprintf(stderr, "solve failed uplo=%c lda=%d info=%d\n", uplo, lda, info);
        return 2;
    }
    const double expected[3] = {3.0, 3.0, 6.0};
    for (int i = 0; i < 3; ++i) {
        if (fabs(w[i] - expected[i]) > 1e-11) {
            fprintf(stderr, "uplo=%c lda=%d w[%d]=%.15g expected %.15g\n", uplo, lda, i, w[i], expected[i]);
            return 3;
        }
    }
    /* Verify V^T V = I and A V = V diag(w), plus untouched padding rows if lda > n. */
    for (int c1 = 0; c1 < 3; ++c1) {
        for (int r = 3; r < lda; ++r) {
            if (a[r + lda * c1] != -777.0) {
                fprintf(stderr, "clobbered stride padding (%d,%d)=%g\n", r, c1, a[r + lda * c1]);
                return 6;
            }
        }
        for (int c2 = 0; c2 < 3; ++c2) {
            double dot = 0.0;
            for (int r = 0; r < 3; ++r)
                dot += a[r + lda * c1] * a[r + lda * c2];
            double target = (c1 == c2) ? 1.0 : 0.0;
            if (fabs(dot - target) > 1e-11) {
                fprintf(stderr, "uplo=%c ortho (%d,%d)=%g\n", uplo, c1, c2, dot);
                return 4;
            }
        }
        for (int r = 0; r < 3; ++r) {
            double av = 0.0;
            for (int k = 0; k < 3; ++k)
                av += orig[r + 3 * k] * a[k + lda * c1];
            double lv = w[c1] * a[r + lda * c1];
            if (fabs(av - lv) > 1e-11) {
                fprintf(stderr, "uplo=%c residual (%d,%d)=%g\n", uplo, r, c1, av - lv);
                return 5;
            }
        }
    }
    return 0;
}

static int check_negative_distinct_and_jobn(dsyev_fn fn) {
    /* [[-5, 2, 0], [2, -2, 0], [0, 0, 7]] -> eigenvalues -6, -1, 7. */
    double a[9] = {
        -5.0,  2.0, 0.0,
         2.0, -2.0, 0.0,
         0.0,  0.0, 7.0
    };
    double w[3] = {0}, work[16] = {0};
    int n = 3, lda = 3, lwork = 16, info = -99;
    char jn = 'N', up = 'L';
    fn(&jn, &up, &n, a, &lda, w, work, &lwork, &info);
    if (info != 0) return 1;
    const double exp_w[3] = {-6.0, -1.0, 7.0};
    for (int i = 0; i < 3; ++i) {
        if (fabs(w[i] - exp_w[i]) > 1e-11) {
            fprintf(stderr, "jobz=N w[%d]=%.15g expected %.15g\n", i, w[i], exp_w[i]);
            return 2;
        }
    }
    return 0;
}

int main(void) {
    void *h = dlopen(
        "/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libLAPACK.dylib",
        RTLD_NOW);
    if (!h) {
        fprintf(stderr, "dlopen libLAPACK failed: %s\n", dlerror());
        return 1;
    }
    dsyev_fn f_new = (dsyev_fn)dlsym(h, "dsyev$NEWLAPACK");
    dsyev_fn f_us = (dsyev_fn)dlsym(h, "dsyev_");
    dsyev_fn f_plain = (dsyev_fn)dlsym(h, "dsyev");
    if (!f_new || !f_us || !f_plain) {
        fprintf(stderr, "missing dsyev symbols: new=%p _=%p plain=%p\n",
                (void *)f_new, (void *)f_us, (void *)f_plain);
        return 2;
    }
    if (check_3x3(f_new, 'U', 3) != 0 || check_3x3(f_new, 'L', 3) != 0) return 3;
    if (check_3x3(f_new, 'U', 5) != 0 || check_3x3(f_new, 'L', 5) != 0) return 13;
    if (check_3x3(f_us, 'U', 3) != 0 || check_3x3(f_plain, 'L', 3) != 0) return 4;
    if (check_negative_distinct_and_jobn(f_new) != 0) return 14;

    /* Edge cases: n=0, n=1, invalid args, overflow-guarded lwork, NaN. */
    int n = 0, lda = 1, lwork = 1, info = -99;
    double a1 = 42.5, w1 = 0.0, work[4] = {0};
    char jv = 'V', jn = 'N', up = 'U', bad = 'X';
    f_new(&jn, &up, &n, &a1, &lda, &w1, work, &lwork, &info);
    if (info != 0) return 5;

    n = 1; lwork = 2;
    f_new(&jv, &up, &n, &a1, &lda, &w1, work, &lwork, &info);
    if (info != 0 || fabs(w1 - 42.5) > 1e-12 || fabs(a1 - 1.0) > 1e-12) return 6;

    n = 3; lda = 3; lwork = 8;
    f_new(&bad, &up, &n, work, &lda, work, work, &lwork, &info);
    if (info != -1) return 7;
    f_new(&jn, &bad, &n, work, &lda, work, work, &lwork, &info);
    if (info != -2) return 8;
    n = -1;
    f_new(&jn, &up, &n, work, &lda, work, work, &lwork, &info);
    if (info != -3) return 9;
    n = 3; lda = 2;
    f_new(&jn, &up, &n, work, &lda, work, work, &lwork, &info);
    if (info != -5) return 10;
    lda = 3; lwork = 1;
    f_new(&jn, &up, &n, work, &lda, work, work, &lwork, &info);
    if (info != -8) return 11;

    /* Signed int overflow guard on 3*n-1: n = INT_MAX/2, lwork = 10 -> info == -8. */
    n = INT_MAX / 2; lda = n; lwork = 10;
    f_new(&jn, &up, &n, work, &lda, work, work, &lwork, &info);
    if (info != -8) return 15;

    n = 1; lda = 1; lwork = 2; a1 = NAN;
    f_new(&jn, &up, &n, &a1, &lda, &w1, work, &lwork, &info);
    /* The reference routine and macOS (26.7.3 x86_64, 27.3 arm64) return the NaN as the eigenvalue. */
    if (info != 0 || !isnan(w1)) return 12;

    printf("PASS lapack_dsyev_newlapack\n");
    return 0;
}
