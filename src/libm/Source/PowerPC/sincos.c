/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * sincos for the ppc slice: GCC turns a sin and a cos of the same argument into one call of it.
 */
#include <math.h>

void sincos(double x, double *sinp, double *cosp)
{
	*sinp = sin(x);
	*cosp = cos(x);
}
