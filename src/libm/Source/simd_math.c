/*
 * Vector sine and cosine of the simd library for two doubles: _simd_sin_d2 and
 * _simd_cos_d2.
 *
 * <simd/math.h> declares them, and its inline sin() and cos() overloads for
 * simd_double2 call them, so every binary that takes the sine of a simd_double2
 * imports them from libSystem (which re-exports libsystem_m).
 *
 * ABI: one two-lane double vector in, one out. Each lane is the result of the
 * scalar function, so the special cases of sin() and cos() (signed zero, NaN,
 * infinity giving NaN with FE_INVALID) carry over.
 */

#include <math.h>

typedef double simd_math_double2 __attribute__((ext_vector_type(2)));

simd_math_double2 _simd_sin_d2(simd_math_double2 x)
{
	return (simd_math_double2){ sin(x.x), sin(x.y) };
}

simd_math_double2 _simd_cos_d2(simd_math_double2 x)
{
	return (simd_math_double2){ cos(x.x), cos(x.y) };
}
