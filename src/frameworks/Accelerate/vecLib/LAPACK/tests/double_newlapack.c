/*
 * The double-precision BLAS and LAPACK functions that Freeform imports, under their $NEWLAPACK names.
 * Build on macOS 13.3 or later, or in Darling: clang double_newlapack.c -framework Accelerate -o double_newlapack
 */
#include <math.h>
#include <stdio.h>

extern double ddot(int, const double *, int, const double *, int) __asm__("_cblas_ddot$NEWLAPACK");
extern void daxpy(int, double, const double *, int, double *, int) __asm__("_cblas_daxpy$NEWLAPACK");
extern void dgemm(int, int, int, int, int, int, double, const double *, int, const double *, int, double, double *, int)
	__asm__("_cblas_dgemm$NEWLAPACK");
extern void dgetrf(const int *, const int *, double *, const int *, int *, int *) __asm__("_dgetrf$NEWLAPACK");
extern void dgetri(const int *, double *, const int *, const int *, double *, const int *, int *) __asm__("_dgetri$NEWLAPACK");
extern void dgtsv(const int *, const int *, double *, double *, double *, double *, const int *, int *) __asm__("_dgtsv$NEWLAPACK");
extern void dgels(const char *, const int *, const int *, const int *, double *, const int *, double *, const int *, double *,
                  const int *, int *) __asm__("_dgels$NEWLAPACK");

enum { RowMajor = 101, ColMajor = 102, NoTrans = 111, Trans = 112 };

static int failures;

static void expect(const char *name, const double *found, const double *expected, int count)
{
	for (int i = 0; i < count; ++i)
		if (!(fabs(found[i] - expected[i]) <= 1e-12)) {
			printf("FAIL %s: element %d is %.17g, not %.17g\n", name, i, found[i], expected[i]);
			failures++;
		}
}

static void expect_int(const char *name, int found, int expected)
{
	if (found != expected) {
		printf("FAIL %s is %d, not %d\n", name, found, expected);
		failures++;
	}
}

