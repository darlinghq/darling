/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Native host test for src/libm/Source/ARM/arm64_float_math.c:
 *   cc -O2 -DDARLING_ARM64_FLOAT_MATH_HOST_TEST -D"ARM64_MATH_FN(n)=darling_##n" \
 *      tests/libm/arm64_float_math_test.c src/libm/Source/ARM/arm64_float_math.c -o arm64_float_math_test
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern float darling_expf(float);
extern float darling_exp2f(float);
extern float darling_tanhf(float);
extern float darling_logf(float);
extern float darling_log10f(float);
extern float darling_sinf(float);
extern float darling_cosf(float);
extern float darling_tanf(float);
extern float darling_powf(float, float);
extern float darling_hypotf(float, float);

static int g_failures = 0;

static inline float u2f(uint32_t u) {
	float f;
	memcpy(&f, &u, sizeof(f));
	return f;
}

static inline uint32_t f2u(float f) {
	uint32_t u;
	memcpy(&u, &f, sizeof(u));
	return u;
}

static void expect_bits(const char *label, float got, uint32_t want) {
	uint32_t g = f2u(got);
	if (g != want) {
		printf("FAIL %s: got 0x%08x, expected 0x%08x\n", label, g, want);
		g_failures++;
	}
}

int main(void) {
	/* expf */
	expect_bits("expf(0)",        darling_expf(0.0f),            0x3f800000u);
	expect_bits("expf(-0)",       darling_expf(u2f(0x80000000u)),0x3f800000u);
	expect_bits("expf(1.0)",      darling_expf(1.0f),            0x402df854u);
	expect_bits("expf(-10.5)",    darling_expf(-10.5f),          0x37e6fe13u);
	expect_bits("expf(max_fin)",  darling_expf(u2f(0x42b17217u)),0x7f7fff84u);
	expect_bits("expf(ovf)",      darling_expf(u2f(0x42b17218u)),0x7f800000u);
	expect_bits("expf(min_sub)",  darling_expf(u2f(0xc2cff1b4u)),0x00000001u);
	expect_bits("expf(udf)",      darling_expf(u2f(0xc2cff1b5u)),0x00000000u);
	expect_bits("expf(+Inf)",     darling_expf(u2f(0x7f800000u)),0x7f800000u);
	expect_bits("expf(-Inf)",     darling_expf(u2f(0xff800000u)),0x00000000u);
	expect_bits("expf(qNaN)",     darling_expf(u2f(0x7fc12345u)),0x7fc12345u);

	/* exp2f */
	expect_bits("exp2f(0)",       darling_exp2f(0.0f),            0x3f800000u);
	expect_bits("exp2f(-0)",      darling_exp2f(u2f(0x80000000u)),0x3f800000u);
	expect_bits("exp2f(3.25)",    darling_exp2f(3.25f),           0x411837f0u);
	expect_bits("exp2f(-149)",    darling_exp2f(-149.0f),         0x00000001u);
	expect_bits("exp2f(-150)",    darling_exp2f(-150.0f),         0x00000000u);
	expect_bits("exp2f(128)",     darling_exp2f(128.0f),          0x7f800000u);
	expect_bits("exp2f(-Inf)",    darling_exp2f(u2f(0xff800000u)),0x00000000u);
	expect_bits("exp2f(+Inf)",    darling_exp2f(u2f(0x7f800000u)),0x7f800000u);

	/* tanhf */
	expect_bits("tanhf(-0)",      darling_tanhf(u2f(0x80000000u)),0x80000000u);
	expect_bits("tanhf(sub)",     darling_tanhf(u2f(0x00000007u)),0x00000007u);
	expect_bits("tanhf(0.35)",    darling_tanhf(0.35f),           0x3eac396au);
	expect_bits("tanhf(-1.5)",    darling_tanhf(-1.5f),           0xbf67b7ccu);
	expect_bits("tanhf(10)",      darling_tanhf(10.0f),           0x3f800000u);
	expect_bits("tanhf(-Inf)",    darling_tanhf(u2f(0xff800000u)),0xbf800000u);

	/* logf & log10f */
	expect_bits("logf(1)",        darling_logf(1.0f),             0x00000000u);
	expect_bits("logf(0)",        darling_logf(0.0f),             0xff800000u);
	expect_bits("logf(-0)",       darling_logf(u2f(0x80000000u)), 0xff800000u);
	expect_bits("logf(-1)",       darling_logf(-1.0f),            0x7fc00000u);
	expect_bits("logf(+Inf)",     darling_logf(u2f(0x7f800000u)), 0x7f800000u);
	expect_bits("logf(2)",        darling_logf(2.0f),             0x3f317218u);
	expect_bits("logf(min_sub)",  darling_logf(u2f(0x00000001u)), 0xc2ce8ed0u);
	expect_bits("log10f(1)",      darling_log10f(1.0f),           0x00000000u);
	expect_bits("log10f(1000)",   darling_log10f(1000.0f),        0x40400000u);
	expect_bits("log10f(0.37)",   darling_log10f(0.37f),          0xbedd14aau);
	expect_bits("log10f(-0)",     darling_log10f(u2f(0x80000000u)),0xff800000u);
	expect_bits("log10f(-2)",     darling_log10f(-2.0f),          0x7fc00000u);

	/* sinf, cosf, tanf */
	expect_bits("sinf(-0)",       darling_sinf(u2f(0x80000000u)), 0x80000000u);
	expect_bits("sinf(1.234)",    darling_sinf(1.234f),           0x3f719e12u);
	expect_bits("sinf(1e9)",      darling_sinf(1e9f),             0x3f0bbc66u);
	expect_bits("sinf(Inf)",      darling_sinf(u2f(0x7f800000u)), 0x7fc00000u);
	expect_bits("cosf(0)",        darling_cosf(0.0f),             0x3f800000u);
	expect_bits("cosf(1.234)",    darling_cosf(1.234f),           0x3ea932bau);
	expect_bits("cosf(1e9)",      darling_cosf(1e9f),             0x3f567fc6u);
	expect_bits("cosf(Inf)",      darling_cosf(u2f(0x7f800000u)), 0x7fc00000u);
	expect_bits("tanf(-0)",       darling_tanf(u2f(0x80000000u)), 0x80000000u);
	expect_bits("tanf(0.5)",      darling_tanf(0.5f),             0x3f0bda7bu);
	expect_bits("tanf(Inf)",      darling_tanf(u2f(0x7f800000u)), 0x7fc00000u);

	/* powf */
	expect_bits("powf(10,-3.5)",  darling_powf(10.0f, -3.5f),     0x39a5cb5fu);
	expect_bits("powf(1,NaN)",    darling_powf(1.0f, u2f(0x7fc00000u)), 0x3f800000u);
	expect_bits("powf(NaN,0)",    darling_powf(u2f(0x7fc00000u), 0.0f), 0x3f800000u);
	expect_bits("powf(-2,3)",     darling_powf(-2.0f, 3.0f),      0xc1000000u);
	expect_bits("powf(-2,2.5)",   darling_powf(-2.0f, 2.5f),      0x7fc00000u);
	expect_bits("powf(-1,Inf)",   darling_powf(-1.0f, u2f(0x7f800000u)), 0x3f800000u);
	expect_bits("powf(-0,-3)",    darling_powf(u2f(0x80000000u), -3.0f), 0xff800000u);
	expect_bits("powf(-0,3)",     darling_powf(u2f(0x80000000u), 3.0f),  0x80000000u);

	/* hypotf */
	expect_bits("hypotf(3,4)",    darling_hypotf(3.0f, 4.0f),     0x40a00000u);
	expect_bits("hypotf(Inf,NaN)",darling_hypotf(u2f(0x7f800000u), u2f(0x7fc00000u)), 0x7f800000u);
	expect_bits("hypotf(NaN,-Inf)",darling_hypotf(u2f(0x7fc00000u), u2f(0xff800000u)), 0x7f800000u);
	expect_bits("hypotf(max,max)",darling_hypotf(u2f(0x7f7fffffu), u2f(0x7f7fffffu)), 0x7f800000u);

	if (g_failures) {
		printf("arm64_float_math_test: %d failures\n", g_failures);
		return 1;
	}
	printf("arm64_float_math_test: OK\n");
	return 0;
}
