/* SPDX-License-Identifier: GPL-3.0-only */
/* Probe of libsystem_libm.sh: every libm function of the private libSystem over a value table, run as a guest and as a host program
 * (-DHOST) on the live libSystem. Each line is `name args... = result bits`; the sh compares the two with the bound stated per function. */
#include <stdio.h>
#include <string.h>
#include <math.h>
extern void _exit(int);

typedef unsigned long long u64;
typedef unsigned int u32;
static u64 bits(double d) { u64 u; memcpy(&u, &d, 8); return u; }
static u32 fbits(float f) { u32 u; memcpy(&u, &f, 4); return u; }

static const double vals[] = {
	0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, -2.0, 10.0, 100.0, 0.1, -0.7, 3.14159265358979, 1e-10, 12345.678, 1e10, -1e10, 1e22, 1e300, 1e-300,
	0.9999999, 1.0000001, 308.0, -308.0, 709.0, 745.0, 1.0 / 0.0, -1.0 / 0.0, 0.0 / 0.0,
};
enum { NV = sizeof vals / sizeof vals[0] };

static void unary(const char *name, double (*f)(double))
{
	for (int i = 0; i < NV; i++) printf("%s %016llx = %016llx\n", name, bits(vals[i]), bits(f(vals[i])));
}
static void binary(const char *name, double (*f)(double, double))
{
	for (int i = 0; i < NV; i++)
		for (int j = 0; j < NV; j += 3) printf("%s %016llx %016llx = %016llx\n", name, bits(vals[i]), bits(vals[j]), bits(f(vals[i], vals[j])));
}

int main(void)
{
	unary("acos", acos); unary("asin", asin); unary("atan", atan); unary("cos", cos); unary("sin", sin); unary("tan", tan);
	unary("log", log); unary("log10", log10); unary("__exp10", __exp10);
	binary("atan2", atan2); binary("pow", pow); binary("fmod", fmod);
	for (int i = 0; i < NV; i++) {
		float x = (float)vals[i];
		printf("expf %08x = %08x\n", fbits(x), fbits(expf(x)));
		printf("tanhf %08x = %08x\n", fbits(x), fbits(tanhf(x)));
		double ip = 0.0, fr = modf(vals[i], &ip);
		printf("modf %016llx = %016llx %016llx\n", bits(vals[i]), bits(fr), bits(ip));
		struct __double2 sc = __sincos_stret(vals[i]);
		printf("__sincos_stret %016llx = %016llx %016llx\n", bits(vals[i]), bits(sc.__sinval), bits(sc.__cosval));
	}
	fflush(stdout);
	_exit(0);
	return 0;
}
