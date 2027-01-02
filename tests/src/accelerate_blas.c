/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * License: GPL-3.0-or-later
 */

/* The C interface of Accelerate's BLAS, all three levels in all four types, against plain loops over the definition of
   each operation. Every matrix order, transposition, triangle and diagonal is tried, with strides other than 1. */

#include "accelerate_linear_algebra.h"

#if __has_include(<BLAS/BLAS.h>)
#include <BLAS/BLAS.h>
#else
#include <Accelerate/Accelerate.h>
#endif

static const enum CBLAS_ORDER orders[] = { CblasRowMajor, CblasColMajor };
static const enum CBLAS_TRANSPOSE transposes[] = { CblasNoTrans, CblasTrans, CblasConjTrans };
static const enum CBLAS_UPLO triangles[] = { CblasUpper, CblasLower };
static const enum CBLAS_DIAG diagonals[] = { CblasNonUnit, CblasUnit };
static const enum CBLAS_SIDE sides[] = { CblasLeft, CblasRight };
#define EACH(variable, array) (size_t variable##_i = 0; variable##_i < sizeof(array) / sizeof(array[0]); variable##_i++)

/* One function for the four types: scalars are passed by value for real types, by address for complex ones */
#define SCALAR(name) \
	const float s_##name = creal(name); const double d_##name = creal(name); \
	const float c_##name[] = { creal(name), cimag(name) }; const double z_##name[] = { creal(name), cimag(name) }; \
	(void) s_##name; (void) d_##name; (void) c_##name; (void) z_##name
#define PICK(type, s, d, c, z) \
	switch (type) { case 's': s; break; case 'd': d; break; case 'c': c; break; default: z; break; }
#define GENERAL(name, ...) cblas_s##name(__VA_ARGS__)

static int check_near(char type, Number got, Number want, double scale)
{
	return cabs(got - want) <= 8 * epsilon(type) * scale;
}

static Number op(Number value, int conjugate) { return conjugate ? conj(value) : value; }

/* Where an element is: element (row, column) of a matrix, element i of a vector with a stride */
static ptrdiff_t place(enum CBLAS_ORDER order, ptrdiff_t row, ptrdiff_t column, ptrdiff_t ld)
{
	return order == CblasRowMajor ? row * ld + column : column * ld + row;
}

static ptrdiff_t step(int i, int count, int stride)
{
	return stride < 0 ? (ptrdiff_t) (i - count + 1) * stride : (ptrdiff_t) i * stride;
}

/* The element of a packed or banded triangle, or -1 when it is not stored */
static ptrdiff_t packed_place(enum CBLAS_ORDER order, enum CBLAS_UPLO uplo, int n, ptrdiff_t row, ptrdiff_t column)
{
	if (uplo == CblasUpper ? row > column : row < column)
		return -1;
	if ((order == CblasColMajor) == (uplo == CblasUpper)) {
		const ptrdiff_t major = order == CblasColMajor ? column : row, minor = order == CblasColMajor ? row : column;
		return major * (major + 1) / 2 + minor;
	}
	const ptrdiff_t major = order == CblasColMajor ? column : row, minor = order == CblasColMajor ? row : column;
	return major * (2 * (ptrdiff_t) n - major + 1) / 2 + minor - major;
}

static ptrdiff_t band_place(enum CBLAS_ORDER order, int kl, int ku, ptrdiff_t row, ptrdiff_t column, int ld)
{
	if (column - row > ku || row - column > kl)
		return -1;
	return order == CblasColMajor ? column * ld + ku + row - column : row * ld + kl + column - row;
}

/* The full matrix that the stored one stands for */
enum Storage { DENSE, PACKED, BANDED };
enum Kind { PLAIN, TRIANGULAR, SYMMETRIC, HERMITIAN };

static Number *expand(char type, const void *a, enum CBLAS_ORDER order, enum Storage storage, enum Kind kind,
	enum CBLAS_UPLO uplo, int unit, int rows, int columns, int kl, int ku, int ld)
{
	Number *full = calloc((size_t) rows * columns + 1, sizeof(Number));
	for (int i = 0; i < rows; i++) {
		for (int j = 0; j < columns; j++) {
			int row = i, column = j, turned = 0;
			if (kind != PLAIN && (uplo == CblasUpper ? i > j : i < j)) {
				if (kind == TRIANGULAR)
					continue;
				row = j, column = i, turned = 1;
			}
			const ptrdiff_t at = storage == DENSE ? place(order, row, column, ld)
				: storage == PACKED ? packed_place(order, uplo, rows, row, column)
				: band_place(order, kl, ku, row, column, ld);
			Number value = at < 0 ? 0 : get(type, a, at);
			if (kind == HERMITIAN)
				value = turned ? conj(value) : i == j ? creal(value) : value;
			if (unit && i == j)
				value = 1;
			full[(size_t) i * columns + j] = value;
		}
	}
	return full;
}

/* out = op(full), rows and columns being those of op(full) */
static Number *turn(const Number *full, enum CBLAS_TRANSPOSE trans, int rows, int columns)
{
	Number *out = malloc(((size_t) rows * columns + 1) * sizeof(Number));
	for (int i = 0; i < rows; i++)
		for (int j = 0; j < columns; j++)
			out[(size_t) i * columns + j] = trans == CblasNoTrans ? full[(size_t) i * columns + j]
				: op(full[(size_t) j * rows + i], trans == CblasConjTrans);
	return out;
}

static Number *product(const Number *a, const Number *b, int rows, int inner, int columns)
{
	Number *out = calloc((size_t) rows * columns + 1, sizeof(Number));
	for (int i = 0; i < rows; i++)
		for (int k = 0; k < inner; k++)
			for (int j = 0; j < columns; j++)
				out[(size_t) i * columns + j] += a[(size_t) i * inner + k] * b[(size_t) k * columns + j];
	return out;
}

static Number *vector(char type, const void *x, int count, int stride)
{
	Number *out = malloc((count + 1) * sizeof(Number));
	for (int i = 0; i < count; i++)
		out[i] = get(type, x, step(i, count, stride));
	return out;
}

/* y = alpha * product + beta * old */
static void check_vector(char type, const char *what, const void *y, const void *old, int count, int stride,
	const Number *product, Number alpha, Number beta, double scale)
{
	for (int i = 0; i < count; i++) {
		const ptrdiff_t at = step(i, count, stride);
		const Number want = alpha * product[i] + beta * get(type, old, at);
		if (!check_near(type, get(type, y, at), want, scale)) {
			CHECK(0, "%c%s, element %d of %d, stride %d: %g%+gi, not %g%+gi", type, what, i, count, stride,
				creal(get(type, y, at)), cimag(get(type, y, at)), creal(want), cimag(want));
			return;
		}
	}
}

