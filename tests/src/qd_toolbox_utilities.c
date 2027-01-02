// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// QuickDraw's DeltaPoint, SlopeFromAngle and AngleFromSlope (32-bit only). The expected values are the
// documented contract (angles in clockwise degrees from 12 o'clock treated modulo 180, slopes as the horizontal
// over the vertical change with the negative y axis at 12 o'clock; the angle result of AngleFromSlope is
// within 1 degree of the correct one) and the values macOS 10.14.4 (i386) returned for the same calls
// (vd-upstream probe mac-probes/classic2/slope.py): the cases marked quirk pin the rounding of AngleFromSlope.
// Build for i386 (the functions are not available to 64-bit programs).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
	static const struct { short angle; int slope; } slopes[] = {
		{ 0, 0 }, { 1, -1144 }, { 10, -11556 }, { 30, -37837 }, { 44, -63287 }, { 45, -65536 }, { 46, -67865 }, { 60, -113512 },
		{ 89, -3754544 }, { 90, 2147483647 }, { 91, 3754544 }, { 120, 113512 }, { 135, 65536 }, { 150, 37837 }, { 179, 1144 },
		// modulo 180
		{ 180, 0 }, { 181, -1144 }, { 225, -65536 }, { 270, 2147483647 }, { 360, 0 }, { -1, 1144 }, { -45, 65536 }, { -90, 2147483647 },
		{ -135, -65536 }, { -180, 0 },
	};
	static const struct { int slope; short angle; int quirk; } angles[] = {
		{ -65536, 45, 0 }, { 65536, 135, 0 }, { 0, 180, 0 }, { 1, 180, 0 }, { -1, 0, 0 }, { 2147483647, 90, 0 }, { -2147483647 - 1, 90, 0 },
		{ 6553600, 90, 0 }, { -131072, 64, 1 }, { 131072, 116, 1 }, { -655360, 85, 1 }, { 655360, 95, 1 }, { -32768, 27, 1 }, { 32768, 153, 1 },
		{ 6554, 174, 1 }, { 114000, 120, 1 },
	};
	static const struct { short av, ah, bv, bh; short v, h; } deltas[] = {
		{ 10, 20, 3, 4, 7, 16 }, { 0, 0, 5, 9, -5, -9 }, { -7, 100, 7, -100, -14, 200 }, { 32767, 32767, -32768, -32768, -1, -1 },
		{ 5, 5, 5, 5, 0, 0 },
	};
	size_t i;

	for (i = 0; i < sizeof slopes / sizeof slopes[0]; i++) {
		Fixed got = SlopeFromAngle(slopes[i].angle);
		// macOS answers within a few parts per million of the exact tangent near 90 degrees, where the slope is very large
		long long diff = (long long)got - slopes[i].slope;
		long long tolerance = (slopes[i].angle == 89 || slopes[i].angle == 91) ? 20 : 0;
		CHECK(diff >= -tolerance && diff <= tolerance, "SlopeFromAngle(%d) = %d, expected %d", slopes[i].angle, (int)got, slopes[i].slope);
	}
	for (i = 0; i < sizeof angles / sizeof angles[0]; i++) {
		short got = AngleFromSlope(angles[i].slope);
		if (angles[i].quirk)
			CHECK(got == angles[i].angle, "AngleFromSlope(%d) = %d, expected %d (quirk)", angles[i].slope, got, angles[i].angle);
		else
			CHECK(got == angles[i].angle, "AngleFromSlope(%d) = %d, expected %d", angles[i].slope, got, angles[i].angle);
	}
	// within 1 degree of the true angle for every slope of a sweep, and the sign of the slope picks the half
	for (int tenths = 1; tenths < 900; tenths++) {
		double rad = tenths / 10.0 * 3.14159265358979 / 180.0;
		int slope = -(int)(tan(rad) * 65536.0 + 0.5);
		short got = AngleFromSlope(slope);
		double want = tenths / 10.0;
		CHECK(got >= want - 1.0 && got <= want + 1.0, "AngleFromSlope(%d) = %d, more than 1 degree from %.1f", slope, got, want);
		got = AngleFromSlope(-slope);
		CHECK(got >= 180 - want - 1.0 && got <= 180 - want + 1.0, "AngleFromSlope(%d) = %d, more than 1 degree from %.1f", -slope, got, 180 - want);
	}
	for (i = 0; i < sizeof deltas / sizeof deltas[0]; i++) {
		Point a = { deltas[i].av, deltas[i].ah }, b = { deltas[i].bv, deltas[i].bh };
		long got = DeltaPoint(a, b);
		CHECK((short)(got >> 16) == deltas[i].v && (short)(got & 0xFFFF) == deltas[i].h, "DeltaPoint((%d,%d),(%d,%d)) = (%d,%d), expected (%d,%d)",
			a.v, a.h, b.v, b.h, (short)(got >> 16), (short)(got & 0xFFFF), deltas[i].v, deltas[i].h);
	}
	if (failures) {
		printf("FAILED: %d\n", failures);
		return 1;
	}
	printf("PASS: qd_toolbox_utilities\n");
	return 0;
}
