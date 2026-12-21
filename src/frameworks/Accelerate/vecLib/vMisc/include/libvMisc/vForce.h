/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _ACCELERATE_VFORCE_H_
#define _ACCELERATE_VFORCE_H_

#ifdef __cplusplus
extern "C" {
#endif

void vvacos(double *output, const double *input, const int *count);
void vvacosf(float *output, const float *input, const int *count);
void vvacosh(double *output, const double *input, const int *count);
void vvacoshf(float *output, const float *input, const int *count);
void vvasin(double *output, const double *input, const int *count);
void vvasinf(float *output, const float *input, const int *count);
void vvasinh(double *output, const double *input, const int *count);
void vvasinhf(float *output, const float *input, const int *count);
void vvatan(double *output, const double *input, const int *count);
void vvatanf(float *output, const float *input, const int *count);
void vvatanh(double *output, const double *input, const int *count);
void vvatanhf(float *output, const float *input, const int *count);
void vvceil(double *output, const double *input, const int *count);
void vvceilf(float *output, const float *input, const int *count);
void vvcopysign(double *output, const double *magnitude, const double *sign, const int *count);
void vvcopysignf(float *output, const float *magnitude, const float *sign, const int *count);
void vvcos(double *output, const double *input, const int *count);
void vvcosf(float *output, const float *input, const int *count);
void vvcosh(double *output, const double *input, const int *count);
void vvcoshf(float *output, const float *input, const int *count);
void vvcospi(double *output, const double *input, const int *count);
void vvcospif(float *output, const float *input, const int *count);
void vvexp(double *output, const double *input, const int *count);
void vvexp2(double *output, const double *input, const int *count);
void vvexp2f(float *output, const float *input, const int *count);
void vvexpf(float* z, const float* x, const int* n);
void vvexpm1(double *output, const double *input, const int *count);
void vvexpm1f(float *output, const float *input, const int *count);
void vvfloor(double *output, const double *input, const int *count);
void vvfloorf(float *output, const float *input, const int *count);
void vvfmod(double *output, const double *numerator, const double *denominator, const int *count);
void vvfmodf(float *output, const float *numerator, const float *denominator, const int *count);
void vvint(double *output, const double *input, const int *count);
void vvintf(float *output, const float *input, const int *count);
void vvlog10(double *output, const double *input, const int *count);
void vvlog10f(float* z, const float* x, const int* n);
void vvlog2(double *output, const double *input, const int *count);
void vvlog2f(float* z, const float* x, const int* n);
void vvlogb(double *output, const double *input, const int *count);
void vvlogbf(float *output, const float *input, const int *count);
void vvnint(double *output, const double *input, const int *count);
void vvnintf(float *output, const float *input, const int *count);
void vvpow(double *output, const double *exponent, const double *base, const int *count);
void vvpowf(float *output, const float *exponent, const float *base, const int *count);
void vvrec(double *output, const double *input, const int *count);
void vvrecf(float *output, const float *input, const int *count);
void vvremainder(double *output, const double *numerator, const double *denominator, const int *count);
void vvremainderf(float *output, const float *numerator, const float *denominator, const int *count);
void vvrsqrt(double *output, const double *input, const int *count);
void vvrsqrtf(float *output, const float *input, const int *count);
void vvsin(double *output, const double *input, const int *count);
void vvsincos(double *sines, double *cosines, const double *input, const int *count);
void vvsincosf(float *sines, float *cosines, const float *input, const int *count);
void vvsinf(float *output, const float *input, const int *count);
void vvsinh(double *output, const double *input, const int *count);
void vvsinhf(float *output, const float *input, const int *count);
void vvsinpi(double *output, const double *input, const int *count);
void vvsinpif(float *output, const float *input, const int *count);
void vvsqrt(double *output, const double *input, const int *count);
void vvsqrtf(float *output, const float *input, const int *count);
void vvtan(double *output, const double *input, const int *count);
void vvtanf(float *output, const float *input, const int *count);
void vvtanh(double *output, const double *input, const int *count);
void vvtanhf(float* z, const float* x, const int* n);
void vvtanpi(double *output, const double *input, const int *count);
void vvtanpif(float *output, const float *input, const int *count);

#ifdef __cplusplus
}
#endif

#endif
