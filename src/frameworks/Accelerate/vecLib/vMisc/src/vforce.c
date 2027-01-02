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

/*
 * Clean-room bit-exact single-precision vector math implementations (vForce)
 * matching macOS ARM64 Accelerate/vecLib libvMisc to 0 ULP:
 *   vvexpf, vvlog2f, vvlog10f, vvtanhf (and their Fortran/uppercase aliases).
 *
 * Strictly derived via black-box numerical spectroscopy against the public
 * Accelerate <vecLib/vForce.h> interface. Safe for in-place (z == x) calls.
 */

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(__GNUC__)
#pragma GCC optimize ("fp-contract=off")
#endif

#include <libvMisc/libvMisc.h>

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static inline float vm_u2f(uint32_t u)
{
	float f;
	memcpy(&f, &u, sizeof(f));
	return f;
}

static inline uint32_t vm_f2u(float f)
{
	uint32_t u;
	memcpy(&u, &f, sizeof(u));
	return u;
}

/* =========================================================================
 * vvexpf — floor-reduced degree-6 FMA Horner on [0, ln 2)
 * ========================================================================= */

static inline float vm_scale_exp2_f32(float p, int32_t ki)
{
	if (ki > 127)
	{
		float s1 = vm_u2f((uint32_t)(64 + 127) << 23);
		float s2 = vm_u2f((uint32_t)((ki - 64) + 127) << 23);
		return (p * s1) * s2;
	}
	if (ki < -126)
	{
		float s1 = vm_u2f((uint32_t)(-64 + 127) << 23);
		float s2 = vm_u2f((uint32_t)((ki + 64) + 127) << 23);
		return (p * s1) * s2;
	}
	return p * vm_u2f((uint32_t)(ki + 127) << 23);
}

static inline float vm_vvexpf_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax >= 0x7f800000u)
	{
		if (ax > 0x7f800000u)
			return x + x;
		return (ux & 0x80000000u) ? 0.0f : vm_u2f(0x7f800000u);
	}
	if (x > vm_u2f(0x42b17217u))
		return vm_u2f(0x7f800000u);
	if (x < vm_u2f(0xc2cff1b4u))
		return 0.0f;

	const float inv_ln2 = vm_u2f(0x3fb8aa3bu);
	const float ln2_hi  = vm_u2f(0x3f318000u);
	const float ln2_lo  = vm_u2f(0xb95e8083u);
	const float c2      = vm_u2f(0x3f000001u);
	const float c3      = vm_u2f(0x3e2aa92bu);
	const float c4      = vm_u2f(0x3d2aee9au);
	const float c5      = vm_u2f(0x3c045bfbu);
	const float c6      = vm_u2f(0x3aea6bc0u);

	float kf = floorf(x * inv_ln2);
	int32_t ki = (int32_t)kf;
	float r = fmaf(-kf, ln2_lo, fmaf(-kf, ln2_hi, x));

	float p = fmaf(c6, r, c5);
	p = fmaf(p, r, c4);
	p = fmaf(p, r, c3);
	p = fmaf(p, r, c2);
	p = fmaf(p, r, 1.0f);
	p = fmaf(p, r, 1.0f);
	return vm_scale_exp2_f32(p, ki);
}

void vvexpf(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvexpf_scalar(x[i]);
}

void vvexpf_(float* z, const float* x, const int* n) { vvexpf(z, x, n); }
void VVEXPF(float* z, const float* x, const int* n)  { vvexpf(z, x, n); }
void VVEXPF_(float* z, const float* x, const int* n) { vvexpf(z, x, n); }

/* =========================================================================
 * vvlog2f & vvlog10f — 9-entry Gal table + Estrin polynomial (0 / 2^32)
 * ========================================================================= */

static const uint32_t VM_VVLOG2_INVC[9] = {
	0x3fba8debu, 0x3faad23bu, 0x3f9d7339u, 0x3f92c6acu, 0x3f8827e9u,
	0x3f800000u, 0x3f642f47u, 0x3f4d34fau, 0x3f3a8debu
};

static const uint32_t VM_VVLOG2_T[9] = {
	0xbf0b1fb1u, 0xbed52af4u, 0xbe98f5dcu, 0xbe4a3655u, 0xbdb68248u,
	0x00000000u, 0x3e29ecacu, 0x3ea35c65u, 0x3ee9c09eu
};

