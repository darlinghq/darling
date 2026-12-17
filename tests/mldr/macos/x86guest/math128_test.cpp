// SPDX-License-Identifier: GPL-3.0-only
// Differential test comparing FreeBSD 14.2.0 msun ld128 against cephes_128bit and high-precision reference.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <vector>

#include "msun_f128.hpp"

namespace FEXCore::cephes_128bit {
    float128_t atan2l(float128_t y, float128_t x);
    float128_t cosl(float128_t x);
    float128_t exp2l(float128_t x);
    float128_t log2l(float128_t x);
    float128_t sinl(float128_t x);
    float128_t tanl(float128_t x);
}

static bool is_nan128(float128_t a) {
    uint64_t exp = (a.v[1] >> 48) & 0x7fffU;
    uint64_t hi = a.v[1] & ((1ULL << 48) - 1);
    return exp == 0x7fffU && (hi != 0 || a.v[0] != 0);
}

static bool is_inf128(float128_t a) {
    uint64_t exp = (a.v[1] >> 48) & 0x7fffU;
    uint64_t hi = a.v[1] & ((1ULL << 48) - 1);
    return exp == 0x7fffU && hi == 0 && a.v[0] == 0;
}

static bool sign128(float128_t a) { return (a.v[1] >> 63) != 0; }

static __uint128_t f128_to_ord(float128_t a) {
    __uint128_t u = (static_cast<__uint128_t>(a.v[1]) << 64) | a.v[0];
    return (a.v[1] >> 63) ? ((~u) + 1) : (u | (static_cast<__uint128_t>(1) << 127));
}

static __uint128_t f128_ulp_diff(float128_t a, float128_t b) {
    __uint128_t oa = f128_to_ord(a), ob = f128_to_ord(b);
    return oa > ob ? (oa - ob) : (ob - oa);
}

static uint64_t x80_ulp_diff(extFloat80_t a, extFloat80_t b) {
    if (a.signExp == b.signExp) {
        return a.signif > b.signif ? (a.signif - b.signif) : (b.signif - a.signif);
    }
    // Zero with matching zero magnitude (ignore sign unless checked explicitly)
    if ((a.signExp & 0x7fff) == 0 && a.signif == 0 && (b.signExp & 0x7fff) == 0 && b.signif == 0) {
        return 0;
    }
    return 9999;
}

struct Vec1 {
    const char *name;
    float128_t x;
    float128_t ref;
    bool check_cephes_eq;
};

static softfloat_state mk_sf_state() {
    return softfloat_state{softfloat_round_near_even, 0, softfloat_tininess_afterRounding, 80};
}

static int check_unary(const char *fn, float128_t (*msun_fn)(float128_t), float128_t (*ceph_fn)(float128_t),
                       const std::vector<Vec1> &cases, int *total_checked, uint64_t *max_x80_ulp) {
    int fails = 0;
    softfloat_state st = mk_sf_state();
    for (const auto &tc : cases) {
        (*total_checked)++;
        float128_t rm = msun_fn(tc.x);
        float128_t rc = ceph_fn(tc.x);
        if (is_nan128(tc.ref)) {
            if (!is_nan128(rm)) {
                fprintf(stderr, "FAIL %s(%s): expected NaN, got %016llx %016llx\n",
                        fn, tc.name, (unsigned long long)rm.v[1], (unsigned long long)rm.v[0]);
                fails++;
            }
            continue;
        }
        if (is_inf128(tc.ref)) {
            if (!is_inf128(rm) || sign128(rm) != sign128(tc.ref)) {
                fprintf(stderr, "FAIL %s(%s): expected %sInf, got %016llx %016llx\n", fn, tc.name,
                        sign128(tc.ref) ? "-" : "+", (unsigned long long)rm.v[1], (unsigned long long)rm.v[0]);
                fails++;
            }
            continue;
        }
        extFloat80_t xm = f128_to_extF80(&st, rm);
        extFloat80_t xr = f128_to_extF80(&st, tc.ref);
        extFloat80_t xc = f128_to_extF80(&st, rc);
        uint64_t u80_ref = x80_ulp_diff(xm, xr);
        if (u80_ref > 1) {
            fprintf(stderr, "FAIL %s(%s): x80_ref ulp=%llu msun=%.17g ref=%.17g\n",
                    fn, tc.name, (unsigned long long)u80_ref,
                    static_cast<double>(msun_rt::F128(rm)), static_cast<double>(msun_rt::F128(tc.ref)));
            fails++;
            continue;
        }
        if (tc.check_cephes_eq) {
            uint64_t u80_c = x80_ulp_diff(xm, xc);
            if (u80_c > *max_x80_ulp) *max_x80_ulp = u80_c;
            if (u80_c > 1) {
                fprintf(stderr, "FAIL %s(%s): msun vs cephes x80 ulp=%llu msun=%.17g ceph=%.17g\n",
                        fn, tc.name, (unsigned long long)u80_c,
                        static_cast<double>(msun_rt::F128(rm)), static_cast<double>(msun_rt::F128(rc)));
                fails++;
                continue;
            }
        }
        __uint128_t u128_ref = f128_ulp_diff(rm, tc.ref);
        if (u128_ref > 8 && !(tc.ref.v[0] == 0 && (tc.ref.v[1] & ~(1ULL << 63)) == 0 &&
                              rm.v[0] == 0 && (rm.v[1] & ~(1ULL << 63)) == 0)) {
            fprintf(stderr, "FAIL %s(%s): f128 ulp_ref=%llu msun=(%016llx %016llx) ref=(%016llx %016llx)\n",
                    fn, tc.name, (unsigned long long)u128_ref,
                    (unsigned long long)rm.v[1], (unsigned long long)rm.v[0],
                    (unsigned long long)tc.ref.v[1], (unsigned long long)tc.ref.v[0]);
            fails++;
        }
    }
    return fails;
}

