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
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static int32_t extremum(int32_t count, const vFloat *x, bool magnitude, bool largest)
{
	const int32_t vectors = count / 4;
	if (vectors <= 0)
		return 0;
	int32_t best = 0;
	float value = magnitude ? fabsf(x[0][0]) : x[0][0];
	for (int32_t i = 0; i < vectors; ++i)
		for (int lane = 0; lane < 4; ++lane)
		{
			const float sample = magnitude ? fabsf(x[i][lane]) : x[i][lane];
			if (largest ? sample > value : sample < value)
			{
				value = sample;
				best = 4 * i + lane;
			}
		}
	return best;
}

int32_t vIsamax(int32_t count, const vFloat *x)
{
	return extremum(count, x, true, true);
}

int32_t vIsamin(int32_t count, const vFloat *x)
{
	return extremum(count, x, true, false);
}

int32_t vIsmax(int32_t count, const vFloat *x)
{
	return extremum(count, x, false, true);
}

int32_t vIsmin(int32_t count, const vFloat *x)
{
	return extremum(count, x, false, false);
}

float vSasum(int32_t count, const vFloat *x)
{
	float total = 0;
	for (int32_t i = 0; i < count / 4; ++i)
		for (int lane = 0; lane < 4; ++lane)
			total += fabsf(x[i][lane]);
	return total;
}

float vSsum(int32_t count, const vFloat *x)
{
	float total = 0;
	for (int32_t i = 0; i < count / 4; ++i)
		for (int lane = 0; lane < 4; ++lane)
			total += x[i][lane];
	return total;
}

void vSaxpy(int32_t count, float alpha, const vFloat *x, vFloat *y)
{
	for (int32_t i = 0; i < count / 4; ++i)
		y[i] += x[i] * alpha;
}

void vScopy(int32_t count, const vFloat *input, vFloat *output)
{
	if (count >= 4)
		memmove(output, input, (size_t)(count / 4) * sizeof(*output));
}

float vSdot(int32_t count, const vFloat *x, const vFloat *y)
{
	float total = 0;
	for (int32_t i = 0; i < count / 4; ++i)
		for (int lane = 0; lane < 4; ++lane)
			total += x[i][lane] * y[i][lane];
	return total;
}

float vSnorm2(int32_t count, const vFloat *x)
{
	return sqrtf(vSdot(count, x, x));
}

float vSnrm2(int32_t count, const vFloat *x)
{
	/* A double accumulator can square any finite float without range loss. */
	double total = 0;
	for (int32_t i = 0; i < count / 4; ++i)
		for (int lane = 0; lane < 4; ++lane)
		{
			const double value = x[i][lane];
			total += value * value;
		}
	return (float)sqrt(total);
}

void vSrot(int32_t count, vFloat *x, vFloat *y, float cosine, float sine)
{
	for (int32_t i = 0; i < count / 4; ++i)
	{
		const vFloat a = x[i], b = y[i];
		x[i] = cosine * a + sine * b;
		y[i] = cosine * b - sine * a;
	}
}

void vSscal(int32_t count, float alpha, vFloat *x)
{
	for (int32_t i = 0; i < count / 4; ++i)
		x[i] *= alpha;
}

void vSswap(int32_t count, vFloat *x, vFloat *y)
{
	for (int32_t i = 0; i < count / 4; ++i)
	{
		const vFloat tmp = x[i];
		x[i] = y[i];
		y[i] = tmp;
	}
}

void vSyax(int32_t count, float alpha, const vFloat *x, vFloat *y)
{
	for (int32_t i = 0; i < count / 4; ++i)
		y[i] = alpha * x[i];
}

void vSzaxpy(int32_t count, float alpha, const vFloat *x, const vFloat *y, vFloat *result)
{
	for (int32_t i = 0; i < count / 4; ++i)
		result[i] = alpha * x[i] + y[i];
}

static bool matrix_shape(int32_t rows, int32_t columns)
{
	return rows > 0 && columns > 0 && rows % 4 == 0 && columns % 4 == 0 &&
		(size_t)rows <= (SIZE_MAX / sizeof(float)) / (size_t)columns;
}

static float lane_at(const vFloat *p, size_t i)
{
	return p[i / 4][i % 4];
}

static void set_lane(vFloat *p, size_t i, float value)
{
	p[i / 4][i % 4] = value;
}

void vSnaxpy(int32_t count, int32_t length, const vFloat *factors, const vFloat *x, vFloat *y)
{
	if (!matrix_shape(count, length))
		return;
	const size_t stride = (size_t)length / 4;
	/* Each factor scales its corresponding row, observed on macOS 27.3. */
	for (int32_t i = 0; i < count; ++i)
		vSaxpy(length, lane_at(factors, i), x + i * stride, y + i * stride);
}

void vSndot(int32_t count, int32_t length, float *result, int32_t mode,
	const vFloat *x, const vFloat *y)
{
	if (!matrix_shape(count, length) || mode < 1 || mode > 4)
		return;
	const size_t stride = (size_t)length / 4;
	for (int32_t i = 0; i < count; ++i)
	{
		float dot = vSdot(length, x + i * stride, y + i * stride);
		if (mode == 2 || mode == 4)
			dot = -dot;
		if (mode <= 2)
			result[i] = dot;
		else
			result[i] += dot;
	}
}

static bool transposed(char form)
{
	/* QUIRK: uppercase N selects the original matrix. Lowercase n selects
	 * the transpose. Evidence: tier 2, observed on macOS 10.14.4 and 26.7.3
	 * (x86_64) and 27.3 (arm64).
	 * Test: test_quirk_matrix_form.
	 */
	return form != 'N';
}

