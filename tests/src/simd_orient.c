// Copyright (C) 2026 Lubos Dolezel
//
// simd_orient() of three double2 points: positive for a counterclockwise
// triangle, negative for a clockwise one, zero for collinear points, also
// where rounding hides the answer from a plain determinant. Prints OK, or the
// failures with a non-zero exit status.
#include <simd/simd.h>
#include <math.h>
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

	// The float and the two-vector forms.
	const simd_float2 fo = {0, 0}, fx = {1, 0}, fy = {0, 1};
	check("pf2", _simd_orient_pf2(fo, fx, fy) == 1 && _simd_orient_pf2(fo, fy, fx) == -1);
	check("vf2", _simd_orient_vf2(fx, fy) == 1 && _simd_orient_vf2(fy, fx) == -1 && _simd_orient_vf2(fx, fx) == 0);
	check("vd2", _simd_orient_vd2(x, y) == 1 && _simd_orient_vd2(y, x) == -1 && _simd_orient_vd2(x, x) == 0);
	// Products that round to the same value.
	check("vd2 rounding", _simd_orient_vd2((simd_double2){1 + 0x1p-52, 1}, (simd_double2){1, 1 - 0x1p-52}) < 0);
	const simd_float2 fp = {0.5f, 0.5f}, fq = {12, 12}, fr = {24, 24};
	check("pf2 collinear", _simd_orient_pf2(fp, fq, fr) == 0);
	check("pf2 just above", _simd_orient_pf2((simd_float2){0.5f, 0.5f + 0x1p-24f}, fq, fr) > 0);
	// A determinant below the smallest float keeps its sign.
	const simd_float2 tx = {0x1p-100f, 0}, ty = {0, 0x1p-100f};
	check("vf2 tiny", _simd_orient_vf2(tx, ty) > 0 && _simd_orient_vf2(ty, tx) < 0);
	check("pf2 tiny", _simd_orient_pf2(fo, tx, ty) > 0 && _simd_orient_pf2(fo, ty, tx) < 0);

	// Magnitudes whose products would underflow or overflow a double.
	const double e = 0x1p-52, s = 0x1p-500;
	check("vd2 underflow", _simd_orient_vd2((simd_double2){s * (1 + e), s}, (simd_double2){s, s * (1 - e)}) < 0);
	const double t = 0x1p-530;
	check("pd2 underflow", simd_orient((simd_double2){0.5 * t, (0.5 + 0x1p-53) * t}, (simd_double2){12 * t, 12 * t},
		(simd_double2){24 * t, 24 * t}) > 0);
	check("vd2 overflow", _simd_orient_vd2((simd_double2){1e200, 0}, (simd_double2){0, 1e200}) == INFINITY);
	check("vd2 mixed scales", _simd_orient_vd2((simd_double2){1e200, 0}, (simd_double2){0, 1e-200}) > 0.999);
	check("pd2 overflow", simd_orient((simd_double2){0, 0}, (simd_double2){0, 1e200}, (simd_double2){1e200, 0}) == -INFINITY);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
