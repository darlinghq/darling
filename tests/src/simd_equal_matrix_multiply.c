// Copyright (C) 2026 Lubos Dolezel
//
// simd_equal on vectors, the older vector_ and matrix_ spellings (matrix_multiply, matrix_transpose, matrix_invert,
// vector_normalize and friends), and the C math constants that <simd/simd.h> makes available.
// Public API only; the same source builds and passes against the macOS SDK.
#include <simd/simd.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int near4(simd_float4 a, simd_float4 b) {
    for (int i = 0; i < 4; i++) if (fabsf(a[i] - b[i]) > 1e-4f) return 0;
    return 1;
}

int main(void) {
    // <simd/simd.h> includes <math.h> (through simd/math.h), so M_PI needs no other header.
    CHECK(M_PI > 3.14159 && M_PI < 3.1416);

    // simd_equal: true when every lane is equal.
    simd_float3 a = {1, 2, 3}, b = {1, 2, 3}, c = {1, 2, 4};
    CHECK(simd_equal(a, b));
    CHECK(!simd_equal(a, c));
    simd_float4 n = {1, 2, 3, __builtin_nanf("")};
    CHECK(!simd_equal(n, n));
    simd_int4 i1 = {1, 2, 3, 4}, i2 = {1, 2, 3, 4}, i3 = {1, 2, 3, 5};
    CHECK(simd_equal(i1, i2));
    CHECK(!simd_equal(i1, i3));
    simd_double2 d1 = {1.5, 2.5}, d2 = {1.5, 2.5}, d3 = {1.5, 2.0};
    CHECK(simd_equal(d1, d2));
    CHECK(!simd_equal(d1, d3));

    // matrix_multiply: the product of two matrices, and of a matrix and a vector.
    simd_float4x4 id = matrix_identity_float4x4;
    simd_float4x4 t = id;
    t.columns[3] = (simd_float4){5, 6, 7, 1};
    simd_float4x4 p = matrix_multiply(t, id);
    CHECK(simd_equal(p.columns[3], t.columns[3]));
    simd_float4x4 q = matrix_multiply(t, t);
    CHECK(simd_equal(q.columns[3], (simd_float4){10, 12, 14, 1}));
    simd_float4 v = matrix_multiply(t, (simd_float4){1, 1, 1, 1});
    CHECK(simd_equal(v, (simd_float4){6, 7, 8, 1}));
    simd_float3x3 m3 = matrix_identity_float3x3;
    m3.columns[0] = (simd_float3){2, 0, 0};
    simd_float3 w = matrix_multiply(m3, (simd_float3){1, 2, 3});
    CHECK(simd_equal(w, (simd_float3){2, 2, 3}));
    simd_double4x4 dm = matrix_identity_double4x4;
    simd_double4x4 dp = matrix_multiply(dm, dm);
    CHECK(simd_equal(dp.columns[1], dm.columns[1]));

    // vector_ spellings
    simd_float3 n3 = vector_normalize((simd_float3){3, 0, 4});
    CHECK(simd_equal(n3, (simd_float3){0.6f, 0, 0.8f}));
    CHECK(vector_length((simd_float3){3, 0, 4}) == 5.0f);
    CHECK(vector_dot((simd_float3){1, 2, 3}, (simd_float3){4, 5, 6}) == 32.0f);
    CHECK(vector_distance((simd_float2){0, 0}, (simd_float2){3, 4}) == 5.0f);
    CHECK(simd_equal(vector_cross((simd_float3){1, 0, 0}, (simd_float3){0, 1, 0}), (simd_float3){0, 0, 1}));

    // matrix_transpose and matrix_invert
    simd_float4x4 tr = matrix_transpose(t);
    CHECK(simd_equal(tr.columns[0], (simd_float4){1, 0, 0, 5}));
    simd_float4x4 inv = matrix_invert(t);
    CHECK(near4(inv.columns[3], (simd_float4){-5, -6, -7, 1}));
    simd_float4x4 back = matrix_multiply(t, inv);
    CHECK(near4(back.columns[3], (simd_float4){0, 0, 0, 1}));
    simd_float3x3 s3 = matrix_identity_float3x3;
    s3.columns[1] = (simd_float3){0, 2, 0};
    simd_float3x3 is3 = matrix_invert(s3);
    CHECK(simd_equal(is3.columns[1], (simd_float3){0, 0.5f, 0}));

    if (failures == 0) printf("PASS\n");
    return failures ? 1 : 0;
}
