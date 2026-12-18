/*
 * Copyright (C) 2026 Darling Developers
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libvMisc/libvMisc.h>

#pragma STDC FENV_ACCESS ON

static int checked;

static void check(int success, const char *function, int mode, int lane)
{
	if (!success) {
		fprintf(stderr, "%s failed (rounding mode %d, lane %d)\n", function, mode, lane);
		exit(EXIT_FAILURE);
	}
	++checked;
}

#define TEST_PRECISION(type, routine, upper, next, threshold) \
static void test_##routine(int mode) \
{ \
	typedef void (*operation)(type *, const type *, const int *); \
	const operation operations[] = { routine, routine##_, upper, upper##_ }; \
	const char *names[] = { #routine, #routine "_", #upper, #upper "_" }; \
	const type input[] = { \
		0.0, -0.0, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5, 3.5, -3.5, \
		next(0.5, 0), next(0.5, 1), next(-0.5, 0), next(-0.5, -1), \
		next(2.5, 2), next(2.5, 3), next(-2.5, -2), next(-2.5, -3), \
		threshold - 1.5, threshold - 0.5, threshold + 1.0, \
		-threshold + 1.5, -threshold + 0.5, -threshold - 1.0, \
		INFINITY, -INFINITY, NAN \
	}; \
	const type expected[] = { \
		0.0, -0.0, 0.0, -0.0, 2.0, -2.0, 2.0, -2.0, 4.0, -4.0, \
		0.0, 1.0, -0.0, -1.0, 2.0, 3.0, -2.0, -3.0, \
		threshold - 2.0, threshold, threshold + 1.0, \
		-threshold + 2.0, -threshold, -threshold - 1.0, \
		INFINITY, -INFINITY, NAN \
	}; \
	enum { length = sizeof(input) / sizeof(*input) }; \
	const int count = length; \
	const int empty = 0; \
	const int negative = -1; \
	const type guard = 732.0; \
	for (size_t variant = 0; variant < sizeof(operations) / sizeof(*operations); ++variant) { \
		const operation apply = operations[variant]; \
		const char *name = names[variant]; \
		type output[length + 2]; \
		type in_place[length]; \
		for (int lane = 0; lane < length + 2; ++lane) \
			output[lane] = guard; \
		memcpy(in_place, input, sizeof(input)); \
		apply(output + 1, input, &empty); \
		apply(output + 1, input, &negative); \
		apply(output + 1, input, NULL); \
		check(output[1] == guard, name, mode, -1); \
		apply(output + 1, input, &count); \
		apply(in_place, in_place, &count); \
		check(output[0] == guard && output[length + 1] == guard, name, mode, -1); \
		check(fegetround() == mode, name, mode, -1); \
		for (int lane = 0; lane < length; ++lane) { \
			const type wanted = expected[lane]; \
			const type results[] = { output[lane + 1], in_place[lane] }; \
			for (size_t result = 0; result < sizeof(results) / sizeof(*results); ++result) { \
				const type got = results[result]; \
				const int matches = isnan(wanted) ? isnan(got) : \
					got == wanted && !!signbit(got) == !!signbit(wanted); \
				check(matches, name, mode, lane); \
			} \
		} \
	} \
}

TEST_PRECISION(double, vvnint, VVNINT, nextafter, 0x1p52)
TEST_PRECISION(float, vvnintf, VVNINTF, nextafterf, 0x1p23f)

int main(void)
{
	const int modes[] = { FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO };
	const int original = fegetround();
	for (size_t index = 0; index < sizeof(modes) / sizeof(*modes); ++index) {
		const int mode = modes[index];
		check(fesetround(mode) == 0, "fesetround", mode, -1);
		test_vvnint(mode);
		test_vvnintf(mode);
	}
	check(fesetround(original) == 0, "restore rounding mode", original, -1);
	printf("PASS vvnint and vvnintf, all aliases and rounding modes (%d checks)\n", checked);
	return EXIT_SUCCESS;
}
