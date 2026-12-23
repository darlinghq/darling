// Copyright (C) 2026 Lubos Dolezel
//
// simd_orient() of three double2 points: positive for a counterclockwise
// triangle, negative for a clockwise one, zero for collinear points, also
// where rounding hides the answer from a plain determinant. Prints OK, or the
// failures with a non-zero exit status.
#include <simd/simd.h>
#include <stdio.h>

static int failures;

static void check(const char *name, int ok) {
	if (!ok) {
		printf("FAIL: %s\n", name);
		failures++;
	}
}

int main(void) {
	const simd_double2 o = {0, 0}, x = {1, 0}, y = {0, 1};
	check("counterclockwise", simd_orient(o, x, y) == 1);
	check("clockwise", simd_orient(o, y, x) == -1);
	check("collinear", simd_orient(o, x, (simd_double2){2, 0}) == 0);
	check("repeated point", simd_orient(x, x, y) == 0);

	// Three points of the line y = x, far from the origin relative to their spacing.
	const simd_double2 p = {0.5, 0.5}, q = {12, 12}, r = {24, 24};
	check("collinear diagonal", simd_orient(p, q, r) == 0);
	// One unit in the last place off the line.
	const simd_double2 above = {0.5, 0.5 + 0x1p-53}, below = {0.5, 0.5 - 0x1p-54};
	check("just above the line", simd_orient(above, q, r) > 0);
	check("just below the line", simd_orient(below, q, r) < 0);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
