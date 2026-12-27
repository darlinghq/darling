// SPDX-License-Identifier: GPL-3.0-only
// Darwin libm entry points musl lacks. Both take the C names the Darwin ABI gives them: __exp10 is pow(10, x) (musl's exp10 is up to 3.6 ULP
// off the true value, pow stays near 0.5, so every 10^n that fits a double comes out exact), and __sincos_stret returns
// {sin, cos} in d0 and d1 (an HFA of two doubles), which the compiler does for this struct.
struct ls_sincos { double sinval, cosval; };
double pow(double, double);
double sin(double);
double cos(double);

double __exp10(double x) { return pow(10.0, x); }
struct ls_sincos __sincos_stret(double x) { return (struct ls_sincos){ sin(x), cos(x) }; }
