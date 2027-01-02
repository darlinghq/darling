/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * License: GPL-3.0-or-later
 */

/* The drivers and factorizations of Accelerate's LAPACK that programs use most, in all four types and through both
   interfaces (dgesv_ and dgesv$NEWLAPACK). The results are checked by what they have to satisfy: A * X = B, the
   factors make up A, vectors are orthonormal. */

#include "accelerate_linear_algebra.h"

#include <dlfcn.h>

static const char *interface;
static char routine_name[40];

/* All arguments are addresses, and the routines that are called here return nothing of interest */
#pragma clang diagnostic ignored "-Wdeprecated-non-prototype"
typedef void Routine();

static Routine *find(const char *real_name, const char *complex_name, char type)
{
	char name[40];
	const char *base = is_complex(type) ? complex_name : real_name;
	snprintf(name, sizeof(name), "%c%s%s", type, base, interface);
	strcpy(routine_name, name);
	Routine *routine = (Routine *) dlsym(RTLD_DEFAULT, name);
	if (!routine) {
		printf("FAIL: no %s\n", name);
		exit(1);
	}
	return routine;
}
#define ROUTINE(name) find(name, name, t)

static Number *numbers(char t, const void *data, int rows, int columns, int ld)
{
	Number *out = malloc(((size_t) rows * columns + 1) * sizeof(Number));
	for (int i = 0; i < rows; i++)
		for (int j = 0; j < columns; j++)
			out[(size_t) i * columns + j] = get(t, data, (ptrdiff_t) j * ld + i);
	return out;
}

/* a * b; conj_a: the conjugate transpose of a, whose rows and columns are then given the other way round */
static Number *multiply(const Number *a, int conj_a, const Number *b, int conj_b, int rows, int inner, int columns)
{
	Number *out = calloc((size_t) rows * columns + 1, sizeof(Number));
	for (int i = 0; i < rows; i++)
		for (int k = 0; k < inner; k++)
			for (int j = 0; j < columns; j++)
				out[(size_t) i * columns + j] += (conj_a ? conj(a[(size_t) k * rows + i]) : a[(size_t) i * inner + k])
					* (conj_b ? conj(b[(size_t) j * inner + k]) : b[(size_t) k * columns + j]);
	return out;
}

static double distance(const Number *a, const Number *b, size_t count)
{
	double largest = 0;
	for (size_t i = 0; i < count; i++) {
		const double here = cabs(a[i] - (b ? b[i] : 0));
		if (!(here <= largest))
			largest = here;
	}
	return largest;
}

static double from_identity(const Number *a, int n)
{
	double largest = 0;
	for (int i = 0; i < n * n; i++) {
		const double here = cabs(a[i] - (i % (n + 1) == 0));
		if (!(here <= largest))
			largest = here;
	}
	return largest;
}

#define CLOSE(value, what) do { const double v_ = value; CHECK(v_ <= limit, "%s, %s: off by %g, limit %g, n %d", routine_name, what, v_, limit, n); } while (0)
#define SUCCEEDED() CHECK(info == 0, "%s: info %d, n %d", routine_name, info, n)

/* A work array of the size that a query with lwork -1 gives */
static void *work_space(char t, const void *answer, int *lwork)
{
	*lwork = (int) creal(get(t, answer, 0));
	CHECK(*lwork > 0, "%s: work size %d", routine_name, *lwork);
	return calloc(*lwork + 1, size_of(t));
}

