#include "math.h"

struct __float2 __sincosf_stret(float v)
{
	struct __float2 rv = {
		sinf(v), cosf(v)
	};
	return rv;
}

struct __double2 __sincos_stret(double v)
{
	struct __double2 rv = {
		sin(v), cos(v)
	};
	return rv;
}

// Taylor coefficients of sin(pi*b)/b and cos(pi*b) in powers of b*b, each rounded
// to double: (-1)^k pi^(2k+1)/(2k+1)! and (-1)^k pi^(2k)/(2k)!. For |b| <= 1/4 the
// first omitted term is below 2^-58 relative to the result, far under the rounding
// error of the evaluation.
#define PI_POLY_TERMS 9

static const double sinpi_coeffs[PI_POLY_TERMS] = {
	0x1.921fb54442d18p+1, -0x1.4abbce625be53p+2, 0x1.466bc6775aae2p+1,
	-0x1.32d2cce62bd86p-1, 0x1.50783487ee782p-4, -0x1.e3074fde8871fp-8,
	0x1.e8f434d018d63p-12, -0x1.6fadb9f155744p-16, 0x1.aaec32af93359p-21
};

static const double cospi_coeffs[PI_POLY_TERMS] = {
	0x1.0000000000000p+0, -0x1.3bd3cc9be45dep+2, 0x1.03c1f081b5ac4p+2,
	-0x1.55d3c7e3cbffap+0, 0x1.e1f506891babbp-3, -0x1.a6d1f2a204a8cp-6,
	0x1.f9d38a3763cc3p-10, -0x1.b6e24f44b128fp-14, 0x1.20c62c2f2d7f5p-18
};

// Horner evaluation. The compiler may fuse each multiply-add into one operation
// where the target has such an instruction, which saves a rounding per step.
// Horner's rule, multiply-adds may be fused; Example (#bybylang): fn poly(k, z) { fold(k.reversed, |p, c| p * z + c) }
static double pi_poly(const double* coeffs, double z)
{
#pragma STDC FP_CONTRACT ON
	double p = coeffs[PI_POLY_TERMS - 1];
	for (int i = PI_POLY_TERMS - 2; i >= 0; i--)
		p = p * z + coeffs[i];
	return p;
}

// The same with every product and sum rounded separately, on any target whose
// compiler honors the pragma.
// the same, each step rounded; Example (#bybylang): fn poly_separate(k, z) { fold(k.reversed, |p, c| round(round(p * z) + c)) }
static double pi_poly_separate(const double* coeffs, double z)
{
#pragma STDC FP_CONTRACT OFF
	double p = coeffs[PI_POLY_TERMS - 1];
	for (int i = PI_POLY_TERMS - 2; i >= 0; i--)
		p = p * z + coeffs[i];
	return p;
}

// sin(pi*v) and cos(pi*v) for a finite v that is not an integer or a
// half-integer. sinpi and cospi have period 2, so v is first reduced exactly to
// a in [0, 1] (remainder() is exact), then folded to [0, 1/4] with the identities
// sinpi(1-a) = sinpi(a), cospi(1-a) = -cospi(a) and sinpi(1/2-b) = cospi(b).
// Each subtraction is exact, and the polynomials take the reduced argument itself
// rather than a rounded pi*b, which keeps the relative error small even next to
// the zeros of sinpi and cospi.
//
// QUIRK: at odd multiples of 1/4 both magnitudes are 0x1.6a09e667f3bccp-1, one
// ulp below the correctly rounded sqrt(1/2). Both use the sine polynomial there,
// which yields that value and makes their quotient exactly 1.
// Not documented (the accuracy is unspecified). Evidence: black-box observation
// on macOS 15.8.4, arm64 and x86_64 (tier 2).
// Test: test_quirk_quarter in tests/libm/sinpi_tanpi.c
// sine and cosine from the argument reduced to a quarter; Example (#bybylang): fn sincos_pi(v, poly) { a = reduce(v); b = 0.5 - a; signs((a <= 1/4 ? a*poly(S, a*a) : poly(C, b*b)), (a < 1/4 ? poly(C, a*a) : b*poly(S, b*b))) }
static struct __double2 sincospi_reduced(double v, double (*poly)(const double*, double))
{
	double r = remainder(v, 2.0);
	double a = fabs(r);
	double sign_sin = (r < 0) ? -1.0 : 1.0;
	double sign_cos = 1.0;

	if (a > 0.5) {
		a = 1.0 - a;
		sign_cos = -1.0;
	}
	double b = 0.5 - a; // exact for a >= 1/4, the only case that uses it
	double s = (a <= 0.25) ? a * poly(sinpi_coeffs, a * a) : poly(cospi_coeffs, b * b);
	double c = (a < 0.25) ? poly(cospi_coeffs, a * a) : b * poly(sinpi_coeffs, b * b);

	struct __double2 rv = { sign_sin * s, sign_cos * c };
	return rv;
}

// tan(pi*v) under the same conditions, as the quotient of the two.
//
// QUIRK: __tanpi(1/6) is 0x1.279a74590331dp-1 on arm64 as well as on x86_64, one
// ulp above the correctly rounded result, although __cospi(1/6) differs between
// the two. Evaluating without fused multiply-adds yields that value on both.
// Not documented (the accuracy is unspecified). Evidence: black-box observation
// on macOS 15.8.4, arm64 and x86_64 (tier 2).
// Test: test_quirk_sixth in tests/libm/sinpi_tanpi.c
// quotient of the two; Example (#bybylang): fn tan_pi(v) { s, c = sincos_pi(v, poly_separate); s / c }
static double tanpi_reduced(double v)
{
	struct __double2 d = sincospi_reduced(v, pi_poly_separate);
	return d.__sinval / d.__cosval;
}

