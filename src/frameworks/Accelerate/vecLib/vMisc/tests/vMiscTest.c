/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Link with vMisc in the guest or with vforce.c and the scalar math entry points on the host.

#include <libvMisc/libvMisc.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

static inline float u2f(uint32_t u)
{
	float f;
	memcpy(&f, &u, sizeof(f));
	return f;
}

static inline uint32_t f2u(float f)
{
	uint32_t u;
	memcpy(&u, &f, sizeof(u));
	return u;
}

static void expectBits(const char* what, int idx, float actual, uint32_t expected)
{
	uint32_t got = f2u(actual);
	if (got != expected)
	{
		printf("FAIL %s[%d]: got 0x%08x, expected 0x%08x\n", what, idx, got, expected);
		g_failures++;
	}
}

static void test_vforce_array_arguments(void)
{
	float numerators[] = { 12, 0, -0.0f };
	const float denominators[] = { 3, 5, 2 };
	const float exponents[] = { 2, 0, 3 };
	float out[6];
	const int count = 3;
	const int empty = 0;
	const int negative = -1;

	vvdivf(numerators, numerators, denominators, &count);
	expectBits("vvdivf in-place", 0, numerators[0], 0x40800000u);
	expectBits("vvdivf", 2, numerators[2], 0x80000000u);

	vvpowf(out, exponents, denominators, &count);
	expectBits("vvpowf", 0, out[0], 0x41100000u);
	expectBits("vvpowf", 1, out[1], 0x3f800000u);
	expectBits("vvpowf", 2, out[2], 0x41000000u);
	VVPOWSF_(out, exponents, denominators, &count);
	expectBits("VVPOWSF_", 0, out[0], 0x41100000u);
	expectBits("VVPOWSF_", 1, out[1], 0x41c80000u);
	expectBits("VVPOWSF_", 2, out[2], 0x40800000u);

	VVATAN2F_(out, numerators, denominators, &count);
	expectBits("VVATAN2F_", 1, out[1], 0x00000000u);
	expectBits("VVATAN2F_", 2, out[2], 0x80000000u);

	vvlogf(out, numerators, &empty);
	vvpowsf(out, exponents, denominators, &negative);
	expectBits("nonpositive count", 2, out[2], 0x80000000u);

	__float_complex_t pairs[3];
	vvcosisinf(pairs, numerators, &count);
	memcpy(out, pairs, sizeof(pairs));
	expectBits("vvcosisinf real", 2, out[2], 0x3f800000u);
	expectBits("vvcosisinf imaginary", 3, out[3], 0x00000000u);
	expectBits("vvcosisinf imaginary", 5, out[5], 0x80000000u);
}

static void test_vvfabf_computes_absolute_values(void)
{
	void (*const aliases[])(float *, const float *, const int *) =
		{ vvfabf, vvfabf_, VVFABF, VVFABF_ };
	const float input[] = {-4, 3, -0.0f};
	const int n = 3;
	const uint32_t expected[] = {0x40800000u, 0x40400000u, 0x00000000u};
	for (unsigned i = 0; i < sizeof(aliases) / sizeof(aliases[0]); ++i)
	{
		float out[] = {1, 2, 3};
		aliases[i](out, input, &n);
		for (int j = 0; j < n; ++j)
			expectBits("vvfabf", j, out[j], expected[j]);
	}
}