/* C = alpha * product + beta * old in the elements of the triangle (0: all); the others are as they were */
static void check_matrix(char type, const char *what, const void *c, const void *old, enum CBLAS_ORDER order,
	int uplo, int rows, int columns, int ld, const Number *product, Number alpha, Number beta, double scale)
{
	const int lines = order == CblasRowMajor ? rows : columns, length = order == CblasRowMajor ? columns : rows;
	for (int line = 0; line < lines; line++) {
		for (int k = 0; k < ld; k++) {
			const int i = order == CblasRowMajor ? line : k, j = order == CblasRowMajor ? k : line;
			const ptrdiff_t at = (ptrdiff_t) line * ld + k;
			const int inside = k < length && !(uplo == CblasUpper && i > j) && !(uplo == CblasLower && i < j);
			const Number before = get(type, old, at), got = get(type, c, at);
			const Number want = inside ? alpha * product[(size_t) i * columns + j] + beta * before : before;
			if (inside ? !check_near(type, got, want, scale) : got != want) {
				CHECK(0, "%c%s, element %d,%d of %d x %d, ld %d: %g%+gi, not %g%+gi", type, what, i, j, rows, columns,
					ld, creal(got), cimag(got), creal(want), cimag(want));
				return;
			}
		}
	}
}

/* ---- level 1 ---- */

static void test_level1(char t, int n, int incx, int incy)
{
	const size_t nx = (size_t) n * abs(incx) + 1, ny = (size_t) n * abs(incy) + 1;
	void *x = random_numbers(t, nx), *y = random_numbers(t, ny), *x2 = copy_of(t, x, nx), *y2 = copy_of(t, y, ny);
	Number *vx = vector(t, x, n, incx), *vy = vector(t, y, n, incy);
	const double real_eps = epsilon(t), scale = n + 1;

	Number dot = 0, dotc = 0;
	double squares = 0, sum = 0, largest = -1;
	int where = 0;
	for (int i = 0; i < n; i++) {
		dot += vx[i] * vy[i];
		dotc += conj(vx[i]) * vy[i];
	}
	Number got, gotc;
	float cdot[2]; double zdot[2];
	PICK(t, got = gotc = cblas_sdot(n, x, incx, y, incy), got = gotc = cblas_ddot(n, x, incx, y, incy),
		(cblas_cdotu_sub(n, x, incx, y, incy, (void *) cdot), got = get(t, cdot, 0), cblas_cdotc_sub(n, x, incx, y, incy, (void *) cdot), gotc = get(t, cdot, 0)),
		(cblas_zdotu_sub(n, x, incx, y, incy, (void *) zdot), got = get(t, zdot, 0), cblas_zdotc_sub(n, x, incx, y, incy, (void *) zdot), gotc = get(t, zdot, 0)));
	CHECK(check_near(t, got, dot, scale) && check_near(t, gotc, dotc, scale), "%cdot, n %d, strides %d %d", t, n, incx, incy);
	if (t == 's') {
		CHECK(fabs(cblas_dsdot(n, x, incx, y, incy) - creal(dot)) <= 8 * DBL_EPSILON * scale, "dsdot");
		CHECK(fabs(cblas_sdsdot(n, 2.5f, x, incx, y, incy) - creal(dot) - 2.5) <= 8 * FLT_EPSILON * (fabs(creal(dot)) + 3), "sdsdot");
	}

	if (incx > 0) {
		for (int i = 0; i < n; i++) {
			const double size = fabs(creal(vx[i])) + fabs(cimag(vx[i]));
			squares += creal(vx[i]) * creal(vx[i]) + cimag(vx[i]) * cimag(vx[i]);
			sum += size;
			/* in the precision of the type, where two sums may be the same */
			if ((is_double(t) ? size : (float) size) > largest) {
				largest = is_double(t) ? size : (float) size;
				where = i;
			}
		}
		double norm, total; int index;
		PICK(t, (norm = cblas_snrm2(n, x, incx), total = cblas_sasum(n, x, incx), index = cblas_isamax(n, x, incx)),
			(norm = cblas_dnrm2(n, x, incx), total = cblas_dasum(n, x, incx), index = cblas_idamax(n, x, incx)),
			(norm = cblas_scnrm2(n, x, incx), total = cblas_scasum(n, x, incx), index = cblas_icamax(n, x, incx)),
			(norm = cblas_dznrm2(n, x, incx), total = cblas_dzasum(n, x, incx), index = cblas_izamax(n, x, incx)));
		CHECK(fabs(norm - sqrt(squares)) <= 64 * real_eps * scale, "%cnrm2: %g, not %g", t, norm, sqrt(squares));
		CHECK(fabs(total - sum) <= 64 * real_eps * scale, "%casum: %g, not %g", t, total, sum);
		/* sums that differ only in how they are rounded count as the same */
		const double found = index >= 0 && index < n ? fabs(creal(vx[index])) + fabs(cimag(vx[index])) : -1;
		CHECK(n == 0 ? index == 0 : fabs(found - largest) <= 2 * real_eps,
			"i%camax, n %d, stride %d: %d, not %d", t, n, incx, index, where);

		const Number alpha = 0.75 - 1.5 * I; SCALAR(alpha);
		const Number factor = is_complex(t) ? alpha : creal(alpha);
		PICK(t, cblas_sscal(n, s_alpha, x, incx), cblas_dscal(n, d_alpha, x, incx), cblas_cscal(n, c_alpha, x, incx), cblas_zscal(n, z_alpha, x, incx));
		for (int i = 0; i < n; i++)
			CHECK(check_near(t, get(t, x, step(i, n, incx)), factor * vx[i], 4), "%cscal, element %d", t, i);
		if (is_complex(t)) {
			memcpy(x, x2, nx * size_of(t));
			PICK(t, , , cblas_csscal(n, 0.5f, x, incx), cblas_zdscal(n, 0.5, x, incx));
			for (int i = 0; i < n; i++)
				CHECK(check_near(t, get(t, x, step(i, n, incx)), 0.5 * vx[i], 4), "%csscal, element %d", t, i);
		}
		memcpy(x, x2, nx * size_of(t));
	}

	const Number alpha = -1.25 + 0.5 * I, beta = 0.5 + 2 * I; SCALAR(alpha); SCALAR(beta);
	const Number a = is_complex(t) ? alpha : creal(alpha), b = is_complex(t) ? beta : creal(beta);
	PICK(t, cblas_saxpy(n, s_alpha, x, incx, y, incy), cblas_daxpy(n, d_alpha, x, incx, y, incy), cblas_caxpy(n, c_alpha, x, incx, y, incy), cblas_zaxpy(n, z_alpha, x, incx, y, incy));
	check_vector(t, "axpy", y, y2, n, incy, vx, a, 1, 8);
	memcpy(y, y2, ny * size_of(t));
	PICK(t, catlas_saxpby(n, s_alpha, x, incx, s_beta, y, incy), catlas_daxpby(n, d_alpha, x, incx, d_beta, y, incy),
		catlas_caxpby(n, c_alpha, x, incx, c_beta, y, incy), catlas_zaxpby(n, z_alpha, x, incx, z_beta, y, incy));
	check_vector(t, "axpby", y, y2, n, incy, vx, a, b, 8);
	PICK(t, cblas_scopy(n, x, incx, y, incy), cblas_dcopy(n, x, incx, y, incy), cblas_ccopy(n, x, incx, y, incy), cblas_zcopy(n, x, incx, y, incy));
	check_vector(t, "copy", y, y2, n, incy, vx, 1, 0, 0);
	PICK(t, catlas_sset(n, s_alpha, y, abs(incy)), catlas_dset(n, d_alpha, y, abs(incy)), catlas_cset(n, c_alpha, y, abs(incy)), catlas_zset(n, z_alpha, y, abs(incy)));
	for (int i = 0; i < n; i++)
		CHECK(get(t, y, (ptrdiff_t) i * abs(incy)) == a, "%cset, element %d", t, i);
	memcpy(y, y2, ny * size_of(t));
	PICK(t, cblas_sswap(n, x, incx, y, incy), cblas_dswap(n, x, incx, y, incy), cblas_cswap(n, x, incx, y, incy), cblas_zswap(n, x, incx, y, incy));
	check_vector(t, "swap, y", y, y2, n, incy, vx, 1, 0, 0);
	check_vector(t, "swap, x", x, x2, n, incx, vy, 1, 0, 0);
	memcpy(x, x2, nx * size_of(t));
	memcpy(y, y2, ny * size_of(t));

	PICK(t, cblas_srot(n, x, incx, y, incy, 0.6f, -0.8f), cblas_drot(n, x, incx, y, incy, 0.6, -0.8),
		cblas_csrot(n, x, incx, y, incy, 0.6f, -0.8f), cblas_zdrot(n, x, incx, y, incy, 0.6, -0.8));
	for (int i = 0; i < n; i++) {
		CHECK(check_near(t, get(t, x, step(i, n, incx)), 0.6 * vx[i] - 0.8 * vy[i], 4), "%crot, x, element %d", t, i);
		CHECK(check_near(t, get(t, y, step(i, n, incy)), 0.6 * vy[i] + 0.8 * vx[i], 4), "%crot, y, element %d", t, i);
	}
	if (!is_complex(t)) {
		/* H = (0.5 -2; 3 0.25) */
		float sp[] = { -1, 0.5f, 3, -2, 0.25f }; double dp[] = { -1, 0.5, 3, -2, 0.25 };
		memcpy(x, x2, nx * size_of(t));
		memcpy(y, y2, ny * size_of(t));
		PICK(t, cblas_srotm(n, x, incx, y, incy, sp), cblas_drotm(n, x, incx, y, incy, dp), , );
		for (int i = 0; i < n; i++) {
			CHECK(check_near(t, get(t, x, step(i, n, incx)), 0.5 * vx[i] - 2 * vy[i], 4), "%crotm, x, element %d", t, i);
			CHECK(check_near(t, get(t, y, step(i, n, incy)), 3 * vx[i] + 0.25 * vy[i], 4), "%crotm, y, element %d", t, i);
		}
	}
	free(x); free(y); free(x2); free(y2); free(vx); free(vy);
}

