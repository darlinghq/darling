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

#ifndef SIMD_MATH_H
#define SIMD_MATH_H

#include <math.h>
#include <simd/base.h>
#include <simd/vector_types.h>

/*
 * Element-wise rounding of 2-, 3- and 4-element floating-point vectors, under
 * the names the public headers give the implementations behind ceil, floor and
 * trunc; the Swift simd overlay calls these names.
 */

#define SIMD_ROUNDING(V)                                                      \
SIMD_FN V __tg_ceil(V x) { return __builtin_elementwise_ceil(x); }            \
SIMD_FN V __tg_floor(V x) { return __builtin_elementwise_floor(x); }          \
SIMD_FN V __tg_trunc(V x) { return __builtin_elementwise_trunc(x); }

SIMD_ROUNDING(simd_float2)
SIMD_ROUNDING(simd_float3)
SIMD_ROUNDING(simd_float4)
SIMD_ROUNDING(simd_double2)
SIMD_ROUNDING(simd_double3)
SIMD_ROUNDING(simd_double4)
#undef SIMD_ROUNDING

#endif