int main(void)
{
	test_vforce_array_arguments();
	test_vvfabf_computes_absolute_values();
	/* vvexpf goldens & edge cases + in-place + aliases */
	float in_exp[] = {
		0.0f, u2f(0x80000000u), 1.0f, u2f(0xbe45c3b2u), u2f(0xc1efc400u),
		u2f(0x42b17217u), u2f(0xc2cff1b4u), u2f(0x7f800000u), u2f(0xff800000u),
		u2f(0x42b17218u), u2f(0xc2cff1b5u), u2f(0x7fc12345u)
	};
	const uint32_t want_exp[] = {
		0x3f800000u, 0x3f800000u, 0x402df854u, 0x3f530a44u, 0x29d8fac4u,
		0x7f7fff84u, 0x00000001u, 0x7f800000u, 0x00000000u,
		0x7f800000u, 0x00000000u, 0x7fc12345u
	};
	int n_exp = (int)(sizeof(in_exp) / sizeof(in_exp[0]));
	float out[16];

	vvexpf(out, in_exp, &n_exp);
	for (int i = 0; i < n_exp; i++)
		expectBits("vvexpf", i, out[i], want_exp[i]);

	/* In-place via Fortran alias */
	memcpy(out, in_exp, sizeof(in_exp));
	VVEXPF_(out, out, &n_exp);
	for (int i = 0; i < n_exp; i++)
		expectBits("VVEXPF_ inplace", i, out[i], want_exp[i]);

	/* vvtanhf */
	float in_tanh[] = { 0.0f, u2f(0x80000000u), 0.35f, -1.5f, 10.0f, -10.0f, u2f(0x7f800000u), u2f(0xff800000u) };
	const uint32_t want_tanh[] = { 0x00000000u, 0x80000000u, 0x3eac396au, 0xbf67b7ccu, 0x3f800000u, 0xbf800000u, 0x3f800000u, 0xbf800000u };
	int n_tanh = (int)(sizeof(in_tanh) / sizeof(in_tanh[0]));
	vvtanhf(out, in_tanh, &n_tanh);
	for (int i = 0; i < n_tanh; i++)
		expectBits("vvtanhf", i, out[i], want_tanh[i]);

	/* vvlog2f & vvlog10f */
	float in_log[] = { 0.0f, u2f(0x80000000u), -1.0f, 1.0f, 2.0f, 8.0f, 10.0f, 1000.0f, u2f(0x7f800000u), u2f(0x7fc12345u) };
	int n_log = (int)(sizeof(in_log) / sizeof(in_log[0]));
	vvlog2f(out, in_log, &n_log);
	expectBits("vvlog2f(0)",    0, out[0], 0xff800000u);
	expectBits("vvlog2f(-0)",   1, out[1], 0xff800000u);
	expectBits("vvlog2f(-1)",   2, out[2], 0x7fc00000u);
	expectBits("vvlog2f(1)",    3, out[3], 0x00000000u);
	expectBits("vvlog2f(2)",    4, out[4], 0x3f800000u);
	expectBits("vvlog2f(8)",    5, out[5], 0x40400000u);
	expectBits("vvlog2f(+Inf)", 8, out[8], 0x7f800000u);
	expectBits("vvlog2f(NaN)",  9, out[9], 0x7fc00000u);

	vvlog10f(out, in_log, &n_log);
	expectBits("vvlog10f(0)",    0, out[0], 0xff800000u);
	expectBits("vvlog10f(-0)",   1, out[1], 0xff800000u);
	expectBits("vvlog10f(-1)",   2, out[2], 0x7fc00000u);
	expectBits("vvlog10f(1)",    3, out[3], 0x00000000u);
	expectBits("vvlog10f(+Inf)", 8, out[8], 0x7f800000u);
	expectBits("vvlog10f(NaN)",  9, out[9], 0x7fc00000u);

	/* n <= 0 no-op */
	int n_zero = 0, n_neg = -5;
	out[0] = 42.0f;
	vvexpf(out, in_exp, &n_zero);
	vvlog2f(out, in_log, &n_neg);
	vvlog10f(out, in_log, &n_zero);
	vvtanhf(out, in_tanh, &n_neg);
	expectBits("n<=0 noop", 0, out[0], f2u(42.0f));

	if (g_failures)
	{
		printf("vMiscTest: %d failures\n", g_failures);
		return 1;
	}
	printf("vMiscTest: OK\n");
	return 0;
}
