// FP32 GEMM with simdgroup_matrix (Apple GPUs, Apple7 family and newer: M1/A14+).
//   gemm_f32_sg_nn: C[M,N] = A[M,K] @ B[K,N]
//   gemm_f32_sg_nt: C[M,N] = A[M,K] @ B[N,K]^T
// Compiled only on an Apple GPU from its own library (see metal_shim.m), so an
// Intel/AMD GPU never sees it. Same tile layout as gemm_q4_sg.metal: a 32 x 32
// output tile per threadgroup, K walked in steps of 32, both input tiles staged
// in threadgroup memory (zero padded at the edges, so any M/N/K works), four
// simdgroups (2 x 2) each accumulating a 16 x 16 block of 8 x 8 FP32 matrices.
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;

constant constexpr int BM = 32, BN = 32, BK = 32, LD = BK + 4;

// Accumulator tile -> C, with a threadgroup bounce for partial edge tiles.
static inline void storeTile(simdgroup_float8x8 acc[2][2], device float* c,
                             threadgroup float* scratch, int M, int N, int m0, int n0,
                             int sm, int sn, uint lid) {
    if (m0 + BM <= M && n0 + BN <= N) {
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                simdgroup_store(acc[i][j], c + (m0 + sm * 16 + i * 8) * N + n0 + sn * 16 + j * 8, ulong(N));
        return;
    }
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            simdgroup_store(acc[i][j], scratch + (sm * 16 + i * 8) * LD + sn * 16 + j * 8, LD);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int idx = int(lid); idx < BM * BN; idx += 128) {
        const int r = idx / BN, col = idx % BN;
        if (m0 + r < M && n0 + col < N) c[(m0 + r) * N + n0 + col] = scratch[r * LD + col];
    }
}

kernel void gemm_f32_sg_nn(
    device const float* a [[buffer(0)]],
    device const float* b [[buffer(1)]],
    device float* c [[buffer(2)]],
    constant int& M [[buffer(3)]], constant int& K [[buffer(4)]], constant int& N [[buffer(5)]],
    uint2 tg [[threadgroup_position_in_grid]],
    uint lid [[thread_index_in_threadgroup]],
    uint sgid [[simdgroup_index_in_threadgroup]]) {
    threadgroup float As[BM * LD];   // As[m][k]
    threadgroup float Bs[BK * LD];   // Bs[k][n]
    const int m0 = int(tg.y) * BM, n0 = int(tg.x) * BN;
    const int sm = int(sgid) / 2, sn = int(sgid) % 2;
    // This thread fills row `lr` of both tiles, 8 consecutive columns from `lc`.
    const int lr = int(lid) / 4, lc = (int(lid) % 4) * 8;

    simdgroup_float8x8 acc[2][2];
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            acc[i][j] = make_filled_simdgroup_matrix<float, 8, 8>(0.0f);

    for (int k0 = 0; k0 < K; k0 += BK) {
        const int gm = m0 + lr, gkA = k0 + lc;
        for (int t = 0; t < 8; ++t)
            As[lr * LD + lc + t] = (gm < M && gkA + t < K) ? a[gm * K + gkA + t] : 0.0f;
        const int gkB = k0 + lr, gn = n0 + lc;
        for (int t = 0; t < 8; ++t)
            Bs[lr * LD + lc + t] = (gkB < K && gn + t < N) ? b[gkB * N + gn + t] : 0.0f;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < BK / 8; ++kk) {
            simdgroup_float8x8 af[2], bf[2];
            for (int i = 0; i < 2; ++i)
                simdgroup_load(af[i], As + (sm * 16 + i * 8) * LD + kk * 8, LD);
            for (int j = 0; j < 2; ++j)
                simdgroup_load(bf[j], Bs + (kk * 8) * LD + sn * 16 + j * 8, LD);
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j)
                    simdgroup_multiply_accumulate(acc[i][j], af[i], bf[j], acc[i][j]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    storeTile(acc, c, As, M, N, m0, n0, sm, sn, lid);
}

kernel void gemm_f32_sg_nt(
    device const float* a [[buffer(0)]],
    device const float* b [[buffer(1)]],
    device float* c [[buffer(2)]],
    constant int& M [[buffer(3)]], constant int& K [[buffer(4)]], constant int& N [[buffer(5)]],
    uint2 tg [[threadgroup_position_in_grid]],
    uint lid [[thread_index_in_threadgroup]],
    uint sgid [[simdgroup_index_in_threadgroup]]) {
    threadgroup float As[BM * LD];   // As[m][k]
    threadgroup float Ws[BN * LD];   // Ws[n][k] = B row n
    const int m0 = int(tg.y) * BM, n0 = int(tg.x) * BN;
    const int sm = int(sgid) / 2, sn = int(sgid) % 2;
    const int lr = int(lid) / 4, lc = (int(lid) % 4) * 8;

    simdgroup_float8x8 acc[2][2];
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            acc[i][j] = make_filled_simdgroup_matrix<float, 8, 8>(0.0f);

    for (int k0 = 0; k0 < K; k0 += BK) {
        const int gk = k0 + lc;
        const int gm = m0 + lr;
        for (int t = 0; t < 8; ++t)
            As[lr * LD + lc + t] = (gm < M && gk + t < K) ? a[gm * K + gk + t] : 0.0f;
        const int gn = n0 + lr;
        for (int t = 0; t < 8; ++t)
            Ws[lr * LD + lc + t] = (gn < N && gk + t < K) ? b[gn * K + gk + t] : 0.0f;
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < BK / 8; ++kk) {
            simdgroup_float8x8 af[2], bf[2];
            for (int i = 0; i < 2; ++i)
                simdgroup_load(af[i], As + (sm * 16 + i * 8) * LD + kk * 8, LD);
            // B^T[k][n] = Ws[n][k]: load the B slice transposed.
            for (int j = 0; j < 2; ++j)
                simdgroup_load(bf[j], Ws + (sn * 16 + j * 8) * LD + kk * 8, LD, ulong2(0, 0), true);
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j)
                    simdgroup_multiply_accumulate(acc[i][j], af[i], bf[j], acc[i][j]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }
    storeTile(acc, c, As, M, N, m0, n0, sm, sn, lid);
}