static int check_atan2(const std::vector<std::tuple<const char *, float128_t, float128_t, float128_t, bool>> &cases,
                       int *total_checked, uint64_t *max_x80_ulp) {
    int fails = 0;
    softfloat_state st = mk_sf_state();
    for (const auto &tc : cases) {
        (*total_checked)++;
        const char *name = std::get<0>(tc);
        float128_t y = std::get<1>(tc), x = std::get<2>(tc), ref = std::get<3>(tc);
        bool chk_c = std::get<4>(tc);
        float128_t rm = FEXCore::msun_128bit::atan2l(y, x);
        float128_t rc = FEXCore::cephes_128bit::atan2l(y, x);
        if (is_nan128(ref)) {
            if (!is_nan128(rm)) { fprintf(stderr, "FAIL atan2l(%s): expected NaN\n", name); fails++; }
            continue;
        }
        extFloat80_t xm = f128_to_extF80(&st, rm);
        extFloat80_t xr = f128_to_extF80(&st, ref);
        extFloat80_t xc = f128_to_extF80(&st, rc);
        uint64_t u80_ref = x80_ulp_diff(xm, xr);
        if (u80_ref > 1) {
            fprintf(stderr, "FAIL atan2l(%s): x80_ref ulp=%llu msun=%.17g ref=%.17g\n",
                    name, (unsigned long long)u80_ref,
                    static_cast<double>(msun_rt::F128(rm)), static_cast<double>(msun_rt::F128(ref)));
            fails++;
            continue;
        }
        if (chk_c) {
            uint64_t u80_c = x80_ulp_diff(xm, xc);
            if (u80_c > *max_x80_ulp) *max_x80_ulp = u80_c;
            if (u80_c > 1) {
                fprintf(stderr, "FAIL atan2l(%s): msun vs cephes x80 ulp=%llu msun=%.17g ceph=%.17g\n",
                        name, (unsigned long long)u80_c,
                        static_cast<double>(msun_rt::F128(rm)), static_cast<double>(msun_rt::F128(rc)));
                fails++;
                continue;
            }
        }
    }
    return fails;
}

#include "math128_vectors.inc"

int main() {
    int total = 0, fails = 0;
    uint64_t max_ulp = 0;
    fails += check_unary("sinl", FEXCore::msun_128bit::sinl, FEXCore::cephes_128bit::sinl, kSinVecs, &total, &max_ulp);
    fails += check_unary("cosl", FEXCore::msun_128bit::cosl, FEXCore::cephes_128bit::cosl, kCosVecs, &total, &max_ulp);
    fails += check_unary("tanl", FEXCore::msun_128bit::tanl, FEXCore::cephes_128bit::tanl, kTanVecs, &total, &max_ulp);
    fails += check_unary("exp2l", FEXCore::msun_128bit::exp2l, FEXCore::cephes_128bit::exp2l, kExp2Vecs, &total, &max_ulp);
    fails += check_unary("log2l", FEXCore::msun_128bit::log2l, FEXCore::cephes_128bit::log2l, kLog2Vecs, &total, &max_ulp);
    fails += check_atan2(kAtan2Vecs, &total, &max_ulp);
    if (fails) {
        fprintf(stderr, "math128_test: %d/%d FAILED\n", fails, total);
        return 1;
    }
    printf("math128_test: ALL %d vectors PASSED (max msun-vs-cephes x80 ULP = %llu)\n",
           total, (unsigned long long)max_ulp);
    return 0;
}