static void test_solvers(char t, int n)
{
	const double limit = 60 * n * epsilon(t);
	int lda = n + 2, ldb = n + 1, nrhs = 3, info = -99, lwork = -1;
	double answer[2];
	int *pivots = calloc(n, sizeof(int));
	void *a = random_numbers(t, (size_t) lda * n), *b = random_numbers(t, (size_t) ldb * nrhs);
	for (int i = 0; i < n; i++)
		put(t, a, (ptrdiff_t) i * (lda + 1), get(t, a, (ptrdiff_t) i * (lda + 1)) + 4 + n / 4);
	Number *full = numbers(t, a, n, n, lda), *right = numbers(t, b, n, nrhs, ldb);

	void *factors = copy_of(t, a, (size_t) lda * n);
	ROUTINE("gesv")(&n, &nrhs, factors, &lda, pivots, b, &ldb, &info);
	SUCCEEDED();
	Number *x = numbers(t, b, n, nrhs, ldb), *ax = multiply(full, 0, x, 0, n, n, nrhs);
	CLOSE(distance(ax, right, (size_t) n * nrhs), "A * X");
	free(x); free(ax); free(factors);

	/* the inverse, from the factors */
	factors = copy_of(t, a, (size_t) lda * n);
	ROUTINE("getrf")(&n, &n, factors, &lda, pivots, &info);
	SUCCEEDED();
	ROUTINE("getri")(&n, factors, &lda, pivots, answer, &lwork, &info);
	SUCCEEDED();
	void *work = work_space(t, answer, &lwork);
	ROUTINE("getri")(&n, factors, &lda, pivots, work, &lwork, &info);
	SUCCEEDED();
	Number *inverse = numbers(t, factors, n, n, lda), *identity = multiply(full, 0, inverse, 0, n, n, n);
	CLOSE(from_identity(identity, n), "A * inverse");
	free(factors); free(work); free(inverse); free(identity);

	/* the Cholesky factor of A^H * A, and the system that is solved with it */
	Number *square = multiply(full, 1, full, 0, n, n, n);
	for (int lower = 0; lower < 2; lower++) {
		const char *uplo = lower ? "L" : "U";
		factors = malloc(size_of(t) * n * n);
		double largest = 0;
		for (int i = 0; i < n * n; i++) {
			put(t, factors, (ptrdiff_t) (i % n) * n + i / n, square[i]);
			largest = fmax(largest, cabs(square[i]));
		}
		ROUTINE("potrf")(uplo, &n, factors, &n, &info);
		SUCCEEDED();
		for (int i = 0; i < n; i++)
			for (int j = 0; j < n; j++)
				if (lower ? j > i : i > j)
					put(t, factors, (ptrdiff_t) j * n + i, 0);
		Number *factor = numbers(t, factors, n, n, n), *back = multiply(factor, !lower, factor, lower, n, n, n);
		CLOSE(distance(back, square, (size_t) n * n) / largest, lower ? "L * L^H" : "U^H * U");
		free(factor); free(back); free(factors);
	}
	free(square); free(a); free(b); free(full); free(right); free(pivots);
}

/* The QR factorization, and the least squares problem that is solved with it */
static void test_least_squares(char t, int m, int n)
{
	const double limit = 80 * m * epsilon(t);
	int lda = m + 1, nrhs = 2, info = -99, lwork = -1;
	double answer[2];
	void *a = random_numbers(t, (size_t) lda * n), *tau = calloc(n, size_of(t)), *factors = copy_of(t, a, (size_t) lda * n);
	Number *full = numbers(t, a, m, n, lda);

	ROUTINE("geqrf")(&m, &n, factors, &lda, tau, answer, &lwork, &info);
	void *work = work_space(t, answer, &lwork);
	ROUTINE("geqrf")(&m, &n, factors, &lda, tau, work, &lwork, &info);
	SUCCEEDED();
	free(work);
	Number *r = calloc((size_t) n * n, sizeof(Number));
	for (int i = 0; i < n; i++)
		for (int j = i; j < n; j++)
			r[(size_t) i * n + j] = get(t, factors, (ptrdiff_t) j * lda + i);
	lwork = -1;
	find("orgqr", "ungqr", t)(&m, &n, &n, factors, &lda, tau, answer, &lwork, &info);
	work = work_space(t, answer, &lwork);
	find("orgqr", "ungqr", t)(&m, &n, &n, factors, &lda, tau, work, &lwork, &info);
	SUCCEEDED();
	free(work);
	Number *q = numbers(t, factors, m, n, lda), *product = multiply(q, 0, r, 0, m, n, n), *identity = multiply(q, 1, q, 0, n, m, n);
	CLOSE(distance(product, full, (size_t) m * n), "Q * R");
	CLOSE(from_identity(identity, n), "Q^H * Q");
	free(q); free(r); free(product); free(identity); free(factors);

	/* the residual is orthogonal to the columns of A */
	void *b = random_numbers(t, (size_t) lda * nrhs);
	Number *right = numbers(t, b, m, nrhs, lda);
	lwork = -1;
	factors = copy_of(t, a, (size_t) lda * n);
	ROUTINE("gels")("N", &m, &n, &nrhs, factors, &lda, b, &lda, answer, &lwork, &info);
	work = work_space(t, answer, &lwork);
	ROUTINE("gels")("N", &m, &n, &nrhs, factors, &lda, b, &lda, work, &lwork, &info);
	SUCCEEDED();
	Number *x = numbers(t, b, n, nrhs, lda), *ax = multiply(full, 0, x, 0, m, n, nrhs);
	for (int i = 0; i < m * nrhs; i++)
		ax[i] -= right[i];
	Number *zero = multiply(full, 1, ax, 0, n, m, nrhs);
	CLOSE(distance(zero, NULL, (size_t) n * nrhs), "A^H * (A * X - B)");
	free(work); free(x); free(ax); free(zero); free(b); free(right); free(factors); free(tau); free(a); free(full);
}