static void test_rotations(void)
{
	float sa = 3, sb = 4, sc, ss; double da = 3, db = 4, dc, ds;
	cblas_srotg(&sa, &sb, &sc, &ss);
	cblas_drotg(&da, &db, &dc, &ds);
	CHECK(fabs(fabsf(sa) - 5) < 1e-6 && fabs(sc * 3 + ss * 4 - sa) < 1e-6 && fabs(sc * 4 - ss * 3) < 1e-6, "srotg: %g %g %g", sa, sc, ss);
	CHECK(fabs(fabs(da) - 5) < 1e-14 && fabs(dc * 3 + ds * 4 - da) < 1e-14 && fabs(dc * 4 - ds * 3) < 1e-14, "drotg: %g %g %g", da, dc, ds);

	float ca[] = { 1, 2 }, cb[] = { 3, -1 }, cc, cs[2]; double za[] = { 1, 2 }, zb[] = { 3, -1 }, zc, zs[2];
	cblas_crotg((void *) ca, (void *) cb, &cc, (void *) cs);
	cblas_zrotg((void *) za, (void *) zb, &zc, (void *) zs);
	const Number a = 1 + 2 * I, b = 3 - I;
	CHECK(cabs(cc * a + get('c', cs, 0) * b - get('c', ca, 0)) < 1e-5 && cabs(cc * b - conj(get('c', cs, 0)) * a) < 1e-5, "crotg");
	CHECK(cabs(zc * a + get('z', zs, 0) * b - get('z', za, 0)) < 1e-13 && cabs(zc * b - conj(get('z', zs, 0)) * a) < 1e-13, "zrotg");

	/* H * (sqrt(d1) * x1, sqrt(d2) * y1) has a zero second component */
	double d1 = 2, d2 = 3, x1 = 1.5, p[5]; const double y1 = 0.5;
	cblas_drotmg(&d1, &d2, &x1, y1, p);
	const double h11 = p[0] == 0 ? 1 : p[1], h21 = p[0] == 1 ? -1 : p[2], h12 = p[0] == 1 ? 1 : p[3], h22 = p[0] == 0 ? 1 : p[4];
	CHECK(fabs(h21 * 1.5 + h22 * y1) < 1e-14 && fabs(h11 * 1.5 + h12 * y1 - x1) < 1e-14, "drotmg");
	float f1 = 2, f2 = 3, g1 = 1.5f, q[5];
	cblas_srotmg(&f1, &f2, &g1, 0.5f, q);
	CHECK(fabs(f1 - d1) < 1e-6 && fabs(f2 - d2) < 1e-6 && fabs(g1 - x1) < 1e-6 && q[0] == p[0], "srotmg");
}

