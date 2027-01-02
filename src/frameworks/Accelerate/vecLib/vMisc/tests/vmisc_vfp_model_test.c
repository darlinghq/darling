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

#include <libvMisc/vForce.h>

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { random_cases = 1024 };
static uint32_t state = 0xc3ac3212;

static uint32_t random_word(void)
{
	state ^= state << 13;
	state ^= state >> 17;
	return state ^= state << 5;
}

static float sample(uint32_t bits)
{
	float value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

static long double max_error(const char *name, float actual, long double expected, long double max)
{
	const float rounded = (float)expected;
	long double error = INFINITY;
	if (isnan(rounded))
		error = isnan(actual) ? 0 : INFINITY;
	else if (isinf(rounded))
		error = actual == rounded ? 0 : INFINITY;
	else if (rounded == 0 && actual == 0)
	{
		error = !!signbit(actual) == !!signbit(rounded) ? 0 : INFINITY;
	}
	else if (isfinite(actual))
	{
		float neighbor = nextafterf(rounded, expected < rounded ? -INFINITY : INFINITY);
		if (!isfinite(neighbor))
			neighbor = nextafterf(rounded, 0);
		error = fabsl(actual - expected) / fabsl((long double)neighbor - rounded);
	}
	if (!(error <= 2))
	{
		fprintf(stderr, "%s got %a expected %La, error %Lf ULP\n", name, actual, expected, error);
		exit(1);
	}
	return fmaxl(error, max);
}

/* The reference of the sweep is the double function: sinl, cosl and tanl reduce a large argument
 * wrongly, on macOS too. The fixed points of test_huge_arguments() do not depend on our libm. */
static long double sin_model(long double x) { return sin((double)x); }
static long double cos_model(long double x) { return cos((double)x); }
static long double tan_model(long double x) { return tan((double)x); }

static long double reciprocal(long double x) { return 1 / x; }
static long double rsqrtl_model(long double x) { return 1 / sqrtl(x); }
static long double divide_model(long double x, long double y) { return x / y; }
static long double nextafter_model(long double x, long double y) { return nextafterf((float)x, (float)y); }
static long double nearest_model(long double x) { return nearbyintl(x); }

static const long double pi = 3.141592653589793238462643383279502884L;

static long double sinpi_model(long double x)
{
	if (!isfinite(x)) return NAN;
	int half_turns;
	const long double f = remquol(x, 1, &half_turns);
	if (f == 0) return (half_turns % 2) ? -f : f;
	if (fabsl(f) == .5L) return (half_turns % 2) ? -copysignl(1,f) : copysignl(1,f);
	return (half_turns % 2 ? -1 : 1) * sinl(pi * f);
}

// macOS 26.7.3 gives +0 at every integer
static long double vsinpif_model(long double x)
{
	const long double r = sinpi_model(x);
	return r == 0 ? 0 : r;
}

static long double cospi_model(long double x)
{
	if (!isfinite(x)) return NAN;
	int half_turns;
	const long double f = remquol(x, 1, &half_turns);
	if (fabsl(f) == .5L) return 0;
	return (half_turns % 2 ? -1 : 1) * cosl(pi * f);
}

static long double tanpi_model(long double x)
{
	const long double t = sinpi_model(x) / cospi_model(x);
	return t == 0 ? 0.0L : t;
}

struct Unary {
	const char *name;
	vFloat (*func)(vFloat);
	long double (*reference)(long double);
	long double max;
};
#define UNARY(name, ref) {#name, name, ref, 0}
static struct Unary unary[] = {
	UNARY(vacosf, acosl), UNARY(vacoshf, acoshl), UNARY(vasinf, asinl),
	UNARY(vasinhf, asinhl), UNARY(vatanf, atanl), UNARY(vatanhf, atanhl),
	UNARY(vceilf, ceill), UNARY(vcosf, cos_model), UNARY(vcoshf, coshl),
	UNARY(vcospif, cospi_model), UNARY(vexp2f, exp2l), UNARY(vexpf, expl),
	UNARY(vexpm1f, expm1l), UNARY(vfabf, fabsl), UNARY(vfabsf, fabsl),
	UNARY(vfloorf, floorl), UNARY(vintf, truncl), UNARY(vlog10f, log10l),
	UNARY(vlog1pf, log1pl), UNARY(vlog2f, log2l), UNARY(vlogbf, logbl),
	UNARY(vlogf, logl), UNARY(vnintf, nearest_model), UNARY(vrecf, reciprocal),
	UNARY(vrsqrtf, rsqrtl_model), UNARY(vsinf, sin_model), UNARY(vsinhf, sinhl),
	UNARY(vsinpif, vsinpif_model), UNARY(vsqrtf, sqrtl),
	UNARY(vtanf, tan_model), UNARY(vtanhf, tanhl), UNARY(vtanpif, tanpi_model),
	UNARY(vtruncf, truncl),
};

struct Binary {
	const char *name;
	vFloat (*func)(vFloat, vFloat);
	long double (*reference)(long double, long double);
	long double max;
};
#define BINARY(name, ref) {#name, name, ref, 0}
static struct Binary binary[] = {
	BINARY(vatan2f, atan2l), BINARY(vcopysignf, copysignl), BINARY(vdivf, divide_model),
	BINARY(vfmodf, fmodl), BINARY(vnextafterf, nextafter_model), BINARY(vpowf, powl),
	BINARY(vremainderf, remainderl),
};

static uint32_t classify_model(float x)
{
	if (isnan(x)) return 1;
	if (isinf(x)) return 2;
	if (x == 0) return 3;
	return fabsf(x) >= FLT_MIN ? 4 : 5;
}

static void test_atan2_operand_order(void)
{
	const vFloat y = {0.5f,-1.5f,2,4}, x = {3,2,-1,-5};
	const vFloat angle = vatan2f(y, x);
	if (fabsf(angle[0] - 0x1.52397ap-3f) > FLT_EPSILON ||
		fabsf(angle[1] + 0x1.4978fap-1f) > FLT_EPSILON)
		exit(1);
}

static void test_quirk_remquo_quotient(void)
{
	const vFloat x = {257, 259, -259, 1}, y = {2, 2, 2, 0};
	vUInt32 q;
	const vFloat rem = vremquof(x, y, &q);
	if (rem[0] != 1 || rem[1] != -1 || rem[2] != 1 || !isnan(rem[3]) ||
		q[0] != 128 || q[1] != 130 || q[2] != (uint32_t)-130 || q[3] != 0)
		exit(1);
}

/* Sine, cosine and tangent of arguments above 2^63, calculated from the exact value of the argument in
 * 500-digit decimal arithmetic (pi by Machin's formula, Taylor series) and rounded to double. */
static const struct { float x; double sine, cosine, tangent; } huge_arguments[] = {
	{0x1p64, 0x1.82a353118793dp-6, -0x1.ffdb7fa3fe34dp-1, -0x1.82bee572e2ac9p-6},
	{0x1.8p80, -0x1.ffddab30c6c19p-1, 0x1.76f854ec63169p-6, -0x1.5d7631ce122ddp+5},
	{0x1.fffffep127, -0x1.0b33665089575p-1, 0x1.b4bf2c79bdfcep-1, -0x1.393d94b4988c2p-1},
	{-0x1.fap100, 0x1.0b73db3188782p-3, 0x1.fb9d861525e0ap-1, 0x1.0dc34456ad3b1p-3},
};

static void test_huge_arguments(void)
{
	for (unsigned i = 0; i < sizeof(huge_arguments)/sizeof(huge_arguments[0]); ++i)
	{
		const float a = huge_arguments[i].x;
		const vFloat x = {a, a, a, a};
		vFloat cosine;
		const vFloat sine = vsincosf(x, &cosine);
		max_error("vsinf", vsinf(x)[0], huge_arguments[i].sine, 0);
		max_error("vcosf", vcosf(x)[0], huge_arguments[i].cosine, 0);
		max_error("vtanf", vtanf(x)[0], huge_arguments[i].tangent, 0);
		max_error("vsincosf", sine[0], huge_arguments[i].sine, 0);
		max_error("vsincosf", cosine[0], huge_arguments[i].cosine, 0);
	}
}

int main(void)
{
	const float edges[] = { NAN, -NAN, INFINITY, -INFINITY, 0, -0.0f, FLT_TRUE_MIN,
		-FLT_TRUE_MIN, FLT_MIN, -FLT_MIN, FLT_MAX, -FLT_MAX, -1, 1, -0.5f, 0.5f,
		2, -2, 1.5f, -1.5f, 257, -259 };
	enum { edge_count = sizeof(edges)/sizeof(edges[0]) };
	long double power_error = 0, scale_error = 0, rem_error = 0, sincos_error = 0;
	uint32_t table[97];
	test_atan2_operand_order();
	test_quirk_remquo_quotient();
	test_huge_arguments();
	for (unsigned j = 0; j < sizeof(table)/sizeof(table[0]); ++j)
		table[j] = random_word();
	for (int trial = -edge_count; trial < random_cases; ++trial)
	{
		vFloat x, y;
		vSInt32 exponent, indices;
		for (int lane = 0; lane < 4; ++lane)
		{
			if (trial < 0)
			{
				x[lane] = edges[(-trial + lane) % edge_count];
				y[lane] = edges[(-trial * (lane + 1) + 1) % edge_count];
			}
			else
			{
				x[lane] = sample(random_word());
				y[lane] = sample(random_word());
				if (trial & 1)
					x[lane] = ((int32_t)(random_word() >> 16) - 32768) / 4096.f;
				if (trial & 2)
					y[lane] = ((int32_t)(random_word() >> 16) - 32768) / 4096.f;
			}
			exponent[lane] = trial < 0 && lane < 2 ?
				(lane ? INT32_MAX : INT32_MIN) : (int)(random_word() % 401) - 200;
			indices[lane] = (int)(random_word() % (sizeof(table)/sizeof(table[0])));
		}
		for (unsigned j = 0; j < sizeof(unary)/sizeof(unary[0]); ++j)
		{
			struct Unary *test = unary + j;
			const vFloat out = test->func(x);
			for (int k = 0; k < 4; ++k)
				test->max = max_error(test->name, out[k], test->reference(x[k]), test->max);
		}
		for (unsigned j = 0; j < sizeof(binary)/sizeof(binary[0]); ++j)
		{
			struct Binary *test = binary + j;
			const vFloat out = test->func(x, y);
			for (int k = 0; k < 4; ++k)
				test->max = max_error(test->name, out[k], test->reference(x[k], y[k]), test->max);
		}
		vUInt32 quotient;
		vFloat cosine;
		const vFloat power = vipowf(x, exponent), scale = vscalbf(x, exponent);
		const vFloat rem = vremquof(x, y, &quotient), sine = vsincosf(x, &cosine);
		const vUInt32 sign = vsignbitf(x), classification = vclassifyf(x);
		const vUInt32 looked_up = vtablelookup(indices, table);
		for (int lane = 0; lane < 4; ++lane)
		{
			const long double remainder_ref = remainderl(x[lane], y[lane]);
			const long double exact_q = roundl(((long double)x[lane] - remainder_ref) / y[lane]);
			power_error = max_error("vipowf", power[lane], powl(x[lane], exponent[lane]), power_error);
			scale_error = max_error("vscalbf", scale[lane], scalbnl(x[lane], exponent[lane]), scale_error);
			rem_error = max_error("vremquof", rem[lane], remainder_ref, rem_error);
			sincos_error = max_error("vsincosf", sine[lane], sin_model(x[lane]), sincos_error);
			sincos_error = max_error("vsincosf", cosine[lane], cos_model(x[lane]), sincos_error);
			if (sign[lane] != (uint32_t)!!signbit(x[lane]) ||
				classification[lane] != classify_model(x[lane]) ||
				looked_up[lane] != table[indices[lane]] ||
				(exact_q >= INT32_MIN && exact_q <= INT32_MAX && quotient[lane] != (uint32_t)(int32_t)exact_q))
				return 1;
		}
	}
	for (unsigned j = 0; j < sizeof(unary)/sizeof(unary[0]); ++j)
		printf("%s %.6Lf ULP\n", unary[j].name, unary[j].max);
	for (unsigned j = 0; j < sizeof(binary)/sizeof(binary[0]); ++j)
		printf("%s %.6Lf ULP\n", binary[j].name, binary[j].max);
	printf("vipowf %.6Lf ULP\nvscalbf %.6Lf ULP\nvremquof %.6Lf ULP\nvsincosf %.6Lf ULP\n",
		power_error, scale_error, rem_error, sincos_error);
	puts("vsignbitf exact\nvclassifyf exact\nvtablelookup exact");
	return 0;
}
