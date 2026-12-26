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
/* _simd_sin_d2 and _simd_cos_d2, the functions behind the simd sin() and cos() of a double2. */

#include "math.h"

typedef double sincos_double2 __attribute__((ext_vector_type(2)));

sincos_double2 _simd_sin_d2(sincos_double2 x)
{
	return (sincos_double2){ sin(x[0]), sin(x[1]) };
}

sincos_double2 _simd_cos_d2(sincos_double2 x)
{
	return (sincos_double2){ cos(x[0]), cos(x[1]) };
}