/* ---- level 2 ---- */

#define REAL_OR_COMPLEX(t, real, complex) (is_complex(t) ? (complex) : (real))

static void test_general_vector(char t, enum CBLAS_ORDER order, enum CBLAS_TRANSPOSE trans, int m, int n, int incx, int incy)
{
	const int nx = trans == CblasNoTrans ? n : m, ny = trans == CblasNoTrans ? m : n;
	const int ld = (order == CblasRowMajor ? n : m) + 3, kl = m > 2 ? 2 : m - 1, ku = n > 3 ? 3 : n - 1, band_ld = kl + ku + 2;
	const size_t elements = (size_t) ld * (order == CblasRowMajor ? m : n);
	void *a = random_numbers(t, elements), *a2 = copy_of(t, a, elements);
	const size_t band_elements = (size_t) band_ld * (order == CblasRowMajor ? m : n);
	void *band = random_numbers(t, band_elements);
	const size_t sx = (size_t) nx * abs(incx) + 1, sy = (size_t) ny * abs(incy) + 1;
	void *x = random_numbers(t, sx), *y = random_numbers(t, sy), *y2 = copy_of(t, y, sy);
	Number *vx = vector(t, x, nx, incx);
	const Number alpha = 0.5 - 1.25 * I, beta = -0.75 + 0.5 * I; SCALAR(alpha); SCALAR(beta);
	const Number al = is_complex(t) ? alpha : creal(alpha), be = is_complex(t) ? beta : creal(beta);

	Number *full = expand(t, a, order, DENSE, PLAIN, CblasUpper, 0, m, n, 0, 0, ld), *turned = turn(full, trans, ny, nx);
	Number *want = product(turned, vx, ny, nx, 1);
	PICK(t, cblas_sgemv(order, trans, m, n, s_alpha, a, ld, x, incx, s_beta, y, incy), cblas_dgemv(order, trans, m, n, d_alpha, a, ld, x, incx, d_beta, y, incy),
		cblas_cgemv(order, trans, m, n, c_alpha, a, ld, x, incx, c_beta, y, incy), cblas_zgemv(order, trans, m, n, z_alpha, a, ld, x, incx, z_beta, y, incy));
	check_vector(t, "gemv", y, y2, ny, incy, want, al, be, nx + 2);
	CHECK(!memcmp(a, a2, elements * size_of(t)), "%cgemv wrote to A", t);
	free(full); free(turned); free(want);

	memcpy(y, y2, sy * size_of(t));
	full = expand(t, band, order, BANDED, PLAIN, CblasUpper, 0, m, n, kl, ku, band_ld), turned = turn(full, trans, ny, nx);
	want = product(turned, vx, ny, nx, 1);
	PICK(t, cblas_sgbmv(order, trans, m, n, kl, ku, s_alpha, band, band_ld, x, incx, s_beta, y, incy),
		cblas_dgbmv(order, trans, m, n, kl, ku, d_alpha, band, band_ld, x, incx, d_beta, y, incy),
		cblas_cgbmv(order, trans, m, n, kl, ku, c_alpha, band, band_ld, x, incx, c_beta, y, incy),
		cblas_zgbmv(order, trans, m, n, kl, ku, z_alpha, band, band_ld, x, incx, z_beta, y, incy));
	check_vector(t, "gbmv", y, y2, ny, incy, want, al, be, kl + ku + 3);
	free(full); free(turned); free(want);

	if (trans != CblasConjTrans) {
		/* the rank 1 updates; transposition here stands for conjugation of y */
		const int conjugate = trans == CblasTrans && is_complex(t);
		void *u = random_numbers(t, (size_t) m * abs(incx) + 1), *v = random_numbers(t, (size_t) n * abs(incy) + 1);
		Number *vu = vector(t, u, m, incx), *vv = vector(t, v, n, incy);
		for (int i = 0; conjugate && i < n; i++)
			vv[i] = conj(vv[i]);
		want = product(vu, vv, m, 1, n);
		PICK(t, cblas_sger(order, m, n, s_alpha, u, incx, v, incy, a, ld), cblas_dger(order, m, n, d_alpha, u, incx, v, incy, a, ld),
			(conjugate ? cblas_cgerc : cblas_cgeru)(order, m, n, c_alpha, u, incx, v, incy, a, ld),
			(conjugate ? cblas_zgerc : cblas_zgeru)(order, m, n, z_alpha, u, incx, v, incy, a, ld));
		check_matrix(t, conjugate ? "gerc" : "ger", a, a2, order, 0, m, n, ld, want, al, 1, 4);
		free(want); free(u); free(v); free(vu); free(vv);
	}
	free(a); free(a2); free(band); free(x); free(y); free(y2); free(vx);
}

