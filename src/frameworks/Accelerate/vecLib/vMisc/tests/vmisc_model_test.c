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
					ulp = fmaxl(ulp, error_##suffix(out[2 * i + 1], sinl(x[i]))); \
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

static void cosisin_d(double *out, const double *input, const int *count)
{
	vvcosisin((__double_complex_t *)(void *)out, input, count);
}

static void cosisin_f(float *out, const float *input, const int *count)
{
	vvcosisinf((__float_complex_t *)(void *)out, input, count);
}

int main(void)
{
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
	model_d("vvcosisin", cosisin_d, NULL, cosl, NULL, 0, 1);
	model_f("vvcosisinf", cosisin_f, NULL, cosl, NULL, 0, 1);
	model_f("vvexpf", vvexpf, NULL, expl, NULL, 0, 0);
	model_f("vvsinf", vvsinf, NULL, sinl, NULL, 0, 0);
	return 0;
}
