/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <libvMisc/libvMisc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

#define MATCH_NUMBER(actual, expected) \
	(isnan(expected) ? isnan(actual) : \
	 ((actual) == (expected) && ((expected) != 0 || !!signbit(actual) == !!signbit(expected))))

#define DEFINE_CHECKERS(type, suffix, sine, cosine) \
	typedef void (*unary_##suffix)(type *, const type *, const int *); \
	typedef void (*binary_##suffix)(type *, const type *, const type *, const int *); \
	typedef void (*sincos_##suffix)(type *, type *, const type *, const int *); \
	static void check_unary_##suffix(unary_##suffix fn, type (*scalar)(type)) \
	{ \
		const type input[] = {0, -0.0, 0.25, -0.75, 1, 1.25, 8, -8, INFINITY, -INFINITY, NAN}; \
		const int n = sizeof(input) / sizeof(input[0]); \
		const int zero = 0, negative = -1; \
		type output[sizeof(input) / sizeof(input[0]) + 1]; \
		output[n] = 77; \
		fn(output, input, &n); \
		for (int i = 0; i < n; ++i) { \
			const type expected = scalar(input[i]); \
			CHECK(MATCH_NUMBER(output[i], expected)); \
		} \
		CHECK(output[n] == 77); \
		memcpy(output, input, sizeof(input)); \
		fn(output, output, &n); \
		for (int i = 0; i < n; ++i) { \
			const type expected = scalar(input[i]); \
			CHECK(MATCH_NUMBER(output[i], expected)); \
		} \
		fn(output + n, NULL, &zero); \
		fn(output + n, NULL, &negative); \
		fn(output + n, NULL, NULL); \
		CHECK(output[n] == 77); \
	} \
	static void check_binary_##suffix(binary_##suffix fn, type (*scalar)(type, type)) \
	{ \
		const type first[] = {3, 5, 7, -7, 0, -0.0, INFINITY, NAN, 0.25}; \
		const type second[] = {2, -2, 2, 2, -0.0, 2, 2, INFINITY, -1.25}; \
		const int n = sizeof(first) / sizeof(first[0]); \
		const int zero = 0; \
		type output[sizeof(first) / sizeof(first[0]) + 1]; \
		output[n] = 77; \
		fn(output, first, second, &n); \
		for (int i = 0; i < n; ++i) { \
			const type expected = scalar(first[i], second[i]); \
			CHECK(MATCH_NUMBER(output[i], expected)); \
		} \
		CHECK(output[n] == 77); \
		memcpy(output, first, sizeof(first)); \
		fn(output, output, second, &n); \
		for (int i = 0; i < n; ++i) { \
			const type expected = scalar(first[i], second[i]); \
			CHECK(MATCH_NUMBER(output[i], expected)); \
		} \
		memcpy(output, second, sizeof(second)); \
		fn(output, first, output, &n); \
		for (int i = 0; i < n; ++i) { \
			const type expected = scalar(first[i], second[i]); \
			CHECK(MATCH_NUMBER(output[i], expected)); \
		} \
		fn(output + n, NULL, NULL, &zero); \
		CHECK(output[n] == 77); \
	} \
	static void check_sincos_##suffix(sincos_##suffix fn) \
	{ \
		const type input[] = {0, -0.0, 0.25, -0.75, 1, 2, INFINITY, NAN, -8}; \
		const int n = sizeof(input) / sizeof(input[0]); \
		const int zero = 0; \
		type s[sizeof(input) / sizeof(input[0]) + 1]; \
		type c[sizeof(input) / sizeof(input[0]) + 1]; \
		const type *variants[] = {input, s, c}; \
		s[n] = c[n] = 77; \
		for (unsigned variant = 0; variant < sizeof(variants) / sizeof(variants[0]); ++variant) { \
			memcpy(s, input, sizeof(input)); \
			memcpy(c, input, sizeof(input)); \
			fn(s, c, variants[variant], &n); \
			for (int i = 0; i < n; ++i) { \
				const type es = sine(input[i]), ec = cosine(input[i]); \
				CHECK(MATCH_NUMBER(s[i], es)); \
				CHECK(MATCH_NUMBER(c[i], ec)); \
			} \
		} \
		fn(s + n, c + n, NULL, &zero); \
		CHECK(s[n] == 77 && c[n] == 77); \
	}

DEFINE_CHECKERS(double, d, sin, cos)
DEFINE_CHECKERS(float, f, sinf, cosf)

#define CHECK_ALL_ALIASES(checker, name, upper, ...) do { \
	checker(name, __VA_ARGS__); \
	checker(name##_, __VA_ARGS__); \
	checker(upper, __VA_ARGS__); \
	checker(upper##_, __VA_ARGS__); \
} while (0)

#define CHECK_ALL_SINCOS(checker, name, upper) do { \
	checker(name); \
	checker(name##_); \
	checker(upper); \
	checker(upper##_); \
} while (0)

static double reciprocal(double value) { return 1.0 / value; }
static float reciprocal_f(float value) { return 1.0f / value; }
static double reciprocal_sqrt(double value) { return 1.0 / sqrt(value); }
static float reciprocal_sqrt_f(float value) { return 1.0f / sqrtf(value); }
static double exponent_first(double exponent, double base) { return pow(base, exponent); }
static float exponent_first_f(float exponent, float base) { return powf(base, exponent); }

int main(void)
{
	CHECK_ALL_ALIASES(check_unary_d, vvacos, VVACOS, acos);
	CHECK_ALL_ALIASES(check_unary_f, vvacosf, VVACOSF, acosf);
	CHECK_ALL_ALIASES(check_unary_d, vvacosh, VVACOSH, acosh);
	CHECK_ALL_ALIASES(check_unary_f, vvacoshf, VVACOSHF, acoshf);
	CHECK_ALL_ALIASES(check_unary_d, vvasin, VVASIN, asin);
	CHECK_ALL_ALIASES(check_unary_f, vvasinf, VVASINF, asinf);
	CHECK_ALL_ALIASES(check_unary_d, vvasinh, VVASINH, asinh);
	CHECK_ALL_ALIASES(check_unary_f, vvasinhf, VVASINHF, asinhf);
	CHECK_ALL_ALIASES(check_unary_d, vvatan, VVATAN, atan);
	CHECK_ALL_ALIASES(check_unary_f, vvatanf, VVATANF, atanf);
	CHECK_ALL_ALIASES(check_unary_d, vvatanh, VVATANH, atanh);
	CHECK_ALL_ALIASES(check_unary_f, vvatanhf, VVATANHF, atanhf);
	CHECK_ALL_ALIASES(check_unary_d, vvceil, VVCEIL, ceil);
	CHECK_ALL_ALIASES(check_unary_f, vvceilf, VVCEILF, ceilf);
	CHECK_ALL_ALIASES(check_binary_d, vvcopysign, VVCOPYSIGN, copysign);
	CHECK_ALL_ALIASES(check_binary_f, vvcopysignf, VVCOPYSIGNF, copysignf);
	CHECK_ALL_ALIASES(check_unary_d, vvcos, VVCOS, cos);
	CHECK_ALL_ALIASES(check_unary_f, vvcosf, VVCOSF, cosf);
	CHECK_ALL_ALIASES(check_unary_d, vvcosh, VVCOSH, cosh);
	CHECK_ALL_ALIASES(check_unary_f, vvcoshf, VVCOSHF, coshf);
	CHECK_ALL_ALIASES(check_unary_d, vvexp, VVEXP, exp);
	CHECK_ALL_ALIASES(check_unary_d, vvexp2, VVEXP2, exp2);
	CHECK_ALL_ALIASES(check_unary_f, vvexp2f, VVEXP2F, exp2f);
	CHECK_ALL_ALIASES(check_unary_d, vvexpm1, VVEXPM1, expm1);
	CHECK_ALL_ALIASES(check_unary_f, vvexpm1f, VVEXPM1F, expm1f);
	CHECK_ALL_ALIASES(check_unary_d, vvfloor, VVFLOOR, floor);
	CHECK_ALL_ALIASES(check_unary_f, vvfloorf, VVFLOORF, floorf);
	CHECK_ALL_ALIASES(check_binary_d, vvfmod, VVFMOD, fmod);
	CHECK_ALL_ALIASES(check_binary_f, vvfmodf, VVFMODF, fmodf);
	CHECK_ALL_ALIASES(check_unary_d, vvint, VVINT, trunc);
	CHECK_ALL_ALIASES(check_unary_f, vvintf, VVINTF, truncf);
	CHECK_ALL_ALIASES(check_unary_d, vvlog10, VVLOG10, log10);
	CHECK_ALL_ALIASES(check_unary_d, vvlog2, VVLOG2, log2);
	CHECK_ALL_ALIASES(check_unary_d, vvlogb, VVLOGB, logb);
	CHECK_ALL_ALIASES(check_unary_f, vvlogbf, VVLOGBF, logbf);
	CHECK_ALL_ALIASES(check_binary_d, vvpow, VVPOW, exponent_first);
	CHECK_ALL_ALIASES(check_binary_f, vvpowf, VVPOWF, exponent_first_f);
	CHECK_ALL_ALIASES(check_unary_d, vvrec, VVREC, reciprocal);
	CHECK_ALL_ALIASES(check_unary_f, vvrecf, VVRECF, reciprocal_f);
	CHECK_ALL_ALIASES(check_binary_d, vvremainder, VVREMAINDER, remainder);
	CHECK_ALL_ALIASES(check_binary_f, vvremainderf, VVREMAINDERF, remainderf);
	CHECK_ALL_ALIASES(check_unary_d, vvrsqrt, VVRSQRT, reciprocal_sqrt);
	CHECK_ALL_ALIASES(check_unary_f, vvrsqrtf, VVRSQRTF, reciprocal_sqrt_f);
	CHECK_ALL_ALIASES(check_unary_d, vvsin, VVSIN, sin);
	CHECK_ALL_SINCOS(check_sincos_d, vvsincos, VVSINCOS);
	CHECK_ALL_SINCOS(check_sincos_f, vvsincosf, VVSINCOSF);
	CHECK_ALL_ALIASES(check_unary_f, vvsinf, VVSINF, sinf);
	CHECK_ALL_ALIASES(check_unary_d, vvsinh, VVSINH, sinh);
	CHECK_ALL_ALIASES(check_unary_f, vvsinhf, VVSINHF, sinhf);
	CHECK_ALL_ALIASES(check_unary_d, vvsqrt, VVSQRT, sqrt);
	CHECK_ALL_ALIASES(check_unary_f, vvsqrtf, VVSQRTF, sqrtf);
	CHECK_ALL_ALIASES(check_unary_d, vvtan, VVTAN, tan);
	CHECK_ALL_ALIASES(check_unary_f, vvtanf, VVTANF, tanf);
	CHECK_ALL_ALIASES(check_unary_d, vvtanh, VVTANH, tanh);

	const int two = 2;
	const double first[] = {3, 7};
	const double second[] = {2, 2};
	double result[2];
	vvpow(result, first, second, &two);
	CHECK(result[0] == 8 && result[1] == 128);
	vvremainder(result, first, second, &two);
	CHECK(result[0] == -1 && result[1] == -1);
	vvfmod(result, first, second, &two);
	CHECK(result[0] == 1 && result[1] == 1);
	vvcopysign(result, (double[]){2.5, 0.0}, (double[]){-1.0, -0.0}, &two);
	CHECK(result[0] == -2.5 && result[1] == 0.0 && signbit(result[1]));

	puts("PASS all 54 scalar-backed vForce routines and 216 canonical/legacy names");
	puts("PASS in-place operands, zero/negative lengths, output bounds, signed zero, NaN and infinity");
	return 0;
}