static void test_eigenvalues(char t, int n)
{
	const double limit = 100 * n * epsilon(t);
	const char real_type = is_double(t) ? 'd' : 's';
	int lda = n + 1, info = -99, lwork = -1;
	double answer[2];
	void *a = random_numbers(t, (size_t) lda * n), *w = calloc(n, 8), *real_work = calloc(4 * n + 1, 8);
	for (int i = 0; i < n; i++)
		put(t, a, (ptrdiff_t) i * (lda + 1), creal(get(t, a, (ptrdiff_t) i * (lda + 1))));
	for (int lower = 0; lower < 2; lower++) {
		const char *uplo = lower ? "L" : "U";
		void *vectors = copy_of(t, a, (size_t) lda * n);
		Number *full = numbers(t, a, n, n, lda);
		for (int i = 0; i < n; i++)
			for (int j = 0; j < i; j++)
				if (lower)
					full[(size_t) j * n + i] = conj(full[(size_t) i * n + j]);
				else
					full[(size_t) i * n + j] = conj(full[(size_t) j * n + i]);
		lwork = -1;
		Routine *routine = find("syev", "heev", t);
		/* the last but one argument is for the complex types only */
		if (is_complex(t))
			routine("V", uplo, &n, vectors, &lda, w, answer, &lwork, real_work, &info);
		else
			routine("V", uplo, &n, vectors, &lda, w, answer, &lwork, &info);
		void *work = work_space(t, answer, &lwork);
		if (is_complex(t))
			routine("V", uplo, &n, vectors, &lda, w, work, &lwork, real_work, &info);
		else
			routine("V", uplo, &n, vectors, &lda, w, work, &lwork, &info);
		SUCCEEDED();
		Number *v = numbers(t, vectors, n, n, lda), *av = multiply(full, 0, v, 0, n, n, n), *identity = multiply(v, 1, v, 0, n, n, n);
		for (int i = 0; i < n; i++) {
			CHECK(!i || creal(get(real_type, w, i)) >= creal(get(real_type, w, i - 1)), "%s: order of the eigenvalues", routine_name);
			for (int j = 0; j < n; j++)
				av[(size_t) i * n + j] -= v[(size_t) i * n + j] * get(real_type, w, j);
		}
		CLOSE(distance(av, NULL, (size_t) n * n), "A * V - V * W");
		CLOSE(from_identity(identity, n), "V^H * V");
		free(work); free(v); free(av); free(identity); free(full); free(vectors);
	}

	/* not symmetric: complex eigenvalues */
	Number *full = numbers(t, a, n, n, lda), *values = calloc(n, sizeof(Number)), *v = calloc((size_t) n * n, sizeof(Number));
	void *destroyed = copy_of(t, a, (size_t) lda * n), *right = calloc((size_t) n * n + 1, size_of(t)), *wi = calloc(n, 8), *wr = calloc(n, 16);
	int one = 1;
	lwork = -1;
	Routine *routine = ROUTINE("geev");
	if (is_complex(t))
		routine("N", "V", &n, destroyed, &lda, wr, NULL, &one, right, &n, answer, &lwork, real_work, &info);
	else
		routine("N", "V", &n, destroyed, &lda, wr, wi, NULL, &one, right, &n, answer, &lwork, &info);
	void *work = work_space(t, answer, &lwork);
	if (is_complex(t))
		routine("N", "V", &n, destroyed, &lda, wr, NULL, &one, right, &n, work, &lwork, real_work, &info);
	else
		routine("N", "V", &n, destroyed, &lda, wr, wi, NULL, &one, right, &n, work, &lwork, &info);
	SUCCEEDED();
	for (int j = 0; j < n; j++) {
		values[j] = is_complex(t) ? get(t, wr, j) : creal(get(t, wr, j)) + I * creal(get(t, wi, j));
		for (int i = 0; i < n; i++) {
			const Number here = get(t, right, (ptrdiff_t) j * n + i);
			if (is_complex(t) || cimag(values[j]) == 0)
				v[(size_t) i * n + j] = here;
			else if (cimag(values[j]) > 0) {
				/* a pair of columns is the real and imaginary part of a pair of vectors */
				const Number imaginary = get(t, right, (ptrdiff_t) (j + 1) * n + i);
				v[(size_t) i * n + j] = here + I * imaginary;
				v[(size_t) i * n + j + 1] = here - I * imaginary;
			}
		}
	}
	Number *av = multiply(full, 0, v, 0, n, n, n);
	for (int i = 0; i < n * n; i++)
		av[i] -= v[i] * values[i % n];
	CLOSE(distance(av, NULL, (size_t) n * n), "A * V - V * W");
	free(av); free(v); free(values); free(full); free(work); free(destroyed); free(right); free(wi); free(wr);
	free(a); free(w); free(real_work);
}

