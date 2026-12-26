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
/*
 * The functions behind the simd round() of float and double vectors: each lane
 * is rounded as round() does it, to the nearest integer with halfway cases away
 * from zero, whatever the rounding direction is.
 */

#include "math.h"

typedef float round_float4 __attribute__((ext_vector_type(4)));
typedef float round_float8 __attribute__((ext_vector_type(8)));
typedef float round_float16 __attribute__((ext_vector_type(16)));
typedef double round_double2 __attribute__((ext_vector_type(2)));
typedef double round_double4 __attribute__((ext_vector_type(4)));
typedef double round_double8 __attribute__((ext_vector_type(8)));

/* The simd headers call the wider forms only from code built for AVX or AVX-512,
 * which passes them in the ymm and zmm registers. */
#if defined(__x86_64__) || defined(__i386__)
#define ROUND_256 __attribute__((target("avx2")))
#define ROUND_512 __attribute__((target("avx512f")))
#else
#define ROUND_256
#define ROUND_512
#endif

#define SIMD_ROUND(attributes, name, type, lanes, function) \
	attributes type name(type x) \
	{ \
		type result; \
		for (int i = 0; i < lanes; i++) \
			result[i] = function(x[i]); \
		return result; \
	}

SIMD_ROUND(, _simd_round_f4, round_float4, 4, roundf)
SIMD_ROUND(ROUND_256, _simd_round_f8, round_float8, 8, roundf)
SIMD_ROUND(ROUND_512, _simd_round_f16, round_float16, 16, roundf)
SIMD_ROUND(, _simd_round_d2, round_double2, 2, round)
SIMD_ROUND(ROUND_256, _simd_round_d4, round_double4, 4, round)
SIMD_ROUND(ROUND_512, _simd_round_d8, round_double8, 8, round)
