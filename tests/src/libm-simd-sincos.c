// Copyright (C) 2026 Darling developers
//
// _simd_sin_d2() and _simd_cos_d2() of a simd_double2 (<simd/math.h>) apply the scalar function to each lane: ordinary values, signed zero,
// NaN, and infinity (NaN).
//   clang -o /tmp/libm-simd-sincos tests/src/libm-simd-sincos.c   (run inside Darling; any arch)
// Exits non-zero on failure.
#include <math.h>
#include <simd/simd.h>
#include <stdbool.h>
#include <stdio.h>

extern simd_double2 _simd_sin_d2(simd_double2);
extern simd_double2 _simd_cos_d2(simd_double2);

static int fail;

static void check(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

// volatile so the compiler cannot fold the calls and the test reaches libm
static volatile simd_double2 input;

int main(void)
{
	input = simd_make_double2(0.5, 2.0);
	simd_double2 in = input; simd_double2 s = _simd_sin_d2(in), c = _simd_cos_d2(in);
	check(s.x == sin(0.5) && s.y == sin(2.0), "sin applies to each lane");
	check(c.x == cos(0.5) && c.y == cos(2.0), "cos applies to each lane");

	input = simd_make_double2(-0.0, 0.0);
	in = input; s = _simd_sin_d2(in);
	check(s.x == 0.0 && signbit(s.x) && s.y == 0.0 && !signbit(s.y), "sin keeps the sign of zero in each lane");
	c = _simd_cos_d2(in);
	check(c.x == 1.0 && c.y == 1.0, "cos of zero is 1");

	input = simd_make_double2(NAN, INFINITY);
	in = input; s = _simd_sin_d2(in); c = _simd_cos_d2(in);
	check(isnan(s.x) && isnan(s.y) && isnan(c.x) && isnan(c.y), "NaN and infinity give NaN");
	return fail;
}
