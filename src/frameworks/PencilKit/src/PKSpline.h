/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The uniform cubic B-spline of PKStrokePath, on arrays of doubles. */

#ifndef PKSPLINE_H
#define PKSPLINE_H

#include <stddef.h>

/* The most values one control point can have. */
#define PK_SPLINE_MAX_DIMENSION 12

/* A step along the curve that changes the parametric value by less counts as none, so that walks along it end. */
#define PK_SPLINE_SMALLEST_STEP 1e-6

/*
 * Evaluates the spline at the parametric value t, which is limited to 0...count - 1.
 * points holds count control points of dimension values each; result gets dimension values.
 */
__attribute__((visibility("hidden"))) void PKSplineEvaluate(const double *points, size_t count, size_t dimension, double t, double *result);

/*
 * The parametric value at which the curve has moved by distance from t. The first two values of each point are its place.
 * Stops at the ends of the curve.
 */
__attribute__((visibility("hidden"))) double PKSplineOffsetByDistance(const double *points, size_t count, size_t dimension, double t, double distance);

/* The same for the change of the value with the given index, which must not decrease along the curve (a time). */
__attribute__((visibility("hidden"))) double PKSplineOffsetByValue(const double *points, size_t count, size_t dimension, size_t index, double t, double change);

/* How the tip of an ink reaches out from the curve. The first is for every ink that is not named. */
typedef enum { PK_TIP_PEN, PK_TIP_SOFT, PK_TIP_MARKER, PK_TIP_FOUNTAIN_PEN, PK_TIP_CRAYON, PK_TIP_REED } PKTip;

/* The distance from a point of the curve to the sides of the area that its tip covers. */
__attribute__((visibility("hidden"))) void PKTipReach(PKTip tip, double width, double height, double azimuth, double *x, double *y);

#endif
