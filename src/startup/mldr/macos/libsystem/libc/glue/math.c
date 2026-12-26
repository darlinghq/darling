// SPDX-License-Identifier: GPL-3.0-only
// Darwin libm entry points musl lacks. Both take the C names the Darwin ABI gives them: __exp10 is exp10, and __sincos_stret returns
// {sin, cos} in d0 and d1 (an HFA of two doubles), which the compiler does for this struct.
struct ls_sincos { double sinval, cosval; };
double exp10(double);
double sin(double);
double cos(double);

double __exp10(double x) { return exp10(x); }
struct ls_sincos __sincos_stret(double x) { return (struct ls_sincos){ sin(x), cos(x) }; }