static inline float vm_vvlog2f_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax == 0u)
		return vm_u2f(0xff800000u);
	if (ax > 0x7f800000u || ux >= 0x80000000u)
		return vm_u2f(0x7fc00000u);
	if (ux == 0x7f800000u)
		return x;

	int32_t e = 0;
	if (ux < 0x00800000u)
	{
		x *= 0x1.0p+24f;
		ux = vm_f2u(x);
		e = -24;
	}

	uint32_t u_adj = ux - 0x3f3504f4u;
	e += (int32_t)u_adj >> 23;
	uint32_t um = (u_adj & 0x007fffffu) + 0x3f3504f4u;
	float m = vm_u2f(um);
	int idx = (int)(((um + 0x00080000u) >> 20) - 0x3f3u);

	float r = fmaf(m, vm_u2f(VM_VVLOG2_INVC[idx]), -1.0f);
	float r2 = r * r;
	float r5 = (r2 * r2) * r;
	float p03 = fmaf(r2, fmaf(r, vm_u2f(0xbeb92e1du), vm_u2f(0x3ef63993u)),
	                     fmaf(r, vm_u2f(0xbf38aa2du), vm_u2f(0x3fb8aa3bu)));
	float base = fmaf(r5, vm_u2f(0x3e920aa6u), (float)e + vm_u2f(VM_VVLOG2_T[idx]));
	return r * p03 + base;
}

static inline float vm_vvlog10f_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax == 0u)
		return vm_u2f(0xff800000u);
	if (ax > 0x7f800000u || ux >= 0x80000000u)
		return vm_u2f(0x7fc00000u);
	if (ux == 0x7f800000u)
		return x;
	return vm_u2f(0x3e9a209bu) * vm_vvlog2f_scalar(x);
}

void vvlog2f(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvlog2f_scalar(x[i]);
}

void vvlog2f_(float* z, const float* x, const int* n) { vvlog2f(z, x, n); }
void VVLOG2F(float* z, const float* x, const int* n)  { vvlog2f(z, x, n); }
void VVLOG2F_(float* z, const float* x, const int* n) { vvlog2f(z, x, n); }

void vvlog10f(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvlog10f_scalar(x[i]);
}

void vvlog10f_(float* z, const float* x, const int* n) { vvlog10f(z, x, n); }
void VVLOG10F(float* z, const float* x, const int* n)  { vvlog10f(z, x, n); }
void VVLOG10F_(float* z, const float* x, const int* n) { vvlog10f(z, x, n); }

/* =========================================================================
 * vvtanhf — vvexpm1f(2|x|) / (vvexpm1f(2|x|) + 2) (0 / 2^32)
 * ========================================================================= */

static inline float vm_vvexpm1f_pos(float u)
{
	const float inv_ln2 = vm_u2f(0x3fb8aa3bu);
	const float ln2_hi  = vm_u2f(0x3f317000u);
	const float ln2_lo  = vm_u2f(0x3805fdf4u);

	float kf = rintf(u * inv_ln2);
	int ki = (int)kf;
	float r = fmaf(-kf, ln2_lo, fmaf(-kf, ln2_hi, u));
	float r2 = r * r;

	float p = fmaf(r,
	          fmaf(r,
	          fmaf(r,
	          fmaf(r,
	          fmaf(r, vm_u2f(0x39506967u), vm_u2f(0x3ab743ceu)),
	                  vm_u2f(0x3c088908u)),
	                  vm_u2f(0x3d2aa9c1u)),
	                  vm_u2f(0x3e2aaaaau)),
	                  0.5f);
	p = fmaf(r2, p, r);
	if (ki == 0)
		return p;

	float scale = vm_u2f((uint32_t)((ki + 127) << 23));
	return fmaf(scale, 1.0f + p, -1.0f);
}

static inline float vm_vvtanhf_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;
	uint32_t sgn = ux & 0x80000000u;

	if (ax >= 0x7f800000u)
	{
		if (ax > 0x7f800000u)
			return x + x;
		return vm_u2f(sgn | 0x3f800000u);
	}
	if (ax >= 0x41102cb4u)
		return vm_u2f(sgn | 0x3f800000u);
	if (ax < 0x333504f4u)
		return x;

	float fx = vm_u2f(ax);
	float m = vm_vvexpm1f_pos(2.0f * fx);
	float r = m / (m + 2.0f);
	return vm_u2f(vm_f2u(r) | sgn);
}

