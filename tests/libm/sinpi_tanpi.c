// __sinpi, __cospi and __tanpi (and the float forms) from <math.h> compute
// sin(pi*x), cos(pi*x) and tan(pi*x). Exact values at integers and halves
// follow the IEEE 754 sinPi/cosPi/tanPi rules, including the sign of zero and
// of the infinite tanPi results.
//   clang -o /tmp/libm-sinpi-tanpi tests/libm/sinpi_tanpi.c   (run inside Darling; any arch)
// Exits non-zero on failure.
#include <math.h>
#include <stdio.h>

static int fail;

static double (*volatile sinpi_d)(double) = __sinpi;
static double (*volatile cospi_d)(double) = __cospi;
static double (*volatile tanpi_d)(double) = __tanpi;
static float (*volatile sinpi_f)(float) = __sinpif;
static float (*volatile cospi_f)(float) = __cospif;
static float (*volatile tanpi_f)(float) = __tanpif;

static int same(double r, double expected, double rel)
{
	if (isnan(expected))
		return isnan(r);
	if (expected == 0.0 || isinf(expected))
		return r == expected && signbit(r) == signbit(expected);
	return fabs(r - expected) <= rel * fabs(expected);
}

static void check(const char* name, double x, double r, double expected, double rel)
{
	int ok = same(r, expected, rel);
	printf("%s: %s(%.17g) = %.17g (expected %.17g)\n", ok ? "PASS" : "FAIL", name, x, r, expected);
	fail |= !ok;
}

static void check_d(double x, double s, double c, double t)
{
	check("__sinpi", x, sinpi_d(x), s, 4e-16);
	check("__cospi", x, cospi_d(x), c, 4e-16);
	check("__tanpi", x, tanpi_d(x), t, 8e-16);
}

static void check_f(float x, float s, float c, float t)
{
	check("__sinpif", x, sinpi_f(x), s, 2e-7);
	check("__cospif", x, cospi_f(x), c, 2e-7);
	check("__tanpif", x, tanpi_f(x), t, 2e-7);
}

int main(void)
{
	check_d(0.0, 0.0, 1.0, 0.0);
	check_d(-0.0, -0.0, 1.0, -0.0);
	check_d(1.0, 0.0, -1.0, -0.0);
	check_d(-1.0, -0.0, -1.0, 0.0);
	check_d(2.0, 0.0, 1.0, 0.0);
	check_d(-2.0, -0.0, 1.0, -0.0);
	check_d(0.5, 1.0, 0.0, INFINITY);
	check_d(1.5, -1.0, 0.0, -INFINITY);
	check_d(-0.5, -1.0, 0.0, -INFINITY);
	check_d(-1.5, 1.0, 0.0, INFINITY);
	check_d(0.25, M_SQRT1_2, M_SQRT1_2, 1.0);
	check_d(0.75, M_SQRT1_2, -M_SQRT1_2, -1.0);
	check_d(-0.25, -M_SQRT1_2, M_SQRT1_2, -1.0);
	check_d(1.0 / 6.0, 0.5, sqrt(3.0) / 2.0, 1.0 / sqrt(3.0));
	check_d(1e300, 0.0, 1.0, 0.0);
	check_d(-1e300, -0.0, 1.0, -0.0);
	check_d(INFINITY, NAN, NAN, NAN);
	check_d(NAN, NAN, NAN, NAN);
	// Far from zero the reduction must stay exact: 2^40 + 0.25 behaves like 0.25
	check_d(1099511627776.25, M_SQRT1_2, M_SQRT1_2, 1.0);

	check_f(0.0f, 0.0f, 1.0f, 0.0f);
	check_f(-1.0f, -0.0f, -1.0f, 0.0f);
	check_f(3.0f, 0.0f, -1.0f, -0.0f);
	check_f(0.5f, 1.0f, 0.0f, INFINITY);
	check_f(2.5f, 1.0f, 0.0f, INFINITY);
	check_f(-2.5f, -1.0f, 0.0f, -INFINITY);
	check_f(0.25f, (float)M_SQRT1_2, (float)M_SQRT1_2, 1.0f);
	check_f(16777216.0f, 0.0f, 1.0f, 0.0f);
	check_f(-INFINITY, NAN, NAN, NAN);

	return fail;
}
