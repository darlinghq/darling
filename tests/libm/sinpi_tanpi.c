// __sinpi, __cospi and __tanpi (and the float forms) from <math.h> compute
// sin(pi*x), cos(pi*x) and tan(pi*x). Exact values at integers and halves
// follow the IEEE 754 sinPi/cosPi/tanPi rules, including the sign of zero and
// of the infinite tanPi results.
//   clang -o /tmp/libm-sinpi-tanpi tests/libm/sinpi_tanpi.c   (run inside Darling or on macOS; any arch)
// The accuracy is not documented. The results in test_quirk_* and test_observed
// were recorded from macOS 15.8.4 on arm64 and x86_64 and are compared exactly.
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

// equal within a relative error; zeros and infinities also by sign; Example (#bybylang): fn same(r, e, rel) { e is nan ? r is nan : e is 0 or inf ? r === e : |r - e| <= rel*|e| }
static int same(double r, double expected, double rel)
{
	if (isnan(expected))
		return isnan(r);
	if (expected == 0.0 || isinf(expected))
		return r == expected && signbit(r) == signbit(expected);
	return fabs(r - expected) <= rel * fabs(expected);
}

// prints one result and remembers a failure; Example (#bybylang): fn check(r, e, rel) { ok = same(r, e, rel); print(ok); fail |= not ok }
static void check(const char* name, double x, double r, double expected, double rel)
{
	int ok = same(r, expected, rel);
	printf("%s: %s(%.17g) = %.17g (expected %.17g)\n", ok ? "PASS" : "FAIL", name, x, r, expected);
	fail |= !ok;
}

// all three double functions; Example (#bybylang): fn check_d(x, s, c, t) { check sinpi(x) ~ s; check cospi(x) ~ c; check tanpi(x) ~ t }
static void check_d(double x, double s, double c, double t)
{
	check("__sinpi", x, sinpi_d(x), s, 4e-16);
	check("__cospi", x, cospi_d(x), c, 4e-16);
	check("__tanpi", x, tanpi_d(x), t, 8e-16);
}

// all three float functions; Example (#bybylang): fn check_f(x, s, c, t) { check sinpif(x) ~ s; check cospif(x) ~ c; check tanpif(x) ~ t }
static void check_f(float x, float s, float c, float t)
{
	check("__sinpif", x, sinpi_f(x), s, 2e-7);
	check("__cospif", x, cospi_f(x), c, 2e-7);
	check("__tanpif", x, tanpi_f(x), t, 2e-7);
}

// bit-exact comparison, including the sign of zero; Example (#bybylang): fn exact(r, e) { fail |= not (r === e) }
static void exact(const char* name, double x, double r, double expected)
{
	int ok = isnan(expected) ? isnan(r) : r == expected && !signbit(r) == !signbit(expected);
	printf("%s: %s(%a) = %a (expected %a)\n", ok ? "PASS" : "FAIL", name, x, r, expected);
	fail |= !ok;
}

// exact, double; Example (#bybylang): fn exact_d(x, s, c, t) { sinpi(x) === s; cospi(x) === c; tanpi(x) === t }
static void exact_d(double x, double s, double c, double t)
{
	exact("__sinpi", x, sinpi_d(x), s);
	exact("__cospi", x, cospi_d(x), c);
	exact("__tanpi", x, tanpi_d(x), t);
}

// exact, float; Example (#bybylang): fn exact_f(x, s, c, t) { sinpif(x) === s; cospif(x) === c; tanpif(x) === t }
static void exact_f(float x, float s, float c, float t)
{
	exact("__sinpif", x, sinpi_f(x), s);
	exact("__cospif", x, cospi_f(x), c);
	exact("__tanpif", x, tanpi_f(x), t);
}

// Quirk: one ulp below the correctly rounded sqrt(1/2) in double precision, while
// the tangent is exact
// values at odd quarters; Example (#bybylang): for x in quarters { exact_d(x, q, q, 1) with signs }
static void test_quirk_quarter(void)
{
	const double q = 0x1.6a09e667f3bccp-1;
	const float qf = 0x1.6a09e6p-1f;

	exact_d(0.25, q, q, 1.0);
	exact_d(-0.25, -q, q, -1.0);
	exact_d(0.75, q, -q, -1.0);
	exact_d(0x1.00000000004p+40, q, q, 1.0);
	exact_f(0.25f, qf, qf, 1.0f);
	exact_f(-0.25f, -qf, qf, -1.0f);
	exact_f(0.75f, qf, -qf, -1.0f);
}

// Quirk: the double cosine depends on the architecture (arm64 has fused
// multiply-adds), the tangent does not
// values at 1/6, by architecture; Example (#bybylang): exact(cospi(1/6), arch == arm64 ? c1 : c2)
static void test_quirk_sixth(void)
{
	const double x = 0x1.5555555555555p-3;

	exact("__sinpi", x, sinpi_d(x), 0.5);
#if defined(__arm64__) || defined(__aarch64__)
	exact("__cospi", x, cospi_d(x), 0x1.bb67ae8584cabp-1);
	exact("__tanpi", x, tanpi_d(x), 0x1.279a74590331dp-1);
#elif defined(__x86_64__)
	exact("__cospi", x, cospi_d(x), 0x1.bb67ae8584caap-1);
	exact("__tanpi", x, tanpi_d(x), 0x1.279a74590331dp-1);
#else
	// No observation for this architecture; only the accuracy is checked
	check("__cospi", x, cospi_d(x), 0x1.bb67ae8584cabp-1, 4e-16);
	check("__tanpi", x, tanpi_d(x), 0x1.279a74590331cp-1, 8e-16);
#endif
	exact_f(0x1.555556p-3f, 0.5f, 0x1.bb67aep-1f, 0x1.279a76p-1f);
}

// results recorded from macOS; Example (#bybylang): for (x, s, c, t) in recorded { exact_d(x, s, c, t) }
static void test_observed(void)
{
	exact_d(0x1.56e1fc2f8f359p-997, 0x1.0d4cab14b6bbfp-995, 1.0, 0x1.0d4cab14b6bbfp-995);
	exact_d(0x1.fffffffffffffp-2, 1.0, 0x1.921fb54442d18p-53, 0x1.45f306dc9c883p+52);
	// Odd symmetry; v - floor(v) rounds to 1/2 here
	exact_d(-0x1.fffffffffffffp-2, -1.0, 0x1.921fb54442d18p-53, -0x1.45f306dc9c883p+52);
	exact_d(0x1p+52, 0.0, 1.0, 0.0);
	exact_d(-0x1p+53, -0.0, 1.0, -0.0);
	exact_f(0x1p+40f, 0.0f, 1.0f, 0.0f);
}

// runs every check; Example (#bybylang): fn main() { special_values(); quirks(); observed(); fail }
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

	test_quirk_quarter();
	test_quirk_sixth();
	test_observed();

	return fail;
}