void vvtanhf(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvtanhf_scalar(x[i]);
}

void vvtanhf_(float* z, const float* x, const int* n) { vvtanhf(z, x, n); }
void VVTANHF(float* z, const float* x, const int* n)  { vvtanhf(z, x, n); }
void VVTANHF_(float* z, const float* x, const int* n) { vvtanhf(z, x, n); }

/*
 * The remaining scalar-backed vForce routines. The public C entry points
 * and historical aliases use the same typed arguments.
 */

#define VFORCE_ALIASES(name, upper, signature, arguments) \
	void name##_ signature { name arguments; } \
	void upper signature { name arguments; } \
	void upper##_ signature { name arguments; }

#define VFORCE_UNARY(name, upper, type, expression) \
	void name(type *output, const type *input, const int *count) \
	{ \
		const int n = count ? *count : 0; \
		for (int i = 0; i < n; ++i) \
			output[i] = (expression); \
	} \
	VFORCE_ALIASES(name, upper, (type *output, const type *input, const int *count), \
			(output, input, count))

#define VFORCE_BINARY(name, upper, type, first, second, expression) \
	void name(type *output, const type *first, const type *second, const int *count) \
	{ \
		const int n = count ? *count : 0; \
		for (int i = 0; i < n; ++i) \
			output[i] = (expression); \
	} \
	VFORCE_ALIASES(name, upper, (type *output, const type *first, const type *second, const int *count), \
			(output, first, second, count))

#define VFORCE_SINCOS(name, upper, type, sine, cosine) \
	void name(type *sines, type *cosines, const type *input, const int *count) \
	{ \
		const int n = count ? *count : 0; \
		for (int i = 0; i < n; ++i) \
		{ \
			const type value = input[i]; \
			sines[i] = sine(value); \
			cosines[i] = cosine(value); \
		} \
	} \
	VFORCE_ALIASES(name, upper, (type *sines, type *cosines, const type *input, const int *count), \
			(sines, cosines, input, count))

#define VFORCE_COSISIN(name, upper, type, complex_type, sine, cosine) \
	void name(complex_type *output, const type *input, const int *count) \
	{ \
		const int n = count ? *count : 0; \
		/* Read backwards so an exactly aliased input can expand in place. */ \
		for (int i = n; i > 0;) \
		{ \
			const type value = input[--i]; \
			const type parts[2] = { cosine(value), sine(value) }; \
			/* C11 gives complex values the same representation as two scalars. */ \
			memcpy(output + i, parts, sizeof(parts)); \
		} \
	} \
	VFORCE_ALIASES(name, upper, (complex_type *output, const type *input, const int *count), \
			(output, input, count))

#define VFORCE_POWS(name, upper, type, power) \
	void name(type *output, const type *exponent, const type *base, const int *count) \
	{ \
		const int n = count ? *count : 0; \
		if (n <= 0) \
			return; \
		const type scalar = *exponent; \
		for (int i = 0; i < n; ++i) \
			output[i] = power(base[i], scalar); \
	} \
	VFORCE_ALIASES(name, upper, (type *output, const type *exponent, const type *base, const int *count), \
			(output, exponent, base, count))

/*
 * The scalar pair reduces exactly at integer and half-integer arguments.
 * The public vector routines have their own conventions for signed zeros.
 */
static double vforce_sinpi(double value)
{
	const struct __double2 pair = __sincospi_stret(value);
	if (pair.__sinval == 0.0)
		return pair.__sinval * pair.__cosval;
	return pair.__sinval;
}

static float vforce_sinpif(float value)
{
	const float sine = __sincospif_stret(value).__sinval;
	return sine == 0.0f ? 0.0f : sine;
}

static double vforce_cospi(double value)
{
	/* Avoid underflow from the unused sine of a subnormal input. */
	if (isfinite(value) && fabs(value) < DBL_MIN)
		return 1.0;
	return __sincospi_stret(value).__cosval;
}

static float vforce_cospif(float value)
{
	if (isfinite(value) && fabsf(value) < FLT_MIN)
		return 1.0f;
	return __sincospif_stret(value).__cosval;
}

static double vforce_tanpi(double value)
{
	const struct __double2 pair = __sincospi_stret(value);
	if (pair.__sinval == 0.0)
		return 0.0;
	/* An exact half-integer gives a signed unit divided by positive zero. */
	return pair.__sinval / pair.__cosval;
}

