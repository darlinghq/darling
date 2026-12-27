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
	/* subnormals, the smallest normal and the largest finite number */
	0x1p-1074, -0x1p-1074, 0x1.8p-1050, 1e-310, 0x1p-1022, -0x1p-1022, 0x1.fffffffffffffp1023, -0x1.fffffffffffffp1023,
	/* arguments the trig reduction handles in its slow path: near 2^337, and the 2^1023 end */
	0x1p337, 0x1.8p337, -0x1p337, 0x1.0000000000001p337, 0x1p1023, 0x1p120, 0x1.921fb54442d18p0, 0x1.921fb54442d18p1,
	3.0, -3.0, 0.25, 1e308, 2.5, -2.5, 1e15, -1e15,
};
enum { NV = sizeof vals / sizeof vals[0] };

static void unary(const char *name, double (*f)(double))
{
	for (int i = 0; i < NV; i++) printf("%s %016llx = %016llx\n", name, bits(vals[i]), bits(f(vals[i])));
}
static void binary(const char *name, double (*f)(double, double))
{
	for (int i = 0; i < NV; i++)
		for (int j = 0; j < NV; j++) printf("%s %016llx %016llx = %016llx\n", name, bits(vals[i]), bits(vals[j]), bits(f(vals[i], vals[j])));
}

/* 200 reproducible pseudo-random arguments over several magnitudes, both signs */
static double rnd[200];
static void fill_random(void)
{
	static const double scale[] = { 1e-9, 1e-3, 1.0, 1e3, 1e6, 1e12 };
	u64 x = 0x9e3779b97f4a7c15ull;
	for (int i = 0; i < 200; i++) {
		x = x * 6364136223846793005ull + 1442695040888963407ull;
		double m = (double)(x >> 11) / 9007199254740992.0 - 0.5;
		rnd[i] = m * scale[(x >> 3) % 6] * 2.0;
	}
}
static void random_cases(void)
{
	for (int i = 0; i < 200; i++) {
		double x = rnd[i], y = rnd[(i * 7 + 3) % 200];
		printf("acos %016llx = %016llx\nasin %016llx = %016llx\natan %016llx = %016llx\n", bits(x), bits(acos(x)), bits(x), bits(asin(x)), bits(x), bits(atan(x)));
		printf("cos %016llx = %016llx\nsin %016llx = %016llx\ntan %016llx = %016llx\n", bits(x), bits(cos(x)), bits(x), bits(sin(x)), bits(x), bits(tan(x)));
		printf("log %016llx = %016llx\nlog10 %016llx = %016llx\n", bits(x), bits(log(x)), bits(x), bits(log10(x)));
		double e = x / 40.0;
		printf("__exp10 %016llx = %016llx\n", bits(e), bits(__exp10(e)));
		printf("atan2 %016llx %016llx = %016llx\npow %016llx %016llx = %016llx\nfmod %016llx %016llx = %016llx\n", bits(x), bits(y), bits(atan2(x, y)),
			bits(x), bits(y / 1e3), bits(pow(x, y / 1e3)), bits(x), bits(y), bits(fmod(x, y)));
		float f = (float)(x / 1e3);
		printf("expf %08x = %08x\ntanhf %08x = %08x\n", fbits(f), fbits(expf(f)), fbits(f), fbits(tanhf(f)));
	}
}

int main(void)
{
	fill_random();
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
	random_cases();
	/* every power of ten a double holds: the sh compares each result with the correctly rounded 10^n, not with the host */
	for (int n = -20; n <= 22; n++) printf("exp10_exact %d = %016llx\n", n, bits(__exp10((double)n)));
	fflush(stdout);
	_exit(0);
	return 0;
}
