/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * C99 functions the PowerPC sources of this libm do not define (7.12 of ISO/IEC 9899:1999), written from the
 * specification in terms of the double precision functions that they do define.
 */
#include <math.h>
#include <float.h>
#include <stdint.h>
#include <string.h>

double fmax(double x, double y)
{
	if (isnan(x))
		return y;
	if (isnan(y))
		return x;
	return x > y ? x : y;
}

double fmin(double x, double y)
{
	if (isnan(x))
		return y;
	if (isnan(y))
		return x;
	return x < y ? x : y;
}

double fdim(double x, double y)
{
	if (isnan(x) || isnan(y))
		return x + y;
	return x > y ? x - y : 0.0;
}

float modff(float x, float *iptr)
{
	double whole;
	double fraction = modf(x, &whole);
	*iptr = (float)whole;
	return (float)fraction;
}

float nextafterf(float x, float y)
{
	uint32_t bits;
	if (isnan(x) || isnan(y))
		return x + y;
	if (x == y)
		return y;
	if (x == 0.0f) {
		bits = 1;
		float tiny;
		memcpy(&tiny, &bits, sizeof(tiny));
		return y > 0.0f ? tiny : -tiny;
	}
	memcpy(&bits, &x, sizeof(bits));
	if ((y > x) == (x > 0.0f))
		bits++;
	else
		bits--;
	memcpy(&x, &bits, sizeof(x));
	return x;
}

void sincosf(float x, float *sinp, float *cosp)
{
	*sinp = (float)sin(x);
	*cosp = (float)cos(x);
}

void sincosl(long double x, long double *sinp, long double *cosp)
{
	*sinp = sin((double)x);
	*cosp = cos((double)x);
}

double exp2(double x)
{
	return pow(2.0, x);
}

double log2(double x)
{
	int exponent;
	double mantissa;
	if (isnan(x) || x <= 0.0 || isinf(x))
		return log(x) / M_LN2;
	mantissa = frexp(x, &exponent);	/* x = mantissa * 2^exponent, 0.5 <= mantissa < 1 */
	if (mantissa == 0.5)
		return exponent - 1;	/* exact for the powers of two */
	return exponent + log(mantissa) / M_LN2;
}

double remquo(double x, double y, int *quo)
{
	double remainder_ = remainder(x, y);
	double q = rint((x - remainder_) / y);	/* an integral value: the quotient rounded to nearest */
	int sign = (signbit(x) != signbit(y)) ? -1 : 1;
	double magnitude = fabs(q);
	int low = (int)fmod(magnitude, 8.0);	/* at least the low three bits of the quotient */
	*quo = sign * low;
	return remainder_;
}