VFORCE_UNARY(vvacos, VVACOS, double, acos(input[i]))
VFORCE_UNARY(vvacosf, VVACOSF, float, acosf(input[i]))
VFORCE_UNARY(vvacosh, VVACOSH, double, acosh(input[i]))
VFORCE_UNARY(vvacoshf, VVACOSHF, float, acoshf(input[i]))
VFORCE_UNARY(vvasin, VVASIN, double, asin(input[i]))
VFORCE_UNARY(vvasinf, VVASINF, float, asinf(input[i]))
VFORCE_UNARY(vvasinh, VVASINH, double, asinh(input[i]))
VFORCE_UNARY(vvasinhf, VVASINHF, float, asinhf(input[i]))
VFORCE_UNARY(vvatan, VVATAN, double, atan(input[i]))
VFORCE_UNARY(vvatanf, VVATANF, float, atanf(input[i]))
VFORCE_UNARY(vvatanh, VVATANH, double, atanh(input[i]))
VFORCE_UNARY(vvatanhf, VVATANHF, float, atanhf(input[i]))
VFORCE_UNARY(vvceil, VVCEIL, double, ceil(input[i]))
VFORCE_UNARY(vvceilf, VVCEILF, float, ceilf(input[i]))
VFORCE_UNARY(vvcos, VVCOS, double, cos(input[i]))
VFORCE_UNARY(vvcosf, VVCOSF, float, cosf(input[i]))
VFORCE_UNARY(vvcosh, VVCOSH, double, cosh(input[i]))
VFORCE_UNARY(vvcoshf, VVCOSHF, float, coshf(input[i]))
VFORCE_UNARY(vvcospi, VVCOSPI, double, vforce_cospi(input[i]))
VFORCE_UNARY(vvcospif, VVCOSPIF, float, vforce_cospif(input[i]))
VFORCE_UNARY(vvexp, VVEXP, double, exp(input[i]))
VFORCE_UNARY(vvexp2, VVEXP2, double, exp2(input[i]))
VFORCE_UNARY(vvexp2f, VVEXP2F, float, exp2f(input[i]))
VFORCE_UNARY(vvexpm1, VVEXPM1, double, expm1(input[i]))
VFORCE_UNARY(vvexpm1f, VVEXPM1F, float, expm1f(input[i]))
VFORCE_UNARY(vvfloor, VVFLOOR, double, floor(input[i]))
VFORCE_UNARY(vvfloorf, VVFLOORF, float, floorf(input[i]))
VFORCE_UNARY(vvint, VVINT, double, trunc(input[i]))
VFORCE_UNARY(vvintf, VVINTF, float, truncf(input[i]))
VFORCE_UNARY(vvlog10, VVLOG10, double, log10(input[i]))
VFORCE_UNARY(vvlog2, VVLOG2, double, log2(input[i]))
VFORCE_UNARY(vvlogb, VVLOGB, double, logb(input[i]))
VFORCE_UNARY(vvlogbf, VVLOGBF, float, logbf(input[i]))
VFORCE_UNARY(vvnint, VVNINT, double, roundeven(input[i]))
VFORCE_UNARY(vvnintf, VVNINTF, float, roundevenf(input[i]))
VFORCE_UNARY(vvrec, VVREC, double, 1.0 / input[i])
VFORCE_UNARY(vvrecf, VVRECF, float, 1.0f / input[i])
VFORCE_UNARY(vvrsqrt, VVRSQRT, double, 1.0 / sqrt(input[i]))
VFORCE_UNARY(vvrsqrtf, VVRSQRTF, float, 1.0f / sqrtf(input[i]))
VFORCE_UNARY(vvsin, VVSIN, double, sin(input[i]))
VFORCE_UNARY(vvsinf, VVSINF, float, sinf(input[i]))
VFORCE_UNARY(vvsinh, VVSINH, double, sinh(input[i]))
VFORCE_UNARY(vvsinhf, VVSINHF, float, sinhf(input[i]))
VFORCE_UNARY(vvsinpi, VVSINPI, double, vforce_sinpi(input[i]))
VFORCE_UNARY(vvsinpif, VVSINPIF, float, vforce_sinpif(input[i]))
VFORCE_UNARY(vvsqrt, VVSQRT, double, sqrt(input[i]))
VFORCE_UNARY(vvsqrtf, VVSQRTF, float, sqrtf(input[i]))
VFORCE_UNARY(vvtan, VVTAN, double, tan(input[i]))
VFORCE_UNARY(vvtanf, VVTANF, float, tanf(input[i]))
VFORCE_UNARY(vvtanh, VVTANH, double, tanh(input[i]))
VFORCE_UNARY(vvtanpi, VVTANPI, double, vforce_tanpi(input[i]))
/* Keep the pair and division in double precision for one final float rounding. */
VFORCE_UNARY(vvtanpif, VVTANPIF, float, (float)vforce_tanpi(input[i]))