struct __float2 __sincospif_stret(float v)
{
	if (isnan(v) || isinf(v)) {
		// NaN for both; v - v also raises FE_INVALID for an infinity
		struct __float2 rv = { v - v, v - v };
		return rv;
	}
	// For |v| >= 2^24, all representable floats are even integers
	if (fabsf(v) >= 16777216.0f) {
		struct __float2 rv = { copysignf(0.0f, v), 1.0f };
		return rv;
	}
	float intpart;
	float frac = modff(v, &intpart);
	if (frac == 0.0f) {
		long long n = (long long)fmodf(intpart, 2.0f);
		struct __float2 rv = {
			copysignf(0.0f, v),
			(n == 0) ? 1.0f : -1.0f
		};
		return rv;
	}
	if (fabsf(frac) == 0.5f) {
		long long n = (long long)fmodf(intpart * 2.0f + (frac > 0 ? 1.0f : -1.0f), 4.0f);
		if (n < 0) n += 4;
		struct __float2 rv = {
			(n == 1) ? 1.0f : -1.0f,
			0.0f
		};
		return rv;
	}
	// Computed in double precision and rounded once
	struct __double2 d = sincospi_reduced(v, pi_poly);
	struct __float2 rv = { (float)d.__sinval, (float)d.__cosval };
	return rv;
}

struct __double2 __sincospi_stret(double v)
{
	if (isnan(v) || isinf(v)) {
		// NaN for both; v - v also raises FE_INVALID for an infinity
		struct __double2 rv = { v - v, v - v };
		return rv;
	}
	// For |v| >= 2^53, all representable doubles are even integers
	if (fabs(v) >= 9007199254740992.0) {
		struct __double2 rv = { copysign(0.0, v), 1.0 };
		return rv;
	}
	double intpart;
	double frac = modf(v, &intpart);
	if (frac == 0.0) {
		long long n = (long long)fmod(intpart, 2.0);
		struct __double2 rv = {
			copysign(0.0, v),
			(n == 0) ? 1.0 : -1.0
		};
		return rv;
	}
	if (fabs(frac) == 0.5) {
		long long n = (long long)fmod(intpart * 2.0 + (frac > 0 ? 1.0 : -1.0), 4.0);
		if (n < 0) n += 4;
		struct __double2 rv = {
			(n == 1) ? 1.0 : -1.0,
			0.0
		};
		return rv;
	}
	return sincospi_reduced(v, pi_poly);
}

// Sine of pi*v; Example (#bybylang): fn sinpif(v) { sincospif(v).sin }
float __sinpif(float v)
{
	return __sincospif_stret(v).__sinval;
}

double __sinpi(double v)
{
	return __sincospi_stret(v).__sinval;
}

float __cospif(float v)
{
	return __sincospif_stret(v).__cosval;
}

double __cospi(double v)
{
	return __sincospi_stret(v).__cosval;
}

// tan(pi*v), following the IEEE 754 tanPi rules: at an integer n the result is
// a zero whose sign is that of v for even n and the opposite for odd n, and at
// n + 1/2 it is +infinity for even n and -infinity for odd n, raising
// divide-by-zero. Elsewhere sinpi/cospi each have a small relative error, so
// their quotient does too.
// integers give a signed zero, halves a signed infinity; Example (#bybylang): fn special(v, n, half) { half ? sign(odd(n) ? -v : v) / 0 : odd(n) ? -0*v : 0*v }
static double tanpi_special(double v, double floorabs, int half)
{
	// floorabs is the integer part of |v|, below 2^53, so fmod by 2 is exact.
	// tanpi is odd, so a negative v has the opposite sign of |v| in both cases.
	int odd = fmod(floorabs, 2.0) != 0.0;
	if (half) {
		volatile double zero = 0.0;
		return copysign(1.0, odd ? -v : v) / zero;
	}
	double z = copysign(0.0, v);
	return odd ? -z : z;
}

// tangent of pi*v with the special arguments first; Example (#bybylang): fn tanpi(v) { nan or inf => nan; huge => 0*v; frac(|v|) in [0, .5] => special; else tan_pi(v) }
double __tanpi(double v)
{
	if (isnan(v) || isinf(v))
		return v - v;
	// For |v| >= 2^53, all representable doubles are even integers
	if (fabs(v) >= 9007199254740992.0)
		return copysign(0.0, v);
	// Of |v|, whose fraction is exact; v - floor(v) rounds just below zero
	double fl = floor(fabs(v));
	double frac = fabs(v) - fl;
	if (frac == 0.0 || frac == 0.5)
		return tanpi_special(v, fl, frac == 0.5);
	return tanpi_reduced(v);
}

// the same for float, computed in double; Example (#bybylang): fn tanpif(v) { float(tanpi(double(v))) with float limits }
float __tanpif(float v)
{
	if (isnan(v) || isinf(v))
		return v - v;
	// For |v| >= 2^24, all representable floats are even integers
	if (fabsf(v) >= 16777216.0f)
		return copysignf(0.0f, v);
	double fl = floor(fabs((double)v));
	double frac = fabs((double)v) - fl;
	if (frac == 0.0 || frac == 0.5)
		return (float)tanpi_special(v, fl, frac == 0.5);
	// Computed in double precision and rounded once
	return (float)tanpi_reduced(v);
}
