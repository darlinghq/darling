/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <DocumentCamera/DocumentCamera.h>

/*
 * QUIRK: a value that is no orientation acts as up. Undocumented; observed on macOS 26.7.3 (Intel) by calling the three
 * functions with -1, 8, 9 and 10 (black box, tier 2), and inferred for all other values. Test: tests/src/documentcamera.m.
 */
static long valid(long orientation) {
	return orientation >= 0 && orientation <= 7 ? orientation : 0;
}

long dc_orientationByRotatingLeft(long orientation) {
	static const long result[] = { 2, 3, 1, 0, 6, 7, 5, 4 };
	return result[valid(orientation)];
}

long dc_orientationByRotatingRight(long orientation) {
	static const long result[] = { 3, 2, 0, 1, 7, 6, 4, 5 };
	return result[valid(orientation)];
}

long dc_clockwiseRotationsFromUpToMatchOrientation(long orientation) {
	static const long result[] = { 0, 2, 3, 1 };
	return result[valid(orientation) & 3];
}
