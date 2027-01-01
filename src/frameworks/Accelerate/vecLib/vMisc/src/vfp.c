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

#include <math.h>

#define VFP_UNARY(name, expression) \
	vFloat name(vFloat input) \
	{ \
		vFloat result; \
		for (int i = 0; i < 4; ++i) \
		{ \
			const float x = input[i]; \
			result[i] = (float)(expression); \
		} \
		return result; \
	}

#define VFP_BINARY(name, expression) \
	vFloat name(vFloat a, vFloat b) \
	{ \
		vFloat result; \
		for (int i = 0; i < 4; ++i) \
			result[i] = (float)(expression); \
		return result; \
	}

VFP_UNARY(vacosf, acos(x))
VFP_UNARY(vacoshf, acosh(x))
VFP_UNARY(vasinf, asin(x))
VFP_UNARY(vasinhf, asinh(x))
VFP_UNARY(vatanf, atan(x))
VFP_UNARY(vatanhf, atanh(x))
VFP_UNARY(vceilf, ceilf(x))
VFP_UNARY(vcosf, cos(x))
VFP_UNARY(vcoshf, cosh(x))
VFP_UNARY(vcospif, __sincospi_stret(x).__cosval)
VFP_UNARY(vexp2f, exp2(x))
VFP_UNARY(vexpf, exp(x))
VFP_UNARY(vexpm1f, expm1(x))
VFP_UNARY(vfabf, fabsf(x))
VFP_UNARY(vfabsf, fabsf(x))
VFP_UNARY(vfloorf, floorf(x))
VFP_UNARY(vintf, truncf(x))
VFP_UNARY(vlog10f, log10(x))
VFP_UNARY(vlog1pf, log1p(x))
VFP_UNARY(vlog2f, log2(x))
VFP_UNARY(vlogbf, logbf(x))
VFP_UNARY(vlogf, log(x))
VFP_UNARY(vnintf, roundevenf(x))
VFP_UNARY(vrecf, 1.0f / x)
VFP_UNARY(vrsqrtf, 1.0 / sqrt(x))
VFP_UNARY(vsinf, sin(x))
VFP_UNARY(vsinhf, sinh(x))
// QUIRK: the sine of pi times an integer is +0, whatever the sign of the argument (__sinpif keeps it).
// Evidence: black-box observation of vsinpif and vvsinpif on macOS 26.7.3, x86_64. Test: vmisc_vfp_model.
static inline float vsinpif_one(float x)
{
	const float s = __sincospi_stret(x).__sinval;
	return s == 0 ? 0.0f : s;
}

VFP_UNARY(vsinpif, vsinpif_one(x))
VFP_UNARY(vsqrtf, sqrtf(x))
VFP_UNARY(vtanf, tan(x))
VFP_UNARY(vtanhf, tanh(x))
VFP_UNARY(vtruncf, truncf(x))

/* Observed on macOS 27.3: the ordinate is the first argument. */
VFP_BINARY(vatan2f, atan2(a[i], b[i]))
VFP_BINARY(vcopysignf, copysignf(a[i], b[i]))
VFP_BINARY(vfmodf, fmodf(a[i], b[i]))
VFP_BINARY(vnextafterf, nextafterf(a[i], b[i]))
VFP_BINARY(vpowf, pow(a[i], b[i]))
VFP_BINARY(vremainderf, remainderf(a[i], b[i]))

vFloat vdivf(vFloat numerator, vFloat denominator)
{
	return numerator / denominator;
}

vFloat vtanpif(vFloat input)
{
	vFloat result;
	for (int i = 0; i < 4; ++i)
	{
		const struct __double2 pair = __sincospi_stret(input[i]);
		const float t = (float)(pair.__sinval / pair.__cosval);
		// QUIRK: the tangent of pi times an integer is +0, as for vsinpif above.
		// Evidence: black-box observation of vtanpif on macOS 26.7.3, x86_64. Test: vmisc_vfp_model.
		result[i] = t == 0 ? 0.0f : t;
	}
	return result;
}

vFloat vipowf(vFloat base, vSInt32 exponent)
{
	vFloat result;
	for (int i = 0; i < 4; ++i)
		result[i] = (float)pow(base[i], exponent[i]);
	return result;
}

vFloat vscalbf(vFloat input, vSInt32 exponent)
{
	vFloat result;
	for (int i = 0; i < 4; ++i)
		result[i] = scalbnf(input[i], exponent[i]);
	return result;
}

vFloat vsincosf(vFloat input, vFloat *cosine)
{
	vFloat sines, cosines;
	for (int i = 0; i < 4; ++i)
	{
		sines[i] = (float)sin(input[i]);
		cosines[i] = (float)cos(input[i]);
	}
	*cosine = cosines;
	return sines;
}

vFloat vremquof(vFloat x, vFloat y, vUInt32 *quotient)
{
	vFloat result;
	vUInt32 low_bits;
	for (int i = 0; i < 4; ++i)
	{
		const double divisor = fabs(y[i]);
		const double r = remainder(x[i], y[i]);
		int32_t q = 0;
		if (isfinite(r) && isfinite(divisor))
		{
			const double rounded = round(((double)x[i] - r) / y[i]);
			/* QUIRK: the quotient can include more than seven bits.
			 * Evidence: tier 2, observed on macOS 27.3 arm64.
			 * Test: test_quirk_remquo_quotient.
			 */
			if (rounded >= INT32_MIN && rounded <= INT32_MAX)
				q = (int32_t)rounded;
			else
			{
				/* Keep the documented low bits when the full quotient cannot fit. */
				const double residue = fmod(fabs(x[i]), 128 * divisor);
				const double unsigned_remainder = signbit(x[i]) ? -r : r;
				q = (int32_t)round((residue - unsigned_remainder) / divisor) & 127;
				if (!!signbit(x[i]) != !!signbit(y[i]))
					q = -q;
			}
		}
		result[i] = (float)r;
		low_bits[i] = (uint32_t)q;
	}
	*quotient = low_bits;
	return result;
}

vUInt32 vclassifyf(vFloat input)
{
	vUInt32 result;
	/* Use the Darwin math.h values even when running against a host libm. */
	for (int i = 0; i < 4; ++i)
	{
		switch (fpclassify(input[i]))
		{
			case FP_NAN: result[i] = 1; break;
			case FP_INFINITE: result[i] = 2; break;
			case FP_ZERO: result[i] = 3; break;
			case FP_SUBNORMAL: result[i] = 5; break;
			default: result[i] = 4; break;
		}
	}
	return result;
}

vUInt32 vsignbitf(vFloat input)
{
	vUInt32 result;
	for (int i = 0; i < 4; ++i)
		result[i] = signbit(input[i]) != 0;
	return result;
}

vUInt32 vtablelookup(vSInt32 indices, uint32_t *table)
{
	vUInt32 result;
	for (int i = 0; i < 4; ++i)
		result[i] = table[indices[i]];
	return result;
}