static float matrix_at(const vFloat *matrix, size_t row, size_t column,
	size_t rows, size_t columns, bool transpose)
{
	return lane_at(matrix, transpose ? column * rows + row : row * columns + column);
}

static void matrix_add(int32_t rows, int32_t columns, const vFloat *a, char form_a,
	const vFloat *b, char form_b, vFloat *out, bool subtract)
{
	if (!matrix_shape(rows, columns))
		return;
	const bool transpose_a = transposed(form_a), transpose_b = transposed(form_b);
	for (int32_t row = 0; row < rows; ++row)
		for (int32_t column = 0; column < columns; ++column)
		{
			const float u = matrix_at(a, row, column, rows, columns, transpose_a);
			const float v = matrix_at(b, row, column, rows, columns, transpose_b);
			set_lane(out, (size_t)row * columns + column, subtract ? u - v : u + v);
		}
}

void vSgeadd(int32_t rows, int32_t columns, const vFloat *a, char form_a,
	const vFloat *b, char form_b, vFloat *result)
{
	matrix_add(rows, columns, a, form_a, b, form_b, result, false);
}

void vSgesub(int32_t rows, int32_t columns, const vFloat *a, char form_a,
	const vFloat *b, char form_b, vFloat *result)
{
	matrix_add(rows, columns, a, form_a, b, form_b, result, true);
}

static void matrix_multiply(int32_t rows, int32_t inner, int32_t columns,
	const vFloat *a, bool transpose_a, const vFloat *b, bool transpose_b,
	const vFloat *c, float alpha, float beta, vFloat *out)
{
	if (!matrix_shape(rows, inner) || !matrix_shape(inner, columns) ||
		!matrix_shape(rows, columns))
		return;
	for (int32_t row = 0; row < rows; ++row)
		for (int32_t column = 0; column < columns; ++column)
		{
			float total = 0;
			for (int32_t k = 0; k < inner; ++k)
				total += matrix_at(a, row, k, rows, inner, transpose_a) *
					matrix_at(b, k, column, inner, columns, transpose_b);
			const size_t i = (size_t)row * columns + column;
			if (beta != 0)
				total = alpha * total + beta * lane_at(c, i);
			else
				total *= alpha;
			set_lane(out, i, total);
		}
}

void vSgemm(int32_t rows, int32_t inner, int32_t columns, const vFloat *a, char form_a,
	const vFloat *b, char form_b, vFloat *c, float alpha, float beta, vFloat *result)
{
	matrix_multiply(rows, inner, columns, a, transposed(form_a), b, transposed(form_b),
		c, alpha, beta, result);
}

void vSgemul(int32_t rows, int32_t inner, int32_t columns, const vFloat *a, char form_a,
	const vFloat *b, char form_b, vFloat *result)
{
	matrix_multiply(rows, inner, columns, a, transposed(form_a), b, transposed(form_b),
		NULL, 1, 0, result);
}

static void matvec(bool transpose, int32_t rows, int32_t columns, float alpha,
	const vFloat *matrix, const vFloat *x, float beta, vFloat *y)
{
	if (!matrix_shape(rows, columns))
		return;
	const int32_t height = transpose ? columns : rows;
	const int32_t width = transpose ? rows : columns;
	for (int32_t row = 0; row < height; ++row)
	{
		float total = 0;
		for (int32_t column = 0; column < width; ++column)
			total += matrix_at(matrix, row, column, height, width, transpose) * lane_at(x, column);
		if (beta != 0)
			total = alpha * total + beta * lane_at(y, row);
		else
			total *= alpha;
		set_lane(y, row, total);
	}
}

void vSgemv(char form, int32_t rows, int32_t columns, float alpha,
	const vFloat *matrix, const vFloat *x, float beta, vFloat *y)
{
	matvec(transposed(form), rows, columns, alpha, matrix, x, beta, y);
}

void vSgemtx(int32_t rows, int32_t columns, float alpha, const vFloat *matrix,
	const vFloat *x, vFloat *y)
{
	matvec(true, rows, columns, alpha, matrix, x, 1, y);
}

void vSgemx(int32_t rows, int32_t columns, float alpha, const vFloat *matrix,
	const vFloat *x, vFloat *y)
{
	matvec(false, rows, columns, alpha, matrix, x, 1, y);
}

void vSgetmi(int32_t size, vFloat *matrix)
{
	if (!matrix_shape(size, size))
		return;
	for (int32_t row = 0; row < size; ++row)
		for (int32_t column = row + 1; column < size; ++column)
		{
			const size_t i = (size_t)row * size + column;
			const size_t j = (size_t)column * size + row;
			const float old = lane_at(matrix, i);
			set_lane(matrix, i, lane_at(matrix, j));
			set_lane(matrix, j, old);
		}
}

void vSgetmo(int32_t rows, int32_t columns, const vFloat *input, vFloat *output)
{
	if (!matrix_shape(rows, columns))
		return;
	for (int32_t row = 0; row < rows; ++row)
		for (int32_t column = 0; column < columns; ++column)
			set_lane(output, (size_t)column * rows + row,
				lane_at(input, (size_t)row * columns + column));
}

void vSgevv(int32_t rows, int32_t columns, const vFloat *x, const vFloat *y, vFloat *result)
{
	if (!matrix_shape(rows, columns))
		return;
	/* Multiply a column by a row. The arm64 macOS 27.3 input overwrite
	 * contradicts the documented output contract.
	 */
	const size_t width = (size_t)columns / 4;
	for (int32_t row = 0; row < rows; ++row)
	{
		const float factor = lane_at(x, row);
		for (size_t column = 0; column < width; ++column)
			result[(size_t)row * width + column] = factor * y[column];
	}
}