int main(void)
{
	int info, one = 1, two = 2, three = 3, query = -1, size = 64, pivots[3];
	double work[64];

	double x[] = {1, 2, 3}, y[] = {4, 5, 6}, dot[2];
	dot[0] = ddot(3, x, 1, y, 1);
	dot[1] = ddot(3, x, -1, y, 1);
	expect("ddot", dot, (double[]){32, 28}, 2);
	daxpy(2, 2, x, 2, y, -2);
	expect("daxpy", y, (double[]){10, 5, 8}, 3);

	/* op(A) is 2 x 3, op(B) is 3 x 2 */
	double a[] = {1, 2, 3, 4, 5, 6}, b[] = {1, 0, 2, 1, 0, 3}, c[] = {NAN, NAN, NAN, NAN};
	dgemm(RowMajor, NoTrans, NoTrans, 2, 2, 3, 1, a, 3, b, 2, 0, c, 2);
	expect("dgemm, rows", c, (double[]){5, 11, 14, 23}, 4);
	dgemm(ColMajor, NoTrans, NoTrans, 2, 2, 3, 1, a, 2, b, 3, -1, c, 2);
	expect("dgemm, columns", c, (double[]){6, 3, 2, -3}, 4);
	dgemm(RowMajor, Trans, Trans, 2, 2, 3, 2, a, 2, b, 3, 0, c, 2);
	expect("dgemm, transposed", c, (double[]){22, 32, 28, 40}, 4);

	dgemm(RowMajor, Trans, NoTrans, 2, 2, 3, 2, a, 2, b, 2, 0, c, 2);
	expect("dgemm, one transposed", c, (double[]){14, 36, 20, 44}, 4);
	double infinite = INFINITY, zero = 0, product = 0;
	dgemm(ColMajor, NoTrans, NoTrans, 1, 1, 1, 1, &infinite, 1, &zero, 1, 0, &product, 1);
	expect_int("infinity by zero is NaN", isnan(product) != 0, 1);

	double m[] = {0, 2, 4, 1, 1, 1, 2, 0, 1}; /* needs row swaps */
	dgetrf(&three, &three, m, &three, pivots, &info);
	expect_int("info of dgetrf", info, 0);
	expect_int("the first pivot", pivots[0], 3);
	dgetri(&three, m, &three, pivots, work, &query, &info);
	expect_int("info of the size query", info, 0);
	expect_int("the size is enough", work[0] >= 3 && work[0] <= 1000, 1);
	dgetri(&three, m, &three, pivots, work, &size, &info);
	expect_int("info of dgetri", info, 0);
	double unit[9], original[] = {0, 2, 4, 1, 1, 1, 2, 0, 1};
	dgemm(ColMajor, NoTrans, NoTrans, 3, 3, 3, 1, original, 3, m, 3, 0, unit, 3);
	expect("a matrix by its inverse", unit, (double[]){1, 0, 0, 0, 1, 0, 0, 0, 1}, 9);
	double singular[] = {1, 2, 2, 4};
	dgetrf(&two, &two, singular, &two, pivots, &info);
	expect_int("info of a singular matrix", info, 2);
	dgetri(&two, singular, &two, pivots, work, &size, &info);
	expect_int("info of its inverse", info, 2);

	double negative[] = {1, -2, 1, 1}, zeros[9] = {0};
	dgetrf(&two, &two, negative, &two, pivots, &info);
	expect_int("the pivot is the largest magnitude", pivots[0], 2);
	dgetrf(&three, &three, zeros, &three, pivots, &info);
	expect_int("info is the first zero pivot", info, 1);

	/* 1 2 0 | 5     x = 1, 2, 3; the first step swaps rows
	   3 4 5 | 26
	   0 6 7 | 33 */
	double lower[] = {3, 6}, diagonal[] = {1, 4, 7}, upper[] = {2, 5}, right[] = {5, 26, 33};
	dgtsv(&three, &one, lower, diagonal, upper, right, &three, &info);
	expect_int("info of dgtsv", info, 0);
	expect("dgtsv", right, (double[]){1, 2, 3}, 3);

	/* The line nearest to (1, 1), (2, 2), (3, 2): 2/3 + x/2, with a squared distance of 1/6. */
	double line[] = {1, 1, 1, 1, 2, 3}, points[] = {1, 2, 2};
	dgels("N", &three, &two, &one, line, &three, points, &three, work, &size, &info);
	expect_int("info of dgels", info, 0);
	points[2] *= points[2];
	expect("dgels", points, (double[]){2.0 / 3, 0.5, 1.0 / 6}, 3);
	/* The shortest solution of x + y + z = 3, x - y = 0. */
	double wide[] = {1, 1, 1, -1, 1, 0}, sums[] = {3, 0, NAN};
	dgels("N", &two, &three, &one, wide, &two, sums, &three, work, &size, &info);
	expect("dgels, wide", sums, (double[]){1, 1, 1}, 3);
	double tall[] = {1, 1, 1, 1, -1, 0}, same[] = {3, 0, NAN};
	dgels("T", &three, &two, &one, tall, &three, same, &three, work, &size, &info);
	expect("dgels, transposed", same, (double[]){1, 1, 1}, 3);

	double huge = 1e300, twice = 2e300;
	dgels("N", &one, &one, &one, &huge, &one, &twice, &one, work, &size, &info);
	expect("dgels, huge numbers", &twice, (double[]){2}, 1);
	double nan = NAN, number = 1;
	dgels("N", &one, &one, &one, &nan, &one, &number, &one, work, &size, &info);
	expect_int("dgels keeps NaN", isnan(number) != 0, 1);
	double column[] = {NAN, 0}, sides[] = {1, 0};
	dgels("N", &two, &one, &one, column, &two, sides, &two, work, &size, &info);
	expect_int("dgels keeps NaN before a zero", isnan(sides[0]) != 0, 1);

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