static void test_singular_values(char t, int m, int n)
{
	const double limit = 100 * (m + n) * epsilon(t);
	const char real_type = is_double(t) ? 'd' : 's';
	const int k = m < n ? m : n;
	int lda = m + 1, ldv = k, info = -99;
	double answer[2];
	void *a = random_numbers(t, (size_t) lda * n);
	Number *full = numbers(t, a, m, n, lda), *singular[2];
	void *real_work = calloc((size_t) k * (7 * k + 7) + 2 * (m + n) * k + 1, 8);
	int *integer_work = calloc(8 * k, sizeof(int));

	for (int divide = 0; divide < 2; divide++) {
		void *s = calloc(k, 8), *u = calloc((size_t) m * k, size_of(t)), *vt = calloc((size_t) k * n, size_of(t)), *work = answer;
		Routine *routine = ROUTINE(divide ? "gesdd" : "gesvd");
		int lwork = -1;
		for (int query = 1; query >= 0; query--) {
			void *destroyed = copy_of(t, a, (size_t) lda * n);
			if (divide && is_complex(t))
				routine("S", &m, &n, destroyed, &lda, s, u, &m, vt, &ldv, work, &lwork, real_work, integer_work, &info);
			else if (divide)
				routine("S", &m, &n, destroyed, &lda, s, u, &m, vt, &ldv, work, &lwork, integer_work, &info);
			else if (is_complex(t))
				routine("S", "S", &m, &n, destroyed, &lda, s, u, &m, vt, &ldv, work, &lwork, real_work, &info);
			else
				routine("S", "S", &m, &n, destroyed, &lda, s, u, &m, vt, &ldv, work, &lwork, &info);
			SUCCEEDED();
			free(destroyed);
			if (query)
				work = work_space(t, answer, &lwork);
		}
		free(work);
		Number *left = numbers(t, u, m, k, m), *right = numbers(t, vt, k, n, k);
		Number *identity = multiply(left, 1, left, 0, k, m, k), *identity2 = multiply(right, 0, right, 1, k, n, k);
		singular[divide] = numbers(real_type, s, k, 1, k);
		for (int i = 0; i < m * k; i++)
			left[i] *= singular[divide][i % k];
		Number *back = multiply(left, 0, right, 0, m, k, n);
		CLOSE(distance(back, full, (size_t) m * n), "U * S * V^H");
		CLOSE(from_identity(identity, k), "U^H * U");
		CLOSE(from_identity(identity2, k), "V^H * V");
		for (int i = 0; i < k; i++)
			CHECK(creal(singular[divide][i]) >= (i + 1 < k ? creal(singular[divide][i + 1]) : 0), "%s: order of the singular values", routine_name);
		free(left); free(right); free(identity); free(identity2); free(back); free(s); free(u); free(vt);
	}
	CLOSE(distance(singular[0], singular[1], k), "the values of gesvd");
	free(singular[0]); free(singular[1]); free(a); free(full); free(real_work); free(integer_work);
}

