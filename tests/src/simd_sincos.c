// Copyright (C) 2026 Darling Developers
//
// _simd_sin_d2 and _simd_cos_d2 give what sin() and cos() give, each lane its own.
// Prints OK, or the failures with a non-zero exit status.
#include <simd/simd.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int same(double a, double b) { return (isnan(a) && isnan(b)) || !memcmp(&a, &b, sizeof a); }

int main(void) {
	const double v[] = {0.0, -0.0, 0x1p-1074, 1e-9, 0.5, 1.0, 0x1.921fb54442d18p0, 0x1.921fb54442d18p1, -2.0, 100.25,
		1e6, 0x1p60, 1e300, INFINITY, NAN};
	const int n = sizeof v / sizeof *v;
	int failures = 0;
	for (int i = 0; i < n; i++)
		for (int j = 0; j < n; j++) {
			simd_double2 x = {v[i], v[j]}, s = _simd_sin_d2(x), c = _simd_cos_d2(x);
			if (!same(s[0], sin(v[i])) || !same(s[1], sin(v[j])) || !same(c[0], cos(v[i])) || !same(c[1], cos(v[j]))) {
				failures++;
				printf("FAIL: (%a, %a): sin (%a, %a), cos (%a, %a)\n", v[i], v[j], s[0], s[1], c[0], c[1]);
			}
		}
	simd_double2 s = _simd_sin_d2((simd_double2){0.5, 1.0});
	if (fabs(s[0] - 0.479425538604203) > 1e-14 || fabs(s[1] - 0.841470984807897) > 1e-14) {
		failures++;
		printf("FAIL: sin(0.5) = %.17g, sin(1) = %.17g\n", s[0], s[1]);
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
