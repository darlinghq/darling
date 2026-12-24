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
 * The entry points behind simd_orient(). For three points (_simd_orient_pd2,
 * _pf2) the determinant of (b - a, c - a), which is positive for a
 * counterclockwise triangle; for two vectors (_vd2, _vf2) the determinant of
 * (a, b).
 *
 * The sign is exact. The determinant is the sum of six products of input
 * coordinates; each product is split into its rounded value and the rounding
 * error, and all twelve parts are added without loss (Knuth's two-sum, as in
 * Shewchuk, "Adaptive Precision Floating-Point Arithmetic", 1997). For double
 * this holds while no product overflows or underflows. A product of two floats
 * is exact as a double, so the float forms hold for all finite floats.
 */

typedef double orient_double2 __attribute__((ext_vector_type(2)));
typedef float orient_float2 __attribute__((ext_vector_type(2)));

/* Adds a term to an expansion: parts of increasing magnitude whose exact sum
 * is the value so far. The expansion grows by one part. */
static void add_term(double *parts, int *count, double term)
{
	for (int i = 0; i < *count; i++) {
		double sum = term + parts[i];
		double virtual_part = sum - term;
		double virtual_term = sum - virtual_part;
		parts[i] = (term - virtual_term) + (parts[i] - virtual_part);
		term = sum;
	}
	parts[(*count)++] = term;
}

static void add_product(double *parts, int *count, double x, double y)
{
	double product = x * y;
	add_term(parts, count, __builtin_fma(x, y, -product));
	add_term(parts, count, product);
}

/* From the smallest part up, so that the sum keeps the sign of the largest. */
static double sum_parts(const double *parts, int count)
{
	double result = 0;
	for (int i = 0; i < count; i++)
		result += parts[i];
	return result;
}

/* A determinant of floats can be too small for a float; rounding must not turn it into zero. */
static float keep_sign(double value)
{
	float result = (float)value;
	return result == 0 && value != 0 ? __builtin_copysignf(0x1p-149f, (float)__builtin_copysign(1.0, value)) : result;
}

double _simd_orient_pd2(orient_double2 a, orient_double2 b, orient_double2 c)
{
	double parts[12];
	int count = 0;

	add_product(parts, &count, a.x, b.y);
	add_product(parts, &count, -a.y, b.x);
	add_product(parts, &count, b.x, c.y);
	add_product(parts, &count, -b.y, c.x);
	add_product(parts, &count, c.x, a.y);
	add_product(parts, &count, -c.y, a.x);

	return sum_parts(parts, count);
}

float _simd_orient_pf2(orient_float2 a, orient_float2 b, orient_float2 c)
{
	double parts[6];
	int count = 0;

	add_term(parts, &count, (double)a.x * b.y);
	add_term(parts, &count, -(double)a.y * b.x);
	add_term(parts, &count, (double)b.x * c.y);
	add_term(parts, &count, -(double)b.y * c.x);
	add_term(parts, &count, (double)c.x * a.y);
	add_term(parts, &count, -(double)c.y * a.x);

	return keep_sign(sum_parts(parts, count));
}

double _simd_orient_vd2(orient_double2 a, orient_double2 b)
{
	double parts[4];
	int count = 0;

	add_product(parts, &count, a.x, b.y);
	add_product(parts, &count, -a.y, b.x);

	return sum_parts(parts, count);
}

float _simd_orient_vf2(orient_float2 a, orient_float2 b)
{
	/* The difference of two exact products has the sign of the exact difference. */
	return keep_sign((double)a.x * b.y - (double)a.y * b.x);
}