/* INFO is -i when argument i is wrong, and positive when the matrix is */
static void test_wrong_arguments(char t)
{
	int n = 2, one = 1, minus = -1, info = 0, pivots[2], size = 64;
	double a[8] = { 0 }, b[8] = { 0 }, work[128], w[2], more[64];
#define GIVES(expected, routine, ...) \
	do { routine(__VA_ARGS__, &info); CHECK(info == expected, "%s: info %d, not %d", routine_name, info, expected); } while (0)
	Routine *routine = ROUTINE("gesv");
	GIVES(-1, routine, &minus, &one, a, &n, pivots, b, &n);
	GIVES(-2, routine, &n, &minus, a, &n, pivots, b, &n);
	GIVES(-4, routine, &n, &one, a, &one, pivots, b, &n);
	GIVES(-7, routine, &n, &one, a, &n, pivots, b, &one);
	GIVES(1, routine, &n, &one, a, &n, pivots, b, &n);
	routine = ROUTINE("getrf");
	GIVES(-1, routine, &minus, &n, a, &n, pivots);
	GIVES(-4, routine, &n, &n, a, &one, pivots);
	routine = ROUTINE("potrf");
	GIVES(-1, routine, "X", &n, a, &n);
	GIVES(-4, routine, "U", &n, a, &one);
	GIVES(1, routine, "U", &n, a, &n);
	routine = ROUTINE("geqrf");
	GIVES(-2, routine, &n, &minus, a, &n, w, work, &size);
	GIVES(-7, routine, &n, &n, a, &n, w, work, &one);
	routine = ROUTINE("gels");
	GIVES(-1, routine, "X", &n, &n, &one, a, &n, b, &n, work, &size);
	GIVES(-8, routine, "N", &n, &n, &one, a, &n, b, &one, work, &size);
	routine = find("syev", "heev", t);
	if (is_complex(t)) {
		GIVES(-1, routine, "X", "U", &n, a, &n, w, work, &size, more);
		GIVES(-8, routine, "V", "U", &n, a, &n, w, work, &one, more);
	} else {
		GIVES(-1, routine, "X", "U", &n, a, &n, w, work, &size);
		GIVES(-8, routine, "V", "U", &n, a, &n, w, work, &one);
	}
}

static void all_checks(void)
{
	static const char *const interfaces[] = { "_", "$NEWLAPACK" };
	random_state = 1;
	for (int i = 0; i < 2; i++) {
		interface = interfaces[i];
		for (const char *t = types; *t; t++) {
			static const int sizes[] = { 1, 2, 5, 40, 150 };
			for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
				const int n = sizes[s];
				test_solvers(*t, n);
				test_least_squares(*t, n + n / 2, n);
				test_eigenvalues(*t, n);
				test_singular_values(*t, n, n);
				test_singular_values(*t, n + 3, n);
				test_singular_values(*t, n, 2 * n);
			}
		}
	}
}

int main(void)
{
	static const char *const interfaces[] = { "_", "$NEWLAPACK" };
	for (int i = 0; i < 2; i++) {
		interface = interfaces[i];
		for (const char *t = types; *t; t++)
			test_wrong_arguments(*t);
	}
	with_each_kernel(all_checks);
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	puts("PASS");
	return 0;
}