static void test_symmetric_vector(char t, enum CBLAS_ORDER order, enum CBLAS_UPLO uplo, int n, int incx, int incy)
{
	const int ld = n + 2, k = n > 3 ? 3 : n - 1, band_ld = k + 2;
	const size_t dense = (size_t) ld * n, packed = (size_t) n * (n + 1) / 2, sx = (size_t) n * abs(incx) + 1, sy = (size_t) n * abs(incy) + 1;
	void *a = random_numbers(t, dense), *ap = random_numbers(t, packed), *ab = random_numbers(t, (size_t) band_ld * n);
	void *x = random_numbers(t, sx), *y = random_numbers(t, sy), *y2 = copy_of(t, y, sy);
	Number *vx = vector(t, x, n, incx), *vy = vector(t, y, n, incy);
	const enum Kind kind = is_complex(t) ? HERMITIAN : SYMMETRIC;
	const Number alpha = 0.5 - 1.25 * I, beta = -0.75 + 0.5 * I; SCALAR(alpha); SCALAR(beta);
	const Number al = is_complex(t) ? alpha : creal(alpha), be = is_complex(t) ? beta : creal(beta);

	for (enum Storage storage = DENSE; storage <= BANDED; storage++) {
		const int kl = uplo == CblasLower ? k : 0, ku = uplo == CblasUpper ? k : 0;
		const void *data = storage == DENSE ? a : storage == PACKED ? ap : ab;
		Number *full = expand(t, data, order, storage, kind, uplo, 0, n, n, kl, ku, storage == BANDED ? band_ld : ld);
		Number *want = product(full, vx, n, n, 1);
		memcpy(y, y2, sy * size_of(t));
		if (storage == DENSE)
			PICK(t, cblas_ssymv(order, uplo, n, s_alpha, a, ld, x, incx, s_beta, y, incy), cblas_dsymv(order, uplo, n, d_alpha, a, ld, x, incx, d_beta, y, incy),
				cblas_chemv(order, uplo, n, c_alpha, a, ld, x, incx, c_beta, y, incy), cblas_zhemv(order, uplo, n, z_alpha, a, ld, x, incx, z_beta, y, incy))
		else if (storage == PACKED)
			PICK(t, cblas_sspmv(order, uplo, n, s_alpha, ap, x, incx, s_beta, y, incy), cblas_dspmv(order, uplo, n, d_alpha, ap, x, incx, d_beta, y, incy),
				cblas_chpmv(order, uplo, n, c_alpha, ap, x, incx, c_beta, y, incy), cblas_zhpmv(order, uplo, n, z_alpha, ap, x, incx, z_beta, y, incy))
		else
			PICK(t, cblas_ssbmv(order, uplo, n, k, s_alpha, ab, band_ld, x, incx, s_beta, y, incy), cblas_dsbmv(order, uplo, n, k, d_alpha, ab, band_ld, x, incx, d_beta, y, incy),
				cblas_chbmv(order, uplo, n, k, c_alpha, ab, band_ld, x, incx, c_beta, y, incy), cblas_zhbmv(order, uplo, n, k, z_alpha, ab, band_ld, x, incx, z_beta, y, incy));
		check_vector(t, storage == DENSE ? "symv/hemv" : storage == PACKED ? "spmv/hpmv" : "sbmv/hbmv", y, y2, n, incy, want, al, be, n + 2);
		free(full); free(want);
	}
	memcpy(y, y2, sy * size_of(t));

	/* A += alpha * x * x^H, A += alpha * x * y^H + conj(alpha) * y * x^H */
	for (int two = 0; two < 2; two++) {
		Number *update = malloc((size_t) n * n * sizeof(Number));
		const double real = creal(alpha);
		for (int i = 0; i < n; i++)
			for (int j = 0; j < n; j++)
				update[(size_t) i * n + j] = two ? al * vx[i] * conj(vy[j]) + conj(al) * vy[i] * conj(vx[j]) : real * vx[i] * conj(vx[j]);
		for (int is_packed = 0; is_packed < 2; is_packed++) {
			const size_t count = is_packed ? packed : dense;
			void *data = copy_of(t, is_packed ? ap : a, count);
			if (!two && !is_packed)
				PICK(t, cblas_ssyr(order, uplo, n, real, x, incx, data, ld), cblas_dsyr(order, uplo, n, real, x, incx, data, ld),
					cblas_cher(order, uplo, n, real, x, incx, data, ld), cblas_zher(order, uplo, n, real, x, incx, data, ld))
			else if (!two)
				PICK(t, cblas_sspr(order, uplo, n, real, x, incx, data), cblas_dspr(order, uplo, n, real, x, incx, data),
					cblas_chpr(order, uplo, n, real, x, incx, data), cblas_zhpr(order, uplo, n, real, x, incx, data))
			else if (!is_packed)
				PICK(t, cblas_ssyr2(order, uplo, n, s_alpha, x, incx, y, incy, data, ld), cblas_dsyr2(order, uplo, n, d_alpha, x, incx, y, incy, data, ld),
					cblas_cher2(order, uplo, n, c_alpha, x, incx, y, incy, data, ld), cblas_zher2(order, uplo, n, z_alpha, x, incx, y, incy, data, ld))
			else
				PICK(t, cblas_sspr2(order, uplo, n, s_alpha, x, incx, y, incy, data), cblas_dspr2(order, uplo, n, d_alpha, x, incx, y, incy, data),
					cblas_chpr2(order, uplo, n, c_alpha, x, incx, y, incy, data), cblas_zhpr2(order, uplo, n, z_alpha, x, incx, y, incy, data));
			Number *before = expand(t, is_packed ? ap : a, order, is_packed ? PACKED : DENSE, kind, uplo, 0, n, n, 0, 0, ld);
			Number *after = expand(t, data, order, is_packed ? PACKED : DENSE, kind, uplo, 0, n, n, 0, 0, ld);
			for (size_t i = 0; i < (size_t) n * n; i++) {
				if (!check_near(t, after[i], before[i] + update[i], 12)) {
					CHECK(0, "%c rank %d update, %s, n %d, element %zu", t, two + 1, is_packed ? "packed" : "dense", n, i);
					break;
				}
			}
			free(before); free(after); free(data);
		}
		free(update);
	}
	free(a); free(ap); free(ab); free(x); free(y); free(y2); free(vx); free(vy);
}

