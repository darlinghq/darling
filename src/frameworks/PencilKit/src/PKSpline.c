/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include "PKSpline.h"
#include <math.h>
#include <string.h>

static double clamp(double value, double low, double high)
{
	/* NaN becomes low. */
	return value > low ? (value > high ? high : value) : low;
}

/* The control point with the given index. Outside the array the line through the two end points goes on. */
static double control(const double *points, size_t count, size_t dimension, ptrdiff_t index, size_t value)
{
	ptrdiff_t last = (ptrdiff_t)count - 1;
	if (index >= 0 && index <= last)
		return points[(size_t)index * dimension + value];
	ptrdiff_t end = index < 0 ? 0 : last;
	ptrdiff_t next = count < 2 ? end : index < 0 ? 1 : last - 1;
	return 2 * points[(size_t)end * dimension + value] - points[(size_t)next * dimension + value];
}

void PKSplineEvaluate(const double *points, size_t count, size_t dimension, double t, double *result)
{
	if (count == 0) {
		memset(result, 0, dimension * sizeof(*result));
		return;
	}
	t = clamp(t, 0, (double)(count - 1));
	ptrdiff_t i = (ptrdiff_t)t;
	double u = t - (double)i, v = 1 - u;
	const double weight[4] = {
		v * v * v / 6,
		(3 * u * u * u - 6 * u * u + 4) / 6,
		(-3 * u * u * u + 3 * u * u + 3 * u + 1) / 6,
		u * u * u / 6,
	};
	for (size_t value = 0; value < dimension; ++value) {
		result[value] = 0;
		for (int k = 0; k < 4; ++k)
			/* The last point has weight 0 where i is the last index, so a point two past the end is never needed. */
			if (weight[k] != 0)
				result[value] += weight[k] * control(points, count, dimension, i - 1 + k, value);
	}
}

/*
 * The estimated length of the curve between the control values i and i + 1: the mean of its chord and of its Bezier
 * control polygon.
 */
static double segment_length(const double *points, size_t count, size_t dimension, ptrdiff_t i)
{
	double p[4][2], from[PK_SPLINE_MAX_DIMENSION], to[PK_SPLINE_MAX_DIMENSION], polygon = 0;
	PKSplineEvaluate(points, count, dimension, (double)i, from);
	PKSplineEvaluate(points, count, dimension, (double)(i + 1), to);
	for (size_t value = 0; value < 2; ++value) {
		double a = control(points, count, dimension, i, value), b = control(points, count, dimension, i + 1, value);
		p[0][value] = from[value];
		p[1][value] = (2 * a + b) / 3;
		p[2][value] = (a + 2 * b) / 3;
		p[3][value] = to[value];
	}
	for (int k = 0; k < 3; ++k)
		polygon += hypot(p[k + 1][0] - p[k][0], p[k + 1][1] - p[k][1]);
	return (hypot(to[0] - from[0], to[1] - from[1]) + polygon) / 2;
}

/*
 * QUIRK: the length of a segment counts as spread evenly over its parametric values, although the curve moves faster in
 * some parts of it, and the length is an estimate. Evidence: black-box observation with the public API on macOS 26.7.3
 * (tier 2). Test: tests/src/pencilkit_drawing.swift.
 */
double PKSplineOffsetByDistance(const double *points, size_t count, size_t dimension, double t, double distance)
{
	if (count < 2)
		return 0;
	double end = distance < 0 ? 0 : (double)(count - 1), left = fabs(distance);
	t = clamp(t, 0, (double)(count - 1));
	while (left > 0 && t != end) {
		double start = distance < 0 ? ceil(t) - 1 : floor(t), border = distance < 0 ? start : start + 1;
		double length = segment_length(points, count, dimension, (ptrdiff_t)start), rest = fabs(border - t) * length;
		if (rest > left)
			return left / length < PK_SPLINE_SMALLEST_STEP ? t : t + (distance < 0 ? -left : left) / length;
		left -= rest;
		t = border;
	}
	return t;
}

double PKSplineOffsetByValue(const double *points, size_t count, size_t dimension, size_t index, double t, double change)
{
	if (count < 2)
		return 0;
	double result[PK_SPLINE_MAX_DIMENSION], low = 0, high = (double)(count - 1);
	t = clamp(t, low, high);
	PKSplineEvaluate(points, count, dimension, t, result);
	double wanted = result[index] + change;
	if (!(wanted < result[index]) && !(wanted > result[index]))
		return t;
	if (change < 0)
		high = t;
	else
		low = t;
	const double start = t;
	for (int i = 0; i < 50; ++i) {
		double middle = (low + high) / 2;
		PKSplineEvaluate(points, count, dimension, middle, result);
		if (result[index] < wanted)
			low = middle;
		else
			high = middle;
	}
	t = (low + high) / 2;
	return fabs(t - start) < PK_SPLINE_SMALLEST_STEP ? start : t;
}
