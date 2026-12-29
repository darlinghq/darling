// Copyright (C) 2026 Lubos Dolezel
//
// The _simd_round functions round each lane as round() does: to the nearest
// integer, halfway cases away from zero, in every rounding direction; zeros keep
// their sign and infinities and NaNs come back unchanged. The 8 and 16 lane float
// forms and the 4 and 8 lane double forms are checked where the CPU has AVX2 and
// AVX-512.
// Prints OK, or the failures with a non-zero exit status.
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

typedef float float4 __attribute__((ext_vector_type(4)));
typedef float float8 __attribute__((ext_vector_type(8)));
typedef float float16 __attribute__((ext_vector_type(16)));
typedef double double2 __attribute__((ext_vector_type(2)));
typedef double double4 __attribute__((ext_vector_type(4)));
typedef double double8 __attribute__((ext_vector_type(8)));

extern float4 _simd_round_f4(float4);
extern double2 _simd_round_d2(double2);

static const float in_f[] = {0.0f, -0.0f, 0.5f, -0.5f, 1.5f, -1.5f, 2.5f, -2.5f,
	0.49999997f, -0.25f, 2.6f, -2.6f, 8388609.0f, INFINITY, -INFINITY, NAN};
static const float out_f[] = {0.0f, -0.0f, 1.0f, -1.0f, 2.0f, -2.0f, 3.0f, -3.0f,
	0.0f, -0.0f, 3.0f, -3.0f, 8388609.0f, INFINITY, -INFINITY, NAN};
static const double in_d[] = {0.0, -0.0, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5,
	0.49999999999999994, -0.25, 2.6, -2.6, 4503599627370497.0, INFINITY, -INFINITY, NAN};
static const double out_d[] = {0.0, -0.0, 1.0, -1.0, 2.0, -2.0, 3.0, -3.0,
	0.0, -0.0, 3.0, -3.0, 4503599627370497.0, INFINITY, -INFINITY, NAN};

static int failures;

static void check(const char* name, int i, double got, double expected)
{
	if (isnan(expected) ? isnan(got) : got == expected && !signbit(got) == !signbit(expected))
		return;
	failures++;
	printf("FAIL: %s, value %d: %g, expected %g\n", name, i, got, expected);
}

#define CHECK(function, type, lanes, in, out) \
	for (int i = 0; i + lanes <= 16; i += lanes) { \
		type x, r; \
		memcpy(&x, in + i, sizeof x); \
		r = function(x); \
		for (int j = 0; j < lanes; j++) \
			check(#function, i + j, r[j], out[i + j]); \
	}

#if defined(__x86_64__) || defined(__i386__)
extern __attribute__((target("avx2"))) float8 _simd_round_f8(float8);
extern __attribute__((target("avx2"))) double4 _simd_round_d4(double4);
extern __attribute__((target("avx512f"))) float16 _simd_round_f16(float16);
extern __attribute__((target("avx512f"))) double8 _simd_round_d8(double8);

__attribute__((target("avx2"), noinline)) static void run_256(void)
{
	CHECK(_simd_round_f8, float8, 8, in_f, out_f)
	CHECK(_simd_round_d4, double4, 4, in_d, out_d)
}

__attribute__((target("avx512f"), noinline)) static void run_512(void)
{
	CHECK(_simd_round_f16, float16, 16, in_f, out_f)
	CHECK(_simd_round_d8, double8, 8, in_d, out_d)
}

// The CPU has the feature, and the kernel saves the registers it needs.
static int has_vector_registers(unsigned feature, unsigned state)
{
	unsigned a, b, c, d, low, high;
	if (!__get_cpuid(1, &a, &b, &c, &d) || !(c & bit_OSXSAVE))
		return 0;
	__asm__("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
	if ((low & state) != state)
		return 0;
	return __get_cpuid_count(7, 0, &a, &b, &c, &d) && (b & feature);
}
#endif

static void run(void)
{
	CHECK(_simd_round_f4, float4, 4, in_f, out_f)
	CHECK(_simd_round_d2, double2, 2, in_d, out_d)
#if defined(__x86_64__) || defined(__i386__)
	if (has_vector_registers(bit_AVX2, 0x6))
		run_256();
	if (has_vector_registers(bit_AVX512F, 0xe6))
		run_512();
#endif
}

int main(void)
{
	static const int modes[] = { FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO };
	for (unsigned i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
		fesetround(modes[i]);
		run();
	}
	fesetround(FE_TONEAREST);
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