static void test_triangular_vector(char t, enum CBLAS_ORDER order, enum CBLAS_UPLO uplo, enum CBLAS_TRANSPOSE trans, enum CBLAS_DIAG diag, int n, int incx)
{
	const int ld = n + 2, k = n > 3 ? 3 : n - 1, band_ld = k + 2;
	const int kl = uplo == CblasLower ? k : 0, ku = uplo == CblasUpper ? k : 0;
	const size_t sx = (size_t) n * abs(incx) + 1;
	void *x = random_numbers(t, sx), *x2 = copy_of(t, x, sx);
	Number *vx = vector(t, x, n, incx);

	for (enum Storage storage = DENSE; storage <= BANDED; storage++) {
		void *a = random_numbers(t, storage == DENSE ? (size_t) ld * n : storage == PACKED ? (size_t) n * (n + 1) / 2 : (size_t) band_ld * n);
		/* small elements beside the diagonal keep the solution in the range of the numbers it is made from */
		for (int i = 0; i < n; i++) {
			for (int j = 0; j < n; j++) {
				if (uplo == CblasUpper ? i > j : i < j)
					continue;
				const ptrdiff_t at = storage == DENSE ? place(order, i, j, ld) : storage == PACKED ? packed_place(order, uplo, n, i, j)
					: band_place(order, kl, ku, i, j, band_ld);
				if (at >= 0)
					put(t, a, at, i == j ? 2 + get(t, a, at) / 2 : get(t, a, at) / n);
			}
		}
		Number *full = expand(t, a, order, storage, TRIANGULAR, uplo, diag == CblasUnit, n, n, kl, ku, storage == BANDED ? band_ld : ld);
		Number *turned = turn(full, trans, n, n), *want = product(turned, vx, n, n, 1);
		for (int solve = 0; solve < 2; solve++) {
			/* solving the product gives x again */
			if (!solve)
				memcpy(x, x2, sx * size_of(t));
			else
				for (int i = 0; i < n; i++)
					put(t, x, step(i, n, incx), want[i]);
#define TRIANGLE(dense_name, packed_name, band_name) \
			if (storage == DENSE) \
				PICK(t, cblas_s##dense_name(order, uplo, trans, diag, n, a, ld, x, incx), cblas_d##dense_name(order, uplo, trans, diag, n, a, ld, x, incx), \
					cblas_c##dense_name(order, uplo, trans, diag, n, a, ld, x, incx), cblas_z##dense_name(order, uplo, trans, diag, n, a, ld, x, incx)) \
			else if (storage == PACKED) \
				PICK(t, cblas_s##packed_name(order, uplo, trans, diag, n, a, x, incx), cblas_d##packed_name(order, uplo, trans, diag, n, a, x, incx), \
					cblas_c##packed_name(order, uplo, trans, diag, n, a, x, incx), cblas_z##packed_name(order, uplo, trans, diag, n, a, x, incx)) \
			else \
				PICK(t, cblas_s##band_name(order, uplo, trans, diag, n, k, a, band_ld, x, incx), cblas_d##band_name(order, uplo, trans, diag, n, k, a, band_ld, x, incx), \
					cblas_c##band_name(order, uplo, trans, diag, n, k, a, band_ld, x, incx), cblas_z##band_name(order, uplo, trans, diag, n, k, a, band_ld, x, incx));
			if (!solve) {
				TRIANGLE(trmv, tpmv, tbmv)
			} else {
				TRIANGLE(trsv, tpsv, tbsv)
			}
			check_vector(t, solve ? "trsv/tpsv/tbsv" : "trmv/tpmv/tbmv", x, x2, n, incx, solve ? vx : want, 1, 0, 2 * n + 8);
		}
		free(a); free(full); free(turned); free(want);
	}
	free(x); free(x2); free(vx);
}

/* ---- level 3 ---- */

static void test_products(char t, enum CBLAS_ORDER order, enum CBLAS_TRANSPOSE ta, enum CBLAS_TRANSPOSE tb, int m, int n, int k)
{
	const int am = ta == CblasNoTrans ? m : k, an = ta == CblasNoTrans ? k : m, bm = tb == CblasNoTrans ? k : n, bn = tb == CblasNoTrans ? n : k;
	const int row = order == CblasRowMajor, lda = (row ? an : am) + 1, ldb = (row ? bn : bm) + 2, ldc = (row ? n : m) + 3;
	const size_t elements = (size_t) ldc * (row ? m : n);
	void *a = random_numbers(t, (size_t) lda * (row ? am : an)), *b = random_numbers(t, (size_t) ldb * (row ? bm : bn));
	void *c = random_numbers(t, elements), *old = copy_of(t, c, elements);
	Number *fa = expand(t, a, order, DENSE, PLAIN, CblasUpper, 0, am, an, 0, 0, lda), *fb = expand(t, b, order, DENSE, PLAIN, CblasUpper, 0, bm, bn, 0, 0, ldb);
	Number *oa = turn(fa, ta, m, k), *ob = turn(fb, tb, k, n), *want = product(oa, ob, m, k, n);

	for (int zero = 0; zero < 2; zero++) {
		const Number alpha = zero ? 1 : 0.5 - 1.25 * I, beta = zero ? 0 : -0.75 + 0.5 * I; SCALAR(alpha); SCALAR(beta);
		memcpy(c, old, elements * size_of(t));
		PICK(t, cblas_sgemm(order, ta, tb, m, n, k, s_alpha, a, lda, b, ldb, s_beta, c, ldc), cblas_dgemm(order, ta, tb, m, n, k, d_alpha, a, lda, b, ldb, d_beta, c, ldc),
			cblas_cgemm(order, ta, tb, m, n, k, c_alpha, a, lda, b, ldb, c_beta, c, ldc), cblas_zgemm(order, ta, tb, m, n, k, z_alpha, a, lda, b, ldb, z_beta, c, ldc));
		check_matrix(t, "gemm", c, old, order, 0, m, n, ldc, want, is_complex(t) ? alpha : creal(alpha), is_complex(t) ? beta : creal(beta), k + 3);
	}
	free(a); free(b); free(c); free(old); free(fa); free(fb); free(oa); free(ob); free(want);
}

static void test_symmetric_matrices(char t, int hermitian, enum CBLAS_ORDER order, enum CBLAS_UPLO uplo, enum CBLAS_SIDE side, int m, int n)
{
	const int row = order == CblasRowMajor, na = side == CblasLeft ? m : n, lda = na + 1, ldb = (row ? n : m) + 1, ldc = (row ? n : m) + 2;
	const size_t elements = (size_t) ldc * (row ? m : n);
	void *a = random_numbers(t, (size_t) lda * na), *b = random_numbers(t, (size_t) ldb * (row ? m : n)), *c = random_numbers(t, elements), *old = copy_of(t, c, elements);
	Number *fa = expand(t, a, order, DENSE, hermitian ? HERMITIAN : SYMMETRIC, uplo, 0, na, na, 0, 0, lda);
	Number *fb = expand(t, b, order, DENSE, PLAIN, CblasUpper, 0, m, n, 0, 0, ldb);
	Number *want = side == CblasLeft ? product(fa, fb, m, m, n) : product(fb, fa, m, n, n);
	const Number alpha = 0.5 - 1.25 * I, beta = -0.75 + 0.5 * I; SCALAR(alpha); SCALAR(beta);
	const Number al = is_complex(t) ? alpha : creal(alpha), be = is_complex(t) ? beta : creal(beta);
	PICK(t, cblas_ssymm(order, side, uplo, m, n, s_alpha, a, lda, b, ldb, s_beta, c, ldc), cblas_dsymm(order, side, uplo, m, n, d_alpha, a, lda, b, ldb, d_beta, c, ldc),
		(hermitian ? cblas_chemm : cblas_csymm)(order, side, uplo, m, n, c_alpha, a, lda, b, ldb, c_beta, c, ldc),
		(hermitian ? cblas_zhemm : cblas_zsymm)(order, side, uplo, m, n, z_alpha, a, lda, b, ldb, z_beta, c, ldc));
	check_matrix(t, hermitian ? "hemm" : "symm", c, old, order, 0, m, n, ldc, want, al, be, na + 3);
	free(a); free(b); free(c); free(old); free(fa); free(fb); free(want);
}

static void test_rank_updates(char t, int hermitian, enum CBLAS_ORDER order, enum CBLAS_UPLO uplo, int transposed, int n, int k)
{
	const enum CBLAS_TRANSPOSE trans = !transposed ? CblasNoTrans : hermitian ? CblasConjTrans : CblasTrans;
	const int row = order == CblasRowMajor, am = transposed ? k : n, an = transposed ? n : k, lda = (row ? an : am) + 1, ldc = n + 2;
	const size_t elements = (size_t) ldc * n;
	void *a = random_numbers(t, (size_t) lda * (row ? am : an)), *b = random_numbers(t, (size_t) lda * (row ? am : an)), *c = random_numbers(t, elements);
	/* the diagonal of a Hermitian matrix is real */
	for (int i = 0; hermitian && i < n; i++)
		put(t, c, (ptrdiff_t) i * (ldc + 1), creal(get(t, c, (ptrdiff_t) i * (ldc + 1))));
	void *old = copy_of(t, c, elements);
	Number *fa = expand(t, a, order, DENSE, PLAIN, CblasUpper, 0, am, an, 0, 0, lda), *fb = expand(t, b, order, DENSE, PLAIN, CblasUpper, 0, am, an, 0, 0, lda);
	Number *oa = turn(fa, trans, n, k), *ob = turn(fb, trans, n, k);
	const Number alpha = 0.5 - 1.25 * I, beta = hermitian ? -0.75 : -0.75 + 0.5 * I; SCALAR(alpha); SCALAR(beta);
	const Number al = is_complex(t) ? alpha : creal(alpha), be = is_complex(t) ? beta : creal(beta);

	for (int two = 0; two < 2; two++) {
		Number *want = calloc((size_t) n * n, sizeof(Number));
		const Number factor = hermitian && !two ? creal(alpha) : al;
		for (int i = 0; i < n; i++)
			for (int l = 0; l < k; l++)
				for (int j = 0; j < n; j++) {
					const Number ai = oa[(size_t) i * k + l], aj = op(oa[(size_t) j * k + l], hermitian);
					const Number bi = ob[(size_t) i * k + l], bj = op(ob[(size_t) j * k + l], hermitian);
					want[(size_t) i * n + j] += two ? factor * ai * bj + op(factor, hermitian) * bi * aj : factor * ai * aj;
				}
		memcpy(c, old, elements * size_of(t));
		if (!two && !hermitian)
			PICK(t, cblas_ssyrk(order, uplo, trans, n, k, s_alpha, a, lda, s_beta, c, ldc), cblas_dsyrk(order, uplo, trans, n, k, d_alpha, a, lda, d_beta, c, ldc),
				cblas_csyrk(order, uplo, trans, n, k, c_alpha, a, lda, c_beta, c, ldc), cblas_zsyrk(order, uplo, trans, n, k, z_alpha, a, lda, z_beta, c, ldc))
		else if (!hermitian)
			PICK(t, cblas_ssyr2k(order, uplo, trans, n, k, s_alpha, a, lda, b, lda, s_beta, c, ldc), cblas_dsyr2k(order, uplo, trans, n, k, d_alpha, a, lda, b, lda, d_beta, c, ldc),
				cblas_csyr2k(order, uplo, trans, n, k, c_alpha, a, lda, b, lda, c_beta, c, ldc), cblas_zsyr2k(order, uplo, trans, n, k, z_alpha, a, lda, b, lda, z_beta, c, ldc))
		else if (!two)
			PICK(t, , , cblas_cherk(order, uplo, trans, n, k, s_alpha, a, lda, s_beta, c, ldc), cblas_zherk(order, uplo, trans, n, k, d_alpha, a, lda, d_beta, c, ldc))
		else
			PICK(t, , , cblas_cher2k(order, uplo, trans, n, k, c_alpha, a, lda, b, lda, s_beta, c, ldc), cblas_zher2k(order, uplo, trans, n, k, z_alpha, a, lda, b, lda, d_beta, c, ldc));
		check_matrix(t, two ? hermitian ? "her2k" : "syr2k" : hermitian ? "herk" : "syrk", c, old, order, uplo, n, n, ldc, want, 1, be, 4 * k + 3);
		free(want);
	}
	free(a); free(b); free(c); free(old); free(fa); free(fb); free(oa); free(ob);
}

static void test_triangular_matrices(char t, enum CBLAS_ORDER order, enum CBLAS_SIDE side, enum CBLAS_UPLO uplo, enum CBLAS_TRANSPOSE trans, enum CBLAS_DIAG diag, int m, int n)
{
	const int row = order == CblasRowMajor, na = side == CblasLeft ? m : n, lda = na + 1, ldb = (row ? n : m) + 2;
	const size_t elements = (size_t) ldb * (row ? m : n);
	void *a = random_numbers(t, (size_t) lda * na), *b = random_numbers(t, elements), *old = copy_of(t, b, elements);
	for (int i = 0; i < na; i++)
		for (int j = 0; j < na; j++)
			put(t, a, place(order, i, j, lda), i == j ? 2 + get(t, a, place(order, i, j, lda)) / 2 : get(t, a, place(order, i, j, lda)) / na);
	Number *fa = expand(t, a, order, DENSE, TRIANGULAR, uplo, diag == CblasUnit, na, na, 0, 0, lda), *oa = turn(fa, trans, na, na);
	Number *fb = expand(t, b, order, DENSE, PLAIN, CblasUpper, 0, m, n, 0, 0, ldb);
	Number *want = side == CblasLeft ? product(oa, fb, m, m, n) : product(fb, oa, m, n, n);
	const Number alpha = 0.5 - 1.25 * I; SCALAR(alpha);
	const Number al = is_complex(t) ? alpha : creal(alpha);
	PICK(t, cblas_strmm(order, side, uplo, trans, diag, m, n, s_alpha, a, lda, b, ldb), cblas_dtrmm(order, side, uplo, trans, diag, m, n, d_alpha, a, lda, b, ldb),
		cblas_ctrmm(order, side, uplo, trans, diag, m, n, c_alpha, a, lda, b, ldb), cblas_ztrmm(order, side, uplo, trans, diag, m, n, z_alpha, a, lda, b, ldb));
	check_matrix(t, "trmm", b, old, order, 0, m, n, ldb, want, al, 0, 2 * na + 4);

	/* op(A) * X = alpha * B, with B = op(A) * the old one */
	for (int i = 0; i < m; i++)
		for (int j = 0; j < n; j++)
			put(t, b, place(order, i, j, ldb), want[(size_t) i * n + j]);
	PICK(t, cblas_strsm(order, side, uplo, trans, diag, m, n, s_alpha, a, lda, b, ldb), cblas_dtrsm(order, side, uplo, trans, diag, m, n, d_alpha, a, lda, b, ldb),
		cblas_ctrsm(order, side, uplo, trans, diag, m, n, c_alpha, a, lda, b, ldb), cblas_ztrsm(order, side, uplo, trans, diag, m, n, z_alpha, a, lda, b, ldb));
	check_matrix(t, "trsm", b, old, order, 0, m, n, ldb, fb, al, 0, 4 * na + 8);
	free(a); free(b); free(old); free(fa); free(oa); free(fb); free(want);
}

static void test_geadd(void)
{
	for EACH(o, orders) for (int ta = 0; ta < 2; ta++) for (int tb = 0; tb < 2; tb++) for (int zero = 0; zero < 3; zero++) {
		const enum CBLAS_ORDER order = orders[o_i];
		const int m = 5, n = 3, row = order == CblasRowMajor, ldc = 7;
		double *a = random_numbers('d', 49), *b = random_numbers('d', 49), *c = random_numbers('d', 49), *old = copy_of('d', c, 49);
		const double alpha = zero == 1 ? 0 : 1.5, beta = zero == 2 ? 0 : -0.5;
		Number want[15];
		for (int i = 0; i < m; i++)
			for (int j = 0; j < n; j++)
				want[i * n + j] = alpha * a[place(order, ta ? j : i, ta ? i : j, 7)] + beta * b[place(order, tb ? j : i, tb ? i : j, 7)];
		/* a matrix with a zero factor is not read */
		if (zero)
			memset(zero == 1 ? a : b, 0xff, 49 * sizeof(double));
		appleblas_dgeadd(order, ta ? CblasTrans : CblasNoTrans, tb ? CblasTrans : CblasNoTrans, m, n, alpha, a, 7, beta, b, 7, c, ldc);
		check_matrix('d', "geadd", c, old, order, 0, m, n, ldc, want, 1, 0, 4);
		(void) row;
		free(a); free(b); free(c); free(old);
	}
}

static void all_checks(void)
{
	static const int strides[][2] = { { 1, 1 }, { 2, 3 }, { -1, 2 }, { 1, -2 }, { -3, -1 } };
	static const int lengths[] = { 0, 1, 2, 7, 33, 1000 };
	random_state = 1;
	test_rotations();
	test_geadd();
	for (const char *t = types; *t; t++) {
		for EACH(s, strides) {
			const int incx = strides[s_i][0], incy = strides[s_i][1];
			for EACH(l, lengths)
				test_level1(*t, lengths[l_i], incx, incy);
			for EACH(o, orders) {
				for EACH(tr, transposes) {
					test_general_vector(*t, orders[o_i], transposes[tr_i], 9, 5, incx, incy);
					test_general_vector(*t, orders[o_i], transposes[tr_i], 23, 42, incx, incy);
					for EACH(u, triangles) for EACH(d, diagonals) {
						test_triangular_vector(*t, orders[o_i], triangles[u_i], transposes[tr_i], diagonals[d_i], 6, incx);
						test_triangular_vector(*t, orders[o_i], triangles[u_i], transposes[tr_i], diagonals[d_i], 71, incx);
					}
				}
				for EACH(u, triangles) {
					test_symmetric_vector(*t, orders[o_i], triangles[u_i], 7, incx, incy);
					test_symmetric_vector(*t, orders[o_i], triangles[u_i], 45, incx, incy);
				}
			}
		}
		for EACH(o, orders) {
			const enum CBLAS_ORDER order = orders[o_i];
			for EACH(ta, transposes) for EACH(tb, transposes) {
				test_products(*t, order, transposes[ta_i], transposes[tb_i], 3, 5, 4);
				test_products(*t, order, transposes[ta_i], transposes[tb_i], 47, 29, 38);
			}
			for EACH(u, triangles) {
				for EACH(s, sides) {
					for (int hermitian = 0; hermitian <= is_complex(*t); hermitian++) {
						test_symmetric_matrices(*t, hermitian, order, triangles[u_i], sides[s_i], 5, 7);
						test_symmetric_matrices(*t, hermitian, order, triangles[u_i], sides[s_i], 41, 35);
					}
					for EACH(tr, transposes) for EACH(d, diagonals) {
						test_triangular_matrices(*t, order, sides[s_i], triangles[u_i], transposes[tr_i], diagonals[d_i], 4, 6);
						test_triangular_matrices(*t, order, sides[s_i], triangles[u_i], transposes[tr_i], diagonals[d_i], 37, 31);
					}
				}
				for (int hermitian = 0; hermitian <= is_complex(*t); hermitian++) for (int transposed = 0; transposed < 2; transposed++) {
					test_rank_updates(*t, hermitian, order, triangles[u_i], transposed, 6, 4);
					test_rank_updates(*t, hermitian, order, triangles[u_i], transposed, 43, 27);
				}
			}
			/* large enough for several threads and for more than one block */
			test_products(*t, order, CblasNoTrans, CblasTrans, 310, 290, 330);
			test_general_vector(*t, order, CblasNoTrans, 410, 390, 1, 1);
			test_general_vector(*t, order, CblasTrans, 410, 390, 1, 1);
			test_triangular_vector(*t, order, CblasUpper, CblasNoTrans, CblasNonUnit, 400, 1);
			test_triangular_vector(*t, order, CblasLower, CblasTrans, CblasNonUnit, 400, 1);
			test_symmetric_vector(*t, order, CblasUpper, 400, 1, 1);
			test_symmetric_vector(*t, order, CblasLower, 400, 1, 1);
			test_symmetric_matrices(*t, 0, order, CblasLower, CblasLeft, 210, 200);
			test_rank_updates(*t, 0, order, CblasUpper, 0, 210, 190);
			test_rank_updates(*t, is_complex(*t), order, CblasLower, 1, 210, 190);
			test_triangular_matrices(*t, order, CblasLeft, CblasUpper, CblasNoTrans, CblasNonUnit, 210, 200);
			test_triangular_matrices(*t, order, CblasRight, CblasLower, CblasTrans, CblasNonUnit, 210, 200);
		}
		test_level1(*t, 100000, 1, 1);
	}
}

int main(void)
{
	with_each_kernel(all_checks);
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	puts("PASS");
	return 0;
}
