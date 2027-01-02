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

#include <vDSP/vDSP.h>
#include <math.h>
#include <stddef.h>


static bool sortLess(float a, float b, int order)
{
	// GUESS: NaNs sort last in either direction.
	if (isnan(b))
		return !isnan(a);
	if (isnan(a))
		return false;
	return order > 0 ? a < b : a > b;
}

static void sift(const float *values, float *data, vDSP_Length *indices, vDSP_Length root, vDSP_Length n, int order)
{
	while (root < n / 2)
	{
		vDSP_Length child = 2 * root + 1;
		const vDSP_Length left = indices ? indices[child] : child;
		if (child + 1 < n)
		{
			const vDSP_Length right = indices ? indices[child + 1] : child + 1;
			if (sortLess(values[left], values[right], order))
				++child;
		}
		const vDSP_Length rootIndex = indices ? indices[root] : root;
		const vDSP_Length childIndex = indices ? indices[child] : child;
		if (!sortLess(values[rootIndex], values[childIndex], order))
			return;
		if (indices)
		{
			indices[root] = childIndex;
			indices[child] = rootIndex;
		}
		else
		{
			const float value = values[root];
			data[root] = data[child];
			data[child] = value;
		}
		root = child;
	}
}

static bool sortLessD(double a, double b, int order)
{
	// GUESS: NaNs sort last in either direction.
	if (isnan(b))
		return !isnan(a);
	if (isnan(a))
		return false;
	return order > 0 ? a < b : a > b;
}

static void siftD(const double *values, double *data, vDSP_Length *indices, vDSP_Length root, vDSP_Length n, int order)
{
	while (root < n / 2)
	{
		vDSP_Length child = 2 * root + 1;
		const vDSP_Length left = indices ? indices[child] : child;
		if (child + 1 < n)
		{
			const vDSP_Length right = indices ? indices[child + 1] : child + 1;
			if (sortLessD(values[left], values[right], order))
				++child;
		}
		const vDSP_Length rootIndex = indices ? indices[root] : root;
		const vDSP_Length childIndex = indices ? indices[child] : child;
		if (!sortLessD(values[rootIndex], values[childIndex], order))
			return;
		if (indices)
		{
			indices[root] = childIndex;
			indices[child] = rootIndex;
		}
		else
		{
			const double value = values[root];
			data[root] = data[child];
			data[child] = value;
		}
		root = child;
	}
}

void vDSP_vsort(float *values, vDSP_Length n, int order)
{
	for (vDSP_Length root = n / 2; root > 0; --root)
		sift(values, values, NULL, root - 1, n, order);
	while (n > 1)
	{
		--n;
		const float value = values[0];
		values[0] = values[n];
		values[n] = value;
		sift(values, values, NULL, 0, n, order);
	}
}

void vDSP_vsortD(double *values, vDSP_Length n, int order)
{
	for (vDSP_Length root = n / 2; root > 0; --root)
		siftD(values, values, NULL, root - 1, n, order);
	while (n > 1)
	{
		--n;
		const double value = values[0];
		values[0] = values[n];
		values[n] = value;
		siftD(values, values, NULL, 0, n, order);
	}
}

void vDSP_vsorti(const float *values, vDSP_Length *indices, vDSP_Length *scratch, vDSP_Length n, int order)
{
	(void)scratch;
	for (vDSP_Length root = n / 2; root > 0; --root)
		sift(values, NULL, indices, root - 1, n, order);
	while (n > 1)
	{
		--n;
		const vDSP_Length index = indices[0];
		indices[0] = indices[n];
		indices[n] = index;
		sift(values, NULL, indices, 0, n, order);
	}
}

void vDSP_vsortiD(const double *values, vDSP_Length *indices, vDSP_Length *scratch, vDSP_Length n, int order)
{
	(void)scratch;
	for (vDSP_Length root = n / 2; root > 0; --root)
		siftD(values, NULL, indices, root - 1, n, order);
	while (n > 1)
	{
		--n;
		const vDSP_Length index = indices[0];
		indices[0] = indices[n];
		indices[n] = index;
		siftD(values, NULL, indices, 0, n, order);
	}
}

