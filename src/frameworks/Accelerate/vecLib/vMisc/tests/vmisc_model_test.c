/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include <libvMisc/libvMisc.h>

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { length = 64, trials = 2048 };

static uint32_t random_state = 0xfe932bd5u;

static uint32_t random_word(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return random_state;
}

static double sample(void)
{
	/* Mix arguments around branch points with values across the exponent range. */
	int fraction = (int)(random_word() >> 8) - (1 << 23);
	int exponent = (int)(random_word() % 2099) - 1074;
	if (random_word() & 1)
		exponent = (int)(random_word() % 19) - 9;
	return ldexp((double)fraction / (1 << 23), exponent);
}

static long double divide(long double numerator, long double denominator)
{
	return numerator / denominator;
}

static long double power(long double exponent, long double base)
{
	return powl(base, exponent);
}

static float toward_float(float from, float to)
{
	if (isnan(from) || isnan(to))
		return NAN;
	if (from == to)
		return to;
	if (from == 0)
		return copysignf(FLT_TRUE_MIN, to);

	uint32_t bits;
	memcpy(&bits, &from, sizeof(bits));
	if ((from > 0) == (from < to))
		++bits;
	else
		--bits;
	memcpy(&from, &bits, sizeof(from));
	return from;
}

static double toward_double(double from, double to)
{
	if (isnan(from) || isnan(to))
		return NAN;
	if (from == to)
		return to;
	if (from == 0)
		return copysign(DBL_TRUE_MIN, to);

	uint64_t bits;
	memcpy(&bits, &from, sizeof(bits));
	if ((from > 0) == (from < to))
		++bits;
	else
		--bits;
	memcpy(&from, &bits, sizeof(from));
	return from;
}

static long double toward_f(long double from, long double to)
{
	return toward_float((float)from, (float)to);
}

static long double toward_d(long double from, long double to)
{
	return toward_double((double)from, (double)to);
}

