/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef COMMUNICATIONSUI_SHIMS_H
#define COMMUNICATIONSUI_SHIMS_H

/* Core Animation's color matrix: four rows (red, green, blue, alpha) of five factors, the last one is an offset.
   No public header declares it. */
typedef struct CAColorMatrix {
	float m11, m12, m13, m14, m15;
	float m21, m22, m23, m24, m25;
	float m31, m32, m33, m34, m35;
	float m41, m42, m43, m44, m45;
} CAColorMatrix;

#endif
