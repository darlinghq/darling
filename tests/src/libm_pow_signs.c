// Copyright (C) 2027 Lubos Dolezel
//
// The sign and the special values of pow(), powf(), powl() and their vector forms for negative bases
// (C99 F.9.4.4): an odd integer exponent keeps the sign, every other one does not, however large the
// exponent is and also when the result overflows or underflows. All expected values are exact.
// The same checks were run on macOS.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdio.h>

static int failures, checks;

static const double bases[] = {-INFINITY, -2, -1, -0.5, -0.0};
static const double exponents[] = {3, 4, 65535, 65536, 65537, 65538, 16777215, 16777216, 16777217, 16777218,
	9007199254740991.0, 9007199254740992.0, INFINITY};
#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

static double expected(double x, double y)
{
	const double magnitude = fabs(x);
	double r;
	if (isinf(y))
		return magnitude == 1 ? 1 : (magnitude > 1) == (y > 0) ? INFINITY : 0;
	if (magnitude == 1)
		r = 1;
	else if (fabs(y) < 10 && magnitude == 2)
		r = y == 3 ? 8 : y == 4 ? 16 : y == -3 ? 0.125 : 0.0625;
	else if (fabs(y) < 10 && magnitude == 0.5)
		r = y == 3 ? 0.125 : y == 4 ? 0.0625 : y == -3 ? 8 : 16;
	else
		r = (magnitude > 1) == (y > 0) ? INFINITY : 0;
	// above 2^53 every double is even
	const int odd = fabs(y) <= 9007199254740992.0 && fmod(fabs(y), 2) == 1;
	return signbit(x) && odd ? -r : r;
}

static void check(const char *function, double x, double y, double got)
{
	const double want = expected(x, y);
	++checks;
	if (got != want || !signbit(got) != !signbit(want)) {
		if (failures < 60)
			printf("FAIL: %s(%g, %.17g) = %g, expected %g\n", function, x, y, got, want);
		++failures;
	}
}

static void checkDouble(double x, double y)
{
	volatile double base = x, exponent = y;
	volatile long double lbase = x, lexponent = y;
	double bases4[4], exponents4[4], out[4];
	const int n = 4;

	check("pow", x, y, pow(base, exponent));
	check("powl", x, y, (double)powl(lbase, lexponent));
	for (int i = 0; i < 4; ++i) {
		bases4[i] = x;
		exponents4[i] = y;
	}
	vvpow(out, exponents4, bases4, &n);
	for (int i = 0; i < 4; ++i)
		check("vvpow", x, y, out[i]);
	vvpows(out, exponents4, bases4, &n);
	for (int i = 0; i < 4; ++i)
		check("vvpows", x, y, out[i]);
}

static void checkFloat(float x, float y)
{
	volatile float base = x, exponent = y;
	float bases4[4], exponents4[4], out[4];
	const int n = 4;

	check("powf", x, y, powf(base, exponent));
	for (int i = 0; i < 4; ++i) {
		bases4[i] = x;
		exponents4[i] = y;
	}
	vvpowf(out, exponents4, bases4, &n);
	for (int i = 0; i < 4; ++i)
		check("vvpowf", x, y, out[i]);
	vvpowsf(out, exponents4, bases4, &n);
	for (int i = 0; i < 4; ++i)
		check("vvpowsf", x, y, out[i]);
#if !defined(__ppc__)
	{
		union { vFloat v; float f[4]; } b, e, r;
		for (int i = 0; i < 4; ++i) {
			b.f[i] = x;
			e.f[i] = y;
		}
		r.v = vpowf(b.v, e.v);
		for (int i = 0; i < 4; ++i)
			check("vpowf", x, y, r.f[i]);
	}
#endif
}

int main(void)
{
	for (int b = 0; b < COUNT(bases); ++b)
		for (int e = 0; e < COUNT(exponents); ++e)
			for (int sign = 1; sign >= -1; sign -= 2) {
				const double y = sign * exponents[e];
				checkDouble(bases[b], y);
				// only exponents that a float holds
				if ((double)(float)y == y)
					checkFloat((float)bases[b], (float)y);
			}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
