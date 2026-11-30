// Copyright (C) 2026 Cristian Magherusan-Stanciu
//
// <simd/matrix_types.h>: the matrix_identity_<type>NxN constants that an application imports from libSystem
// are identity matrices (ones on the diagonal, zeros elsewhere), and an application that multiplies by one gets
// its operand back. Values as documented for the simd framework; builds and runs on macOS too.
// Prints PASS, or one FAIL line per failed check; the exit code is the number of failures.
#include <simd/simd.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void test_is_identity_float(void)
{
	for (int c = 0; c < 2; ++c)
		for (int r = 0; r < 2; ++r)
			CHECK(matrix_identity_float2x2.columns[c][r] == (c == r ? 1.f : 0.f));
	for (int c = 0; c < 3; ++c)
		for (int r = 0; r < 3; ++r)
			CHECK(matrix_identity_float3x3.columns[c][r] == (c == r ? 1.f : 0.f));
	for (int c = 0; c < 4; ++c)
		for (int r = 0; r < 4; ++r)
			CHECK(matrix_identity_float4x4.columns[c][r] == (c == r ? 1.f : 0.f));
}

static void test_is_identity_double(void)
{
	for (int c = 0; c < 2; ++c)
		for (int r = 0; r < 2; ++r)
			CHECK(matrix_identity_double2x2.columns[c][r] == (c == r ? 1.0 : 0.0));
	for (int c = 0; c < 3; ++c)
		for (int r = 0; r < 3; ++r)
			CHECK(matrix_identity_double3x3.columns[c][r] == (c == r ? 1.0 : 0.0));
	for (int c = 0; c < 4; ++c)
		for (int r = 0; r < 4; ++r)
			CHECK(matrix_identity_double4x4.columns[c][r] == (c == r ? 1.0 : 0.0));
}

static void test_multiplying_keeps_the_operand(void)
{
	simd_float4x4 m = {{ { 1, 2, 3, 4 }, { 5, 6, 7, 8 }, { 9, 10, 11, 12 }, { 13, 14, 15, 16 } }};
	simd_float4x4 p = simd_mul(matrix_identity_float4x4, m);
	for (int c = 0; c < 4; ++c)
		for (int r = 0; r < 4; ++r)
			CHECK(p.columns[c][r] == m.columns[c][r]);
	simd_float4 v = { 1, 2, 3, 4 };
	simd_float4 w = simd_mul(matrix_identity_float4x4, v);
	CHECK(w[0] == 1 && w[1] == 2 && w[2] == 3 && w[3] == 4);
}

int main(void)
{
	test_is_identity_float();
	test_is_identity_double();
	test_multiplying_keeps_the_operand();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures;
}
