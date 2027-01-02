/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _ACCELERATE_VFORCE_H_
#define _ACCELERATE_VFORCE_H_

#include <stdint.h>

#if defined(__clang__)
#define VMISC_NONNULL _Nonnull
#define VMISC_NULLABLE _Nullable
#else
#define VMISC_NONNULL
#define VMISC_NULLABLE
#endif

typedef float _Complex __float_complex_t;
typedef double _Complex __double_complex_t;

#ifdef __cplusplus
extern "C" {
#endif

void vvacos(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvacosf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvacosh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvacoshf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvasin(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvasinf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvasinh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvasinhf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvatan(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvatanf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvatanh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvatanhf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvceil(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvceilf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcopysign(double * VMISC_NONNULL output, const double * VMISC_NONNULL magnitude, const double * VMISC_NONNULL sign, const int * VMISC_NONNULL count);
void vvcopysignf(float * VMISC_NONNULL output, const float * VMISC_NONNULL magnitude, const float * VMISC_NONNULL sign, const int * VMISC_NONNULL count);
void vvcos(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcosf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcosh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcoshf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcospi(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcospif(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvexp(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvexp2(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvexp2f(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvexpf(float * VMISC_NONNULL z, const float * VMISC_NONNULL x, const int * VMISC_NONNULL n);
void vvexpm1(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvexpm1f(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvfloor(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvfloorf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvfmod(double * VMISC_NONNULL output, const double * VMISC_NONNULL numerator, const double * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvfmodf(float * VMISC_NONNULL output, const float * VMISC_NONNULL numerator, const float * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvint(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvintf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog10(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog10f(float * VMISC_NONNULL z, const float * VMISC_NONNULL x, const int * VMISC_NONNULL n);
void vvlog2(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog2f(float * VMISC_NONNULL z, const float * VMISC_NONNULL x, const int * VMISC_NONNULL n);
void vvlogb(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlogbf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvnint(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvnintf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvpow(double * VMISC_NONNULL output, const double * VMISC_NONNULL exponent, const double * VMISC_NONNULL base, const int * VMISC_NONNULL count);
void vvpowf(float * VMISC_NONNULL output, const float * VMISC_NONNULL exponent, const float * VMISC_NONNULL base, const int * VMISC_NONNULL count);
void vvrec(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvrecf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvremainder(double * VMISC_NONNULL output, const double * VMISC_NONNULL numerator, const double * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvremainderf(float * VMISC_NONNULL output, const float * VMISC_NONNULL numerator, const float * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvrsqrt(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvrsqrtf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsin(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsincos(double * VMISC_NONNULL sines, double * VMISC_NONNULL cosines, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsincosf(float * VMISC_NONNULL sines, float * VMISC_NONNULL cosines, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsinf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsinh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsinhf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsinpi(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsinpif(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsqrt(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvsqrtf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvtan(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvtanf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvtanh(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvtanhf(float * VMISC_NONNULL z, const float * VMISC_NONNULL x, const int * VMISC_NONNULL n);
void vvtanpi(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvtanpif(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvatan2(double * VMISC_NONNULL output, const double * VMISC_NONNULL y, const double * VMISC_NONNULL x, const int * VMISC_NONNULL count);
void vvatan2f(float * VMISC_NONNULL output, const float * VMISC_NONNULL y, const float * VMISC_NONNULL x, const int * VMISC_NONNULL count);
void vvcbrt(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcbrtf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcosisin(__double_complex_t * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvcosisinf(__float_complex_t * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvdiv(double * VMISC_NONNULL output, const double * VMISC_NONNULL numerator, const double * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvdivf(float * VMISC_NONNULL output, const float * VMISC_NONNULL numerator, const float * VMISC_NONNULL denominator, const int * VMISC_NONNULL count);
void vvfabs(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvfabsf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlogf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog1p(double * VMISC_NONNULL output, const double * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvlog1pf(float * VMISC_NONNULL output, const float * VMISC_NONNULL input, const int * VMISC_NONNULL count);
void vvnextafter(double * VMISC_NONNULL output, const double * VMISC_NONNULL from, const double * VMISC_NONNULL toward, const int * VMISC_NONNULL count);
void vvnextafterf(float * VMISC_NONNULL output, const float * VMISC_NONNULL from, const float * VMISC_NONNULL toward, const int * VMISC_NONNULL count);
void vvpows(double * VMISC_NONNULL output, const double * VMISC_NONNULL exponent, const double * VMISC_NONNULL base, const int * VMISC_NONNULL count);
void vvpowsf(float * VMISC_NONNULL output, const float * VMISC_NONNULL exponent, const float * VMISC_NONNULL base, const int * VMISC_NONNULL count);

/* Legacy vector types. */
typedef uint8_t vUInt8 __attribute__((__vector_size__(16 * sizeof(uint8_t))));
typedef int8_t vSInt8 __attribute__((__vector_size__(16 * sizeof(int8_t))));
typedef uint16_t vUInt16 __attribute__((__vector_size__(8 * sizeof(uint16_t))));
typedef int16_t vSInt16 __attribute__((__vector_size__(8 * sizeof(int16_t))));
typedef uint32_t vUInt32 __attribute__((__vector_size__(4 * sizeof(uint32_t))));
typedef int32_t vSInt32 __attribute__((__vector_size__(4 * sizeof(int32_t))));
typedef float vFloat __attribute__((__vector_size__(4 * sizeof(float))));

typedef union vU128 {
	vUInt32 v;
	struct {
		vUInt32 v1;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d3;
		uint32_t d2;
		uint32_t MSW;
#else
		uint32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t LSW;
#endif
	} s;
} vU128;

typedef union vS128 {
	vUInt32 v;
	struct {
		vUInt32 v1;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d3;
		uint32_t d2;
		int32_t MSW;
#else
		int32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t LSW;
#endif
	} s;
} vS128;

typedef union vU256 {
	vUInt32 v[2];
	struct {
		vUInt32 v1;
		vUInt32 v2;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		uint32_t MSW;
#else
		uint32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t LSW;
#endif
	} s;
} vU256;

typedef union vS256 {
	vUInt32 v[2];
	struct {
		vUInt32 v1;
		vUInt32 v2;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		int32_t MSW;
#else
		int32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t LSW;
#endif
	} s;
} vS256;

typedef union vU512 {
	vUInt32 v[4];
	struct {
		vUInt32 v1;
		vUInt32 v2;
		vUInt32 v3;
		vUInt32 v4;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d15;
		uint32_t d14;
		uint32_t d13;
		uint32_t d12;
		uint32_t d11;
		uint32_t d10;
		uint32_t d9;
		uint32_t d8;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		uint32_t MSW;
#else
		uint32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t d8;
		uint32_t d9;
		uint32_t d10;
		uint32_t d11;
		uint32_t d12;
		uint32_t d13;
		uint32_t d14;
		uint32_t d15;
		uint32_t LSW;
#endif
	} s;
} vU512;

typedef union vS512 {
	vUInt32 v[4];
	struct {
		vUInt32 v1;
		vUInt32 v2;
		vUInt32 v3;
		vUInt32 v4;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d15;
		uint32_t d14;
		uint32_t d13;
		uint32_t d12;
		uint32_t d11;
		uint32_t d10;
		uint32_t d9;
		uint32_t d8;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		int32_t MSW;
#else
		int32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t d8;
		uint32_t d9;
		uint32_t d10;
		uint32_t d11;
		uint32_t d12;
		uint32_t d13;
		uint32_t d14;
		uint32_t d15;
		uint32_t LSW;
#endif
	} s;
} vS512;

typedef union vU1024 {
	vUInt32 v[8];
	struct {
		vUInt32 v1;
		vUInt32 v2;
		vUInt32 v3;
		vUInt32 v4;
		vUInt32 v5;
		vUInt32 v6;
		vUInt32 v7;
		vUInt32 v8;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d31;
		uint32_t d30;
		uint32_t d29;
		uint32_t d28;
		uint32_t d27;
		uint32_t d26;
		uint32_t d25;
		uint32_t d24;
		uint32_t d23;
		uint32_t d22;
		uint32_t d21;
		uint32_t d20;
		uint32_t d19;
		uint32_t d18;
		uint32_t d17;
		uint32_t d16;
		uint32_t d15;
		uint32_t d14;
		uint32_t d13;
		uint32_t d12;
		uint32_t d11;
		uint32_t d10;
		uint32_t d9;
		uint32_t d8;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		uint32_t MSW;
#else
		uint32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t d8;
		uint32_t d9;
		uint32_t d10;
		uint32_t d11;
		uint32_t d12;
		uint32_t d13;
		uint32_t d14;
		uint32_t d15;
		uint32_t d16;
		uint32_t d17;
		uint32_t d18;
		uint32_t d19;
		uint32_t d20;
		uint32_t d21;
		uint32_t d22;
		uint32_t d23;
		uint32_t d24;
		uint32_t d25;
		uint32_t d26;
		uint32_t d27;
		uint32_t d28;
		uint32_t d29;
		uint32_t d30;
		uint32_t d31;
		uint32_t LSW;
#endif
	} s;
} vU1024;

typedef union vS1024 {
	vUInt32 v[8];
	struct {
		vUInt32 v1;
		vUInt32 v2;
		vUInt32 v3;
		vUInt32 v4;
		vUInt32 v5;
		vUInt32 v6;
		vUInt32 v7;
		vUInt32 v8;
	} vs;
	struct {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		uint32_t LSW;
		uint32_t d31;
		uint32_t d30;
		uint32_t d29;
		uint32_t d28;
		uint32_t d27;
		uint32_t d26;
		uint32_t d25;
		uint32_t d24;
		uint32_t d23;
		uint32_t d22;
		uint32_t d21;
		uint32_t d20;
		uint32_t d19;
		uint32_t d18;
		uint32_t d17;
		uint32_t d16;
		uint32_t d15;
		uint32_t d14;
		uint32_t d13;
		uint32_t d12;
		uint32_t d11;
		uint32_t d10;
		uint32_t d9;
		uint32_t d8;
		uint32_t d7;
		uint32_t d6;
		uint32_t d5;
		uint32_t d4;
		uint32_t d3;
		uint32_t d2;
		int32_t MSW;
#else
		int32_t MSW;
		uint32_t d2;
		uint32_t d3;
		uint32_t d4;
		uint32_t d5;
		uint32_t d6;
		uint32_t d7;
		uint32_t d8;
		uint32_t d9;
		uint32_t d10;
		uint32_t d11;
		uint32_t d12;
		uint32_t d13;
		uint32_t d14;
		uint32_t d15;
		uint32_t d16;
		uint32_t d17;
		uint32_t d18;
		uint32_t d19;
		uint32_t d20;
		uint32_t d21;
		uint32_t d22;
		uint32_t d23;
		uint32_t d24;
		uint32_t d25;
		uint32_t d26;
		uint32_t d27;
		uint32_t d28;
		uint32_t d29;
		uint32_t d30;
		uint32_t d31;
		uint32_t LSW;
#endif
	} s;
} vS1024;

/* Legacy vector entry points. */
void vA1024Shift(const vS1024 * VMISC_NONNULL input, uint32_t shifts, vS1024 * VMISC_NONNULL result);
vUInt32 vA128Shift(vUInt32 input, vUInt8 shifts);
void vA256Shift(const vS256 * VMISC_NONNULL input, uint32_t shifts, vS256 * VMISC_NONNULL result);
void vA512Shift(const vS512 * VMISC_NONNULL input, uint32_t shifts, vS512 * VMISC_NONNULL result);
vUInt32 vA64Shift(vUInt32 input, vUInt8 shifts);
vUInt32 vA64Shift2(vUInt32 input, vUInt8 shifts);
int32_t vIsamax(int32_t count, const vFloat * VMISC_NONNULL x);
int32_t vIsamin(int32_t count, const vFloat * VMISC_NONNULL x);
int32_t vIsmax(int32_t count, const vFloat * VMISC_NONNULL x);
int32_t vIsmin(int32_t count, const vFloat * VMISC_NONNULL x);
void vL1024Rotate(const vU1024 * VMISC_NONNULL input, uint32_t shifts, vU1024 * VMISC_NONNULL result);
vUInt32 vL128Rotate(vUInt32 input, vUInt8 shifts);
void vL256Rotate(const vU256 * VMISC_NONNULL input, uint32_t shifts, vU256 * VMISC_NONNULL result);
void vL512Rotate(const vU512 * VMISC_NONNULL input, uint32_t shifts, vU512 * VMISC_NONNULL result);
vUInt32 vL64Rotate(vUInt32 input, vUInt8 shifts);
vUInt32 vL64Rotate2(vUInt32 input, vUInt8 shifts);
void vLL1024Shift(const vU1024 * VMISC_NONNULL input, uint32_t shifts, vU1024 * VMISC_NONNULL result);
vUInt32 vLL128Shift(vUInt32 input, vUInt8 shifts);
void vLL256Shift(const vU256 * VMISC_NONNULL input, uint32_t shifts, vU256 * VMISC_NONNULL result);
void vLL512Shift(const vU512 * VMISC_NONNULL input, uint32_t shifts, vU512 * VMISC_NONNULL result);
vUInt32 vLL64Shift(vUInt32 input, vUInt8 shifts);
vUInt32 vLL64Shift2(vUInt32 input, vUInt8 shifts);
void vLR1024Shift(const vU1024 * VMISC_NONNULL input, uint32_t shifts, vU1024 * VMISC_NONNULL result);
vUInt32 vLR128Shift(vUInt32 input, vUInt8 shifts);
void vLR256Shift(const vU256 * VMISC_NONNULL input, uint32_t shifts, vU256 * VMISC_NONNULL result);
void vLR512Shift(const vU512 * VMISC_NONNULL input, uint32_t shifts, vU512 * VMISC_NONNULL result);
vUInt32 vLR64Shift(vUInt32 input, vUInt8 shifts);
vUInt32 vLR64Shift2(vUInt32 input, vUInt8 shifts);
void vR1024Rotate(const vU1024 * VMISC_NONNULL input, uint32_t shifts, vU1024 * VMISC_NONNULL result);
vUInt32 vR128Rotate(vUInt32 input, vUInt8 shifts);
void vR256Rotate(const vU256 * VMISC_NONNULL input, uint32_t shifts, vU256 * VMISC_NONNULL result);
void vR512Rotate(const vU512 * VMISC_NONNULL input, uint32_t shifts, vU512 * VMISC_NONNULL result);
vUInt32 vR64Rotate(vUInt32 input, vUInt8 shifts);
vUInt32 vR64Rotate2(vUInt32 input, vUInt8 shifts);
void vS1024Add(const vS1024 * VMISC_NONNULL a, const vS1024 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
void vS1024AddS(const vS1024 * VMISC_NONNULL a, const vS1024 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
void vS1024Divide(const vS1024 * VMISC_NONNULL numerator, const vS1024 * VMISC_NONNULL denominator, vS1024 * VMISC_NONNULL quotient, vS1024 * VMISC_NULLABLE remainder);
void vS1024HalfMultiply(const vS1024 * VMISC_NONNULL a, const vS1024 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
void vS1024Mod(const vS1024 * VMISC_NONNULL numerator, const vS1024 * VMISC_NONNULL denominator, vS1024 * VMISC_NONNULL remainder);
void vS1024Neg(const vS1024 * VMISC_NONNULL input, vS1024 * VMISC_NONNULL result);
void vS1024Sub(const vS1024 * VMISC_NONNULL a, const vS1024 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
void vS1024SubS(const vS1024 * VMISC_NONNULL a, const vS1024 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
vSInt32 vS128Add(vSInt32 a, vSInt32 b);
vSInt32 vS128AddS(vSInt32 a, vSInt32 b);
vSInt32 vS128Divide(vSInt32 numerator, vSInt32 denominator, vSInt32 * VMISC_NULLABLE remainder);
void vS128FullMultiply(const vS128 * VMISC_NONNULL a, const vS128 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
vSInt32 vS128HalfMultiply(vSInt32 a, vSInt32 b);
vSInt32 vS128Neg(vSInt32 input);
vSInt32 vS128Sub(vSInt32 a, vSInt32 b);
vSInt32 vS128SubS(vSInt32 a, vSInt32 b);
vSInt16 vS16Divide(vSInt16 numerator, vSInt16 denominator, vSInt16 * VMISC_NULLABLE remainder);
vSInt16 vS16HalfMultiply(vSInt16 a, vSInt16 b);
void vS256Add(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
void vS256AddS(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
void vS256Divide(const vS256 * VMISC_NONNULL numerator, const vS256 * VMISC_NONNULL denominator, vS256 * VMISC_NONNULL quotient, vS256 * VMISC_NULLABLE remainder);
void vS256FullMultiply(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
void vS256HalfMultiply(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
void vS256Mod(const vS256 * VMISC_NONNULL numerator, const vS256 * VMISC_NONNULL denominator, vS256 * VMISC_NONNULL remainder);
void vS256Neg(const vS256 * VMISC_NONNULL input, vS256 * VMISC_NONNULL result);
void vS256Sub(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
void vS256SubS(const vS256 * VMISC_NONNULL a, const vS256 * VMISC_NONNULL b, vS256 * VMISC_NONNULL result);
vSInt32 vS32Divide(vSInt32 numerator, vSInt32 denominator, vSInt32 * VMISC_NULLABLE remainder);
vSInt32 vS32FullMulEven(vSInt32 a, vSInt32 b);
vSInt32 vS32FullMulOdd(vSInt32 a, vSInt32 b);
vSInt32 vS32HalfMultiply(vSInt32 a, vSInt32 b);
void vS512Add(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
void vS512AddS(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
void vS512Divide(const vS512 * VMISC_NONNULL numerator, const vS512 * VMISC_NONNULL denominator, vS512 * VMISC_NONNULL quotient, vS512 * VMISC_NULLABLE remainder);
void vS512FullMultiply(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS1024 * VMISC_NONNULL result);
void vS512HalfMultiply(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
void vS512Mod(const vS512 * VMISC_NONNULL numerator, const vS512 * VMISC_NONNULL denominator, vS512 * VMISC_NONNULL remainder);
void vS512Neg(const vS512 * VMISC_NONNULL input, vS512 * VMISC_NONNULL result);
void vS512Sub(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
void vS512SubS(const vS512 * VMISC_NONNULL a, const vS512 * VMISC_NONNULL b, vS512 * VMISC_NONNULL result);
vUInt32 vS64Add(vSInt32 a, vSInt32 b);
vSInt32 vS64AddS(vSInt32 a, vSInt32 b);
vSInt32 vS64Divide(vSInt32 numerator, vSInt32 denominator, vSInt32 * VMISC_NULLABLE remainder);
vSInt32 vS64FullMulEven(vSInt32 a, vSInt32 b);
vSInt32 vS64FullMulOdd(vSInt32 a, vSInt32 b);
vSInt32 vS64HalfMultiply(vSInt32 a, vSInt32 b);
vSInt32 vS64Neg(vSInt32 input);
vUInt32 vS64Sub(vUInt32 a, vUInt32 b);
vSInt32 vS64SubS(vSInt32 a, vSInt32 b);
vSInt8 vS8Divide(vSInt8 numerator, vSInt8 denominator, vSInt8 * VMISC_NULLABLE remainder);
vSInt8 vS8HalfMultiply(vSInt8 a, vSInt8 b);
float vSasum(int32_t count, const vFloat * VMISC_NONNULL x);
void vSaxpy(int32_t count, float alpha, const vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vScopy(int32_t count, const vFloat * VMISC_NONNULL input, vFloat * VMISC_NONNULL output);
float vSdot(int32_t count, const vFloat * VMISC_NONNULL x, const vFloat * VMISC_NONNULL y);
void vSgeadd(int32_t rows, int32_t columns, const vFloat * VMISC_NONNULL a, char form_a, const vFloat * VMISC_NONNULL b, char form_b, vFloat * VMISC_NONNULL result);
void vSgemm(int32_t rows, int32_t inner, int32_t columns, const vFloat * VMISC_NONNULL a, char form_a, const vFloat * VMISC_NONNULL b, char form_b, vFloat * VMISC_NONNULL c, float alpha, float beta, vFloat * VMISC_NONNULL result);
void vSgemtx(int32_t rows, int32_t columns, float alpha, const vFloat * VMISC_NONNULL matrix, const vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vSgemul(int32_t rows, int32_t inner, int32_t columns, const vFloat * VMISC_NONNULL a, char form_a, const vFloat * VMISC_NONNULL b, char form_b, vFloat * VMISC_NONNULL result);
void vSgemv(char form, int32_t rows, int32_t columns, float alpha, const vFloat * VMISC_NONNULL matrix, const vFloat * VMISC_NONNULL x, float beta, vFloat * VMISC_NONNULL y);
void vSgemx(int32_t rows, int32_t columns, float alpha, const vFloat * VMISC_NONNULL matrix, const vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vSgesub(int32_t rows, int32_t columns, const vFloat * VMISC_NONNULL a, char form_a, const vFloat * VMISC_NONNULL b, char form_b, vFloat * VMISC_NONNULL result);
void vSgetmi(int32_t size, vFloat * VMISC_NONNULL matrix);
void vSgetmo(int32_t rows, int32_t columns, const vFloat * VMISC_NONNULL input, vFloat * VMISC_NONNULL output);
void vSgevv(int32_t rows, int32_t columns, const vFloat * VMISC_NONNULL x, const vFloat * VMISC_NONNULL y, vFloat * VMISC_NONNULL result);
void vSnaxpy(int32_t count, int32_t length, const vFloat * VMISC_NONNULL factors, const vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vSndot(int32_t count, int32_t length, float * VMISC_NONNULL result, int32_t mode, const vFloat * VMISC_NONNULL x, const vFloat * VMISC_NONNULL y);
float vSnorm2(int32_t count, const vFloat * VMISC_NONNULL x);
float vSnrm2(int32_t count, const vFloat * VMISC_NONNULL x);
void vSrot(int32_t count, vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y, float cosine, float sine);
void vSscal(int32_t count, float alpha, vFloat * VMISC_NONNULL x);
float vSsum(int32_t count, const vFloat * VMISC_NONNULL x);
void vSswap(int32_t count, vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vSyax(int32_t count, float alpha, const vFloat * VMISC_NONNULL x, vFloat * VMISC_NONNULL y);
void vSzaxpy(int32_t count, float alpha, const vFloat * VMISC_NONNULL x, const vFloat * VMISC_NONNULL y, vFloat * VMISC_NONNULL result);
void vU1024Add(const vU1024 * VMISC_NONNULL a, const vU1024 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
void vU1024AddS(const vU1024 * VMISC_NONNULL a, const vU1024 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
void vU1024Divide(const vU1024 * VMISC_NONNULL numerator, const vU1024 * VMISC_NONNULL denominator, vU1024 * VMISC_NONNULL quotient, vU1024 * VMISC_NULLABLE remainder);
void vU1024HalfMultiply(const vU1024 * VMISC_NONNULL a, const vU1024 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
void vU1024Mod(const vU1024 * VMISC_NONNULL numerator, const vU1024 * VMISC_NONNULL denominator, vU1024 * VMISC_NONNULL remainder);
void vU1024Neg(const vU1024 * VMISC_NONNULL input, vU1024 * VMISC_NONNULL result);
void vU1024Sub(const vU1024 * VMISC_NONNULL a, const vU1024 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
void vU1024SubS(const vU1024 * VMISC_NONNULL a, const vU1024 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
vUInt32 vU128Add(vUInt32 a, vUInt32 b);
vUInt32 vU128AddS(vUInt32 a, vUInt32 b);
vUInt32 vU128Divide(vUInt32 numerator, vUInt32 denominator, vUInt32 * VMISC_NULLABLE remainder);
void vU128FullMultiply(const vU128 * VMISC_NONNULL a, const vU128 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
vUInt32 vU128HalfMultiply(vUInt32 a, vUInt32 b);
vUInt32 vU128Neg(vUInt32 input);
vUInt32 vU128Sub(vUInt32 a, vUInt32 b);
vUInt32 vU128SubS(vUInt32 a, vUInt32 b);
vUInt16 vU16Divide(vUInt16 numerator, vUInt16 denominator, vUInt16 * VMISC_NULLABLE remainder);
vUInt16 vU16HalfMultiply(vUInt16 a, vUInt16 b);
void vU256Add(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
void vU256AddS(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
void vU256Divide(const vU256 * VMISC_NONNULL numerator, const vU256 * VMISC_NONNULL denominator, vU256 * VMISC_NONNULL quotient, vU256 * VMISC_NULLABLE remainder);
void vU256FullMultiply(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
void vU256HalfMultiply(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
void vU256Mod(const vU256 * VMISC_NONNULL numerator, const vU256 * VMISC_NONNULL denominator, vU256 * VMISC_NONNULL remainder);
void vU256Neg(const vU256 * VMISC_NONNULL input, vU256 * VMISC_NONNULL result);
void vU256Sub(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
void vU256SubS(const vU256 * VMISC_NONNULL a, const vU256 * VMISC_NONNULL b, vU256 * VMISC_NONNULL result);
vUInt32 vU32Divide(vUInt32 numerator, vUInt32 denominator, vUInt32 * VMISC_NULLABLE remainder);
vUInt32 vU32FullMulEven(vUInt32 a, vUInt32 b);
vUInt32 vU32FullMulOdd(vUInt32 a, vUInt32 b);
vUInt32 vU32HalfMultiply(vUInt32 a, vUInt32 b);
void vU512Add(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
void vU512AddS(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
void vU512Divide(const vU512 * VMISC_NONNULL numerator, const vU512 * VMISC_NONNULL denominator, vU512 * VMISC_NONNULL quotient, vU512 * VMISC_NULLABLE remainder);
void vU512FullMultiply(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU1024 * VMISC_NONNULL result);
void vU512HalfMultiply(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
void vU512Mod(const vU512 * VMISC_NONNULL numerator, const vU512 * VMISC_NONNULL denominator, vU512 * VMISC_NONNULL remainder);
void vU512Neg(const vU512 * VMISC_NONNULL input, vU512 * VMISC_NONNULL result);
void vU512Sub(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
void vU512SubS(const vU512 * VMISC_NONNULL a, const vU512 * VMISC_NONNULL b, vU512 * VMISC_NONNULL result);
vUInt32 vU64Add(vUInt32 a, vUInt32 b);
vUInt32 vU64AddS(vUInt32 a, vUInt32 b);
vUInt32 vU64Divide(vUInt32 numerator, vUInt32 denominator, vUInt32 * VMISC_NULLABLE remainder);
vUInt32 vU64FullMulEven(vUInt32 a, vUInt32 b);
vUInt32 vU64FullMulOdd(vUInt32 a, vUInt32 b);
vUInt32 vU64HalfMultiply(vUInt32 a, vUInt32 b);
vUInt32 vU64Neg(vUInt32 input);
vUInt32 vU64Sub(vUInt32 a, vUInt32 b);
vUInt32 vU64SubS(vUInt32 a, vUInt32 b);
vUInt8 vU8Divide(vUInt8 numerator, vUInt8 denominator, vUInt8 * VMISC_NULLABLE remainder);
vUInt8 vU8HalfMultiply(vUInt8 a, vUInt8 b);
vFloat vacosf(vFloat input);
vFloat vacoshf(vFloat input);
vFloat vasinf(vFloat input);
vFloat vasinhf(vFloat input);
vFloat vatan2f(vFloat y, vFloat x);
vFloat vatanf(vFloat input);
vFloat vatanhf(vFloat input);
vFloat vceilf(vFloat input);
vUInt32 vclassifyf(vFloat input);
vFloat vcopysignf(vFloat magnitude, vFloat sign);
vFloat vcosf(vFloat input);
vFloat vcoshf(vFloat input);
vFloat vcospif(vFloat input);
vFloat vdivf(vFloat numerator, vFloat denominator);
vFloat vexp2f(vFloat input);
vFloat vexpf(vFloat input);
vFloat vexpm1f(vFloat input);
vFloat vfabf(vFloat input);
vFloat vfabsf(vFloat input);
vFloat vfloorf(vFloat input);
vFloat vfmodf(vFloat x, vFloat y);
vFloat vintf(vFloat input);
vFloat vipowf(vFloat base, vSInt32 exponent);
vFloat vlog10f(vFloat input);
vFloat vlog1pf(vFloat input);
vFloat vlog2f(vFloat input);
vFloat vlogbf(vFloat input);
vFloat vlogf(vFloat input);
vFloat vnextafterf(vFloat from, vFloat toward);
vFloat vnintf(vFloat input);
vFloat vpowf(vFloat base, vFloat exponent);
vFloat vrecf(vFloat input);
vFloat vremainderf(vFloat x, vFloat y);
vFloat vremquof(vFloat x, vFloat y, vUInt32 * VMISC_NONNULL quotient);
vFloat vrsqrtf(vFloat input);
vFloat vscalbf(vFloat x, vSInt32 exponent);
vUInt32 vsignbitf(vFloat input);
vFloat vsincosf(vFloat x, vFloat * VMISC_NONNULL cosine);
vFloat vsinf(vFloat input);
vFloat vsinhf(vFloat input);
vFloat vsinpif(vFloat input);
vFloat vsqrtf(vFloat input);
vUInt32 vtablelookup(vSInt32 indices, uint32_t * VMISC_NONNULL table);
vFloat vtanf(vFloat input);
vFloat vtanhf(vFloat input);
vFloat vtanpif(vFloat input);
vFloat vtruncf(vFloat input);

#ifdef __cplusplus
}
#endif

#undef VMISC_NONNULL
#undef VMISC_NULLABLE

#endif