/* vForce places the exponent before the base for vvpow and vvpowf. */
VFORCE_BINARY(vvcopysign, VVCOPYSIGN, double, magnitude, sign, copysign(magnitude[i], sign[i]))
VFORCE_BINARY(vvcopysignf, VVCOPYSIGNF, float, magnitude, sign, copysignf(magnitude[i], sign[i]))
VFORCE_BINARY(vvfmod, VVFMOD, double, numerator, denominator, fmod(numerator[i], denominator[i]))
VFORCE_BINARY(vvfmodf, VVFMODF, float, numerator, denominator, fmodf(numerator[i], denominator[i]))
VFORCE_BINARY(vvpow, VVPOW, double, exponent, base, pow(base[i], exponent[i]))
VFORCE_BINARY(vvpowf, VVPOWF, float, exponent, base, powf(base[i], exponent[i]))
VFORCE_BINARY(vvremainder, VVREMAINDER, double, numerator, denominator, remainder(numerator[i], denominator[i]))
VFORCE_BINARY(vvremainderf, VVREMAINDERF, float, numerator, denominator, remainderf(numerator[i], denominator[i]))

VFORCE_SINCOS(vvsincos, VVSINCOS, double, sin, cos)
VFORCE_SINCOS(vvsincosf, VVSINCOSF, float, sinf, cosf)

/* The inputs are ordinate and abscissa, in atan2 order. */
VFORCE_BINARY(vvatan2, VVATAN2, double, y, x, atan2(y[i], x[i]))
VFORCE_BINARY(vvatan2f, VVATAN2F, float, y, x, atan2f(y[i], x[i]))
/* The wider scalar cube root avoids accumulating error in double precision. */
VFORCE_UNARY(vvcbrt, VVCBRT, double, (double)cbrtl(input[i]))
VFORCE_UNARY(vvcbrtf, VVCBRTF, float, cbrtf(input[i]))
/* Each result occupies two elements in real, imaginary order. */
VFORCE_COSISIN(vvcosisin, VVCOSISIN, double, __double_complex_t, sin, cos)
VFORCE_COSISIN(vvcosisinf, VVCOSISINF, float, __float_complex_t, sinf, cosf)
VFORCE_BINARY(vvdiv, VVDIV, double, numerator, denominator, numerator[i] / denominator[i])
VFORCE_BINARY(vvdivf, VVDIVF, float, numerator, denominator, numerator[i] / denominator[i])
VFORCE_UNARY(vvfabs, VVFABS, double, fabs(input[i]))
VFORCE_UNARY(vvfabsf, VVFABSF, float, fabsf(input[i]))
VFORCE_UNARY(vvlog, VVLOG, double, log(input[i]))
VFORCE_UNARY(vvlogf, VVLOGF, float, logf(input[i]))
VFORCE_UNARY(vvlog1p, VVLOG1P, double, log1p(input[i]))
VFORCE_UNARY(vvlog1pf, VVLOG1PF, float, log1pf(input[i]))
VFORCE_BINARY(vvnextafter, VVNEXTAFTER, double, from, toward, nextafter(from[i], toward[i]))
VFORCE_BINARY(vvnextafterf, VVNEXTAFTERF, float, from, toward, nextafterf(from[i], toward[i]))
/* The first input points to the common exponent. */
VFORCE_POWS(vvpows, VVPOWS, double, pow)
VFORCE_POWS(vvpowsf, VVPOWSF, float, powf)

/* An older spelling of vvfabsf. macOS 10.14.4 and 26.7.3 on x86_64 compute the absolute values,
 * while macOS 27.3 on arm64 leaves the output untouched. This follows the former.
 */
VFORCE_UNARY(vvfabf, VVFABF, float, fabsf(input[i]))

#undef VFORCE_POWS
#undef VFORCE_COSISIN
#undef VFORCE_SINCOS
#undef VFORCE_BINARY
#undef VFORCE_UNARY
#undef VFORCE_ALIASES
