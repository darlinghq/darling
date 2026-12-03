/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The pixels of a QuickDraw line. A line steps along its longer axis (the major one: rows when the line is steeper
// than 45 degrees) and has one pixel on every step; the position on the other axis (the minor one) is a rounded
// division. Horizontal, vertical and 45 degree lines are exact. The set of pixels does not depend on the direction
// in which the line is drawn.
//
// QUIRK: for the other slopes the pixel set follows an undocumented rule that differs from plain rounding. Seen from the
// end of the line whose minor coordinate is the smaller one, the offset on the minor axis on step i of `major` is
// floor((2*minor*i + major + a*minor + b) / (2*major)), where `minor` and `major` are the distances covered on the two
// axes and (a, b) depend on the line: for a steep line (rows are the major axis) (1, -1) when the major coordinate grows
// from that end and (-1, 0) when it falls; for a flat line (1, 0) when the major coordinate falls, and when it grows (1, 0)
// but with b = -1 if the minor distance divides the major one exactly. A pixel exactly between two others is therefore
// decided differently by the cases. Observed black-box on Mac OS X 10.14.4 (i386, tier 2) on every line of up to 12
// pixels in each direction and on 392 random lines of up to 140 pixels; no documentation says how the pixels are chosen.
// Test: tests/src/qd_lines.c (quirk_line_pixels_follow_the_observed_rule)

#include "QDLines.h"
#include <limits.h>
#include <stdlib.h>

void QDLineMinorOffsets(int major, int minor, bool steep, bool majorGrows, int *offsets)
{
	for (int i = 0; i <= major; i++) {
		if (minor == 0) {
			offsets[i] = 0;
		} else if (minor == major) {
			offsets[i] = i;
		} else {
			int a, b;
			if (steep) {
				a = majorGrows ? 1 : -1;
				b = majorGrows ? -1 : 0;
			} else {
				a = 1;
				b = majorGrows && major % minor == 0 ? -1 : 0;
			}
			offsets[i] = (int) ((2 * (long long) minor * i + major + (long long) a * minor + b) / (2 * (long long) major));
		}
	}
}

bool QDLineRowLeftmost(int x0, int y0, int x1, int y1, int *rowLeft)
{
	int dx = x1 - x0, dy = y1 - y0, ax = abs(dx);
	int rows = dy + 1;
	if (dx == 0) {
		for (int r = 0; r < rows; r++)
			rowLeft[r] = x0;
		return true;
	}
	if (dy > ax) {
		// Steep: one pixel per row. The offsets are counted from the end with the smaller x.
		int *offsets = malloc((size_t) rows * sizeof(int));
		if (!offsets)
			return false;
		if (dx > 0) {
			QDLineMinorOffsets(dy, ax, true, true, offsets);
			for (int r = 0; r < rows; r++)
				rowLeft[r] = x0 + offsets[r];
		} else {
			QDLineMinorOffsets(dy, ax, true, false, offsets);
			for (int r = 0; r < rows; r++)
				rowLeft[r] = x1 + offsets[dy - r];
		}
		free(offsets);
		return true;
	}
	// Flat or diagonal: several pixels may share a row. The minor axis (y) grows from the first end.
	int *offsets = malloc((size_t) (ax + 1) * sizeof(int));
	if (!offsets)
		return false;
	QDLineMinorOffsets(ax, dy, false, dx > 0, offsets);
	for (int r = 0; r < rows; r++)
		rowLeft[r] = INT_MAX;
	for (int i = 0; i <= ax; i++) {
		int x = dx > 0 ? x0 + i : x0 - i;
		if (x < rowLeft[offsets[i]])
			rowLeft[offsets[i]] = x;
	}
	free(offsets);
	return true;
}
