// Copyright (C) 2026 Darling Developers
//
// _simd_exp_f4 and _simd_log_f4: special values in each lane, and at most 0.51
// ulp from the double result's reference over a sweep of all float exponents.
// Prints OK, or the failures with a non-zero exit status.
#include <simd/simd.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
static double worst[2];

static void check(int function, float x, float got) {
	long double want = function ? logl(x) : expl(x);
	float rounded = (float)want;
	if (isnan(rounded) || isinf(rounded) || rounded == 0) {
		if (isnan(rounded) ? isnan(got) : got == rounded && signbit(got) == signbit(rounded))
			return;
	} else {
		int e;
		frexpl(want, &e);
		double error = (double)(fabsl(got - want) / ldexpl(1, e - 24 < -149 ? -149 : e - 24));
		if (error > worst[function])
			worst[function] = error;
		if (error <= 0.51)
			return;
	}
	if (failures++ < 10)
		printf("FAIL: %s(%a) = %a, expected %La\n", function ? "log" : "exp", x, got, want);
}

static void both(float a, float b, float c, float d) {
	simd_float4 x = {a, b, c, d}, e = _simd_exp_f4(x), l = _simd_log_f4(x);
	for (int i = 0; i < 4; i++) {
		check(0, x[i], e[i]);
		check(1, x[i], l[i]);
	}
}

int main(void) {
	both(NAN, INFINITY, -INFINITY, 0.0f);
	both(-0.0f, -1.0f, 1.0f, 0x1p-149f);
	both(0x1.fffffcp-127f, 0x1p-126f, 0x1.fffffep127f, -0x1.fffffep127f);
	both(88.72283f, 88.72284f, -103.97208f, -103.97209f);
	both(-87.33655f, 0x1.fffffep-1f, 0x1.000002p0f, -0x1p-149f);
	// Every exponent of both signs, with many significands.
	for (uint64_t bits = 0; bits <= 0xffffffffu; bits += 4 * 65521) {
		float v[4];
		for (int i = 0; i < 4; i++) {
			uint32_t b = (uint32_t)(bits + i * 65521);
			memcpy(&v[i], &b, sizeof b);
		}
		both(v[0], v[1], v[2], v[3]);
	}
	printf("worst error: exp %.6f ulp, log %.6f ulp\n", worst[0], worst[1]);
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
