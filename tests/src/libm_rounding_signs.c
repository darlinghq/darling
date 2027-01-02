// Copyright (C) 2027 Lubos Dolezel
//
// The long double rounding functions, also for the sign of a zero result: it is the sign of the argument
// (C99 F.9.6). The values are exact.
#include <math.h>
#include <stdio.h>

static int failures;

static void check(const char *function, long double x, long double got, long double want)
{
	if (got != want || !signbit(got) != !signbit(want)) {
		printf("FAIL: %s(%Lg) = %Lg, expected %Lg\n", function, x, got, want);
		++failures;
	}
}

// x, trunc, floor, ceil, round, rint in the default rounding mode
static const long double cases[][6] = {
	{0.0L, 0, 0, 0, 0, 0},
	{0x1p-1000L, 0, 0, 1, 0, 0},
	{0.25L, 0, 0, 1, 0, 0},
	{0.5L, 0, 0, 1, 1, 0},
	{0.75L, 0, 0, 1, 1, 1},
	{1.0L, 1, 1, 1, 1, 1},
	{1.5L, 1, 1, 2, 2, 2},
	{2.5L, 2, 2, 3, 3, 2},
	{8388607.5L, 8388607, 8388607, 8388608, 8388608, 8388608},
	{0x1p63L, 0x1p63L, 0x1p63L, 0x1p63L, 0x1p63L, 0x1p63L},
	{INFINITY, INFINITY, INFINITY, INFINITY, INFINITY, INFINITY},
};

int main(void)
{
	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		const long double *c = cases[i];
		volatile long double positive = c[0], negative = -c[0];

		check("truncl", positive, truncl(positive), c[1]);
		check("floorl", positive, floorl(positive), c[2]);
		check("ceill", positive, ceill(positive), c[3]);
		check("roundl", positive, roundl(positive), c[4]);
		check("rintl", positive, rintl(positive), c[5]);
		check("nearbyintl", positive, nearbyintl(positive), c[5]);

		check("truncl", negative, truncl(negative), -c[1]);
		check("floorl", negative, floorl(negative), -c[3]);
		check("ceill", negative, ceill(negative), -c[2]);
		check("roundl", negative, roundl(negative), -c[4]);
		check("rintl", negative, rintl(negative), -c[5]);
		check("nearbyintl", negative, nearbyintl(negative), -c[5]);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