void vDSP_vclipc(const float *a, vDSP_Stride ia, const float *lower, const float *upper, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length *below, vDSP_Length *above)
{
	vDSP_Length lows = 0, highs = 0;
	if (n != 0)
	{
		const float low = *lower, high = *upper;
		for (vDSP_Length i = 0; i < n; ++i)
		{
			float value = a[(vDSP_Stride)i * ia];
			if (value < low)
			{
				value = low;
				++lows;
			}
			else if (value > high)
			{
				value = high;
				++highs;
			}
			out[(vDSP_Stride)i * iout] = value;
		}
	}
	*below = lows;
	*above = highs;
}

void vDSP_vclipcD(const double *a, vDSP_Stride ia, const double *lower, const double *upper, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length *below, vDSP_Length *above)
{
	vDSP_Length lows = 0, highs = 0;
	if (n != 0)
	{
		const double low = *lower, high = *upper;
		for (vDSP_Length i = 0; i < n; ++i)
		{
			double value = a[(vDSP_Stride)i * ia];
			if (value < low)
			{
				value = low;
				++lows;
			}
			else if (value > high)
			{
				value = high;
				++highs;
			}
			out[(vDSP_Stride)i * iout] = value;
		}
	}
	*below = lows;
	*above = highs;
}

void vDSP_vsimps(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const float step = *scale;
	float older = a[0], previous = older, even = 0, odd = 0;
	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const float current = a[(vDSP_Stride)i * ia];
		if (i == 1)
			odd = (step / 2) * (previous + current);
		else if (i & 1)
			odd += (step / 3) * (older + 4 * previous + current);
		else
			even += (step / 3) * (older + 4 * previous + current);
		out[(vDSP_Stride)i * iout] = i & 1 ? odd : even;
		older = previous;
		previous = current;
	}
}

void vDSP_vsimpsD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const double step = *scale;
	double older = a[0], previous = older, even = 0, odd = 0;
	out[0] = 0;
	for (vDSP_Length i = 1; i < n; ++i)
	{
		const double current = a[(vDSP_Stride)i * ia];
		if (i == 1)
			odd = (step / 2) * (previous + current);
		else if (i & 1)
			odd += (step / 3) * (older + 4 * previous + current);
		else
			even += (step / 3) * (older + 4 * previous + current);
		out[(vDSP_Stride)i * iout] = i & 1 ? odd : even;
		older = previous;
		previous = current;
	}
}

void vDSP_nzcros(const float *a, vDSP_Stride ia, vDSP_Length limit, vDSP_Length *index, vDSP_Length *count, vDSP_Length n)
{
	vDSP_Length crossings = 0, last = 0;
	if (n != 0 && limit != 0)
	{
		bool negative = a[0] < 0;
		for (vDSP_Length i = 1; i < n; ++i)
		{
			const bool next = a[(vDSP_Stride)i * ia] < 0;
			if (next != negative)
			{
				negative = next;
				last = i;
				if (++crossings == limit)
					break;
			}
		}
	}
	// QUIRK: the index is zero if there were too few crossings.
	// macOS 27.3 arm64 black-box observation (tier 2).
	// Test: testObservedVectors.
	*index = crossings == limit ? (vDSP_Length)((vDSP_Stride)last * ia) : 0;
	*count = crossings;
}

void vDSP_nzcrosD(const double *a, vDSP_Stride ia, vDSP_Length limit, vDSP_Length *index, vDSP_Length *count, vDSP_Length n)
{
	vDSP_Length crossings = 0, last = 0;
	if (n != 0 && limit != 0)
	{
		bool negative = a[0] < 0;
		for (vDSP_Length i = 1; i < n; ++i)
		{
			const bool next = a[(vDSP_Stride)i * ia] < 0;
			if (next != negative)
			{
				negative = next;
				last = i;
				if (++crossings == limit)
					break;
			}
		}
	}
	// QUIRK: the index is zero if there were too few crossings.
	// macOS 27.3 arm64 black-box observation (tier 2).
	// Test: testObservedVectors.
	*index = crossings == limit ? (vDSP_Length)((vDSP_Stride)last * ia) : 0;
	*count = crossings;
}