#define MODEL(type, suffix, next, tiny) \
	typedef void (*unary_##suffix)(type *, const type *, const int *); \
	typedef void (*binary_##suffix)(type *, const type *, const type *, const int *); \
	static long double error_##suffix(type got, long double exact) \
	{ \
		type rounded = (type)exact; \
		if (isnan(rounded)) \
			return isnan(got) ? 0 : INFINITY; \
		if (rounded == got) \
		{ \
			if (got == 0 && !!signbit(got) != !!signbit(rounded)) \
				return INFINITY; \
			if (!isfinite(got)) \
				return 0; \
		} \
		if (!isfinite(got) || !isfinite(rounded)) \
			return INFINITY; \
		type neighbor = next(rounded, exact < rounded ? -INFINITY : INFINITY); \
		type spacing = fabs((double)neighbor - (double)rounded); \
		if (!isfinite(spacing)) \
			spacing = fabs((double)rounded - next(rounded, 0)); \
		return fabsl((long double)got - exact) / spacing; \
	} \
	static void model_##suffix(const char *name, unary_##suffix unary, binary_##suffix binary, \
			long double (*reference1)(long double), \
			long double (*reference2)(long double, long double), int scalar, int interleaved) \
	{ \
		const type edge[] = { NAN, INFINITY, -INFINITY, 0, -0.0, tiny, -tiny, \
			1, -1, 2, -2, 0.5, -0.5, 3, -3, 10 }; \
		const int edge_count = sizeof(edge) / sizeof(edge[0]); \
		long double max_ulp = 0; \
		for (int trial = -edge_count; trial < trials; ++trial) \
		{ \
			type x[length], y[length], out[2 * length + 1]; \
			int n = length; \
			for (int i = 0; i < length; ++i) \
			{ \
				x[i] = trial < 0 ? edge[i % edge_count] : (type)sample(); \
				y[i] = trial < 0 ? edge[(i - trial) % edge_count] : (type)sample(); \
			} \
			if (scalar && trial < 0) \
				x[0] = edge[-trial - 1]; \
			memcpy(out, scalar ? y : x, sizeof(x)); \
			out[2 * length] = 123; \
			if (binary) \
				binary(out, scalar ? x : out, scalar ? out : y, &n); \
			else \
				unary(out, out, &n); \
			assert(out[2 * length] == 123); \
			for (int i = 0; i < length; ++i) \
			{ \
				long double expected = reference2 \
					? reference2(x[scalar ? 0 : i], y[i]) : reference1(x[i]); \
				long double ulp = error_##suffix(out[(1 + interleaved) * i], expected); \
				if (interleaved) \
					ulp = fmaxl(ulp, error_##suffix(out[2 * i + 1], sin((double)x[i]))); \
				max_ulp = fmaxl(max_ulp, ulp); \
				if (!(ulp <= 2)) \
				{ \
					fprintf(stderr, "%s trial %d element %d: %La vs %La (%Lg ULP)\n", \
						name, trial, i, (long double)out[(1 + interleaved) * i], expected, ulp); \
					assert(ulp <= 2); \
				} \
			} \
		} \
		for (int n = -1; n <= 0; ++n) \
		{ \
			type out = 123; \
			if (binary) \
				binary(&out, NULL, NULL, &n); \
			else \
				unary(&out, NULL, &n); \
			assert(out == 123); \
		} \
		printf("%-14s %.6Lf ULP\n", name, max_ulp); \
	}

MODEL(float, f, nextafterf, FLT_TRUE_MIN)
MODEL(double, d, nextafter, DBL_TRUE_MIN)

#define UNARY(stem, ref) \
	model_d("vv" #stem, vv##stem, NULL, ref, NULL, 0, 0); \
	model_f("vv" #stem "f", vv##stem##f, NULL, ref, NULL, 0, 0)
#define BINARY(stem, ref) \
	model_d("vv" #stem, NULL, vv##stem, NULL, ref, 0, 0); \
	model_f("vv" #stem "f", NULL, vv##stem##f, NULL, ref, 0, 0)

/* The reference of the sweep is the double function: sinl, cosl and tanl reduce a large argument
 * wrongly, on macOS too. The fixed points of test_huge_arguments() do not depend on our libm. */
static long double sin_model(long double x) { return sin((double)x); }
static long double cos_model(long double x) { return cos((double)x); }

static void cosisin_d(double *out, const double *input, const int *count)
{
	vvcosisin((__double_complex_t *)(void *)out, input, count);
}

static void cosisin_f(float *out, const float *input, const int *count)
{
	vvcosisinf((__float_complex_t *)(void *)out, input, count);
}

/* Sine, cosine and tangent of arguments above 2^63, calculated from the exact value of the argument in
 * 500-digit decimal arithmetic (pi by Machin's formula, Taylor series) and rounded to double. */
struct HugeArgument { double x, sine, cosine, tangent; };
static const struct HugeArgument huge_floats[] = {
	{0x1p64, 0x1.82a353118793dp-6, -0x1.ffdb7fa3fe34dp-1, -0x1.82bee572e2ac9p-6},
	{0x1.8p80, -0x1.ffddab30c6c19p-1, 0x1.76f854ec63169p-6, -0x1.5d7631ce122ddp+5},
	{0x1.fffffep127, -0x1.0b33665089575p-1, 0x1.b4bf2c79bdfcep-1, -0x1.393d94b4988c2p-1},
	{-0x1.fap100, 0x1.0b73db3188782p-3, 0x1.fb9d861525e0ap-1, 0x1.0dc34456ad3b1p-3},
};
static const struct HugeArgument huge_doubles[] = {
	{0x1p64, 0x1.82a353118793dp-6, -0x1.ffdb7fa3fe34dp-1, -0x1.82bee572e2ac9p-6},
	{0x1.0f0cf064dd592p73, -0x1.b453ab76bf397p-1, 0x1.0be2cef01c8f4p-1, -0x1.a0f79c1b6b257p+0},
	{0x1p1000, -0x1.460b8ae1c886ep-3, 0x1.f9785160c8815p-1, -0x1.4a41d560c08ccp-3},
	{0x1.fffffffffffffp1023, 0x1.452fc98b34e97p-8, -0x1.fffe62ecfab75p-1, -0x1.4530cfe729484p-8},
};

static void test_huge_arguments(void)
{
	for (int i = 0; i < 4; ++i)
	{
		const int n = 1;
		const double x = huge_doubles[i].x;
		const float xf = (float)huge_floats[i].x;
		double out[2];
		float outf[2], sine;
		vvcosisin((__double_complex_t *)(void *)out, &x, &n);
		vvcosisinf((__float_complex_t *)(void *)outf, &xf, &n);
		vvsinf(&sine, &xf, &n);
		assert(error_d(out[0], huge_doubles[i].cosine) <= 2);
		assert(error_d(out[1], huge_doubles[i].sine) <= 2);
		assert(error_f(outf[0], huge_floats[i].cosine) <= 2);
		assert(error_f(outf[1], huge_floats[i].sine) <= 2);
		assert(error_f(sine, huge_floats[i].sine) <= 2);
	}
}

int main(void)
{
	test_huge_arguments();
	UNARY(cbrt, cbrtl);
	UNARY(fabs, fabsl);
	UNARY(log, logl);
	UNARY(log1p, log1pl);
	BINARY(atan2, atan2l);
	BINARY(div, divide);
	BINARY(pow, power);
	model_d("vvnextafter", NULL, vvnextafter, NULL, toward_d, 0, 0);
	model_f("vvnextafterf", NULL, vvnextafterf, NULL, toward_f, 0, 0);
	model_d("vvpows", NULL, vvpows, NULL, power, 1, 0);
	model_f("vvpowsf", NULL, vvpowsf, NULL, power, 1, 0);
	model_d("vvcosisin", cosisin_d, NULL, cos_model, NULL, 0, 1);
	model_f("vvcosisinf", cosisin_f, NULL, cos_model, NULL, 0, 1);
	model_f("vvexpf", vvexpf, NULL, expl, NULL, 0, 0);
	model_f("vvsinf", vvsinf, NULL, sin_model, NULL, 0, 0);
	return 0;
}
