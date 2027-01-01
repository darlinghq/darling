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
 * _simd_exp_f4 and _simd_log_f4, the functions behind the simd exp() and log()
 * of a float4. Each lane is computed in double and rounded once, which also
 * gives the special values of exp() and log().
 */

#include "math.h"

typedef float explog_float4 __attribute__((ext_vector_type(4)));

explog_float4 _simd_exp_f4(explog_float4 x)
{
	for (int i = 0; i < 4; i++)
		x[i] = (float)exp((double)x[i]);
	return x;
}

explog_float4 _simd_log_f4(explog_float4 x)
{
	for (int i = 0; i < 4; i++)
		x[i] = (float)log((double)x[i]);
	return x;
}
