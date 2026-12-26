// SPDX-License-Identifier: BSD-2-Clause
// Binary128 arithmetic/layout shim adapting FreeBSD 14.2.0 msun ld128 to FEX SoftFloat-3e float128_t on arm64 macOS.
#pragma once

#include <math.h>
#include <stdint.h>
#include <type_traits>

extern "C" {
#include "SoftFloat-3e/platform.h"
#include "SoftFloat-3e/softfloat.h"
}

#define MSUN_LDBL_MANT_DIG 113
#define MSUN_LDBL_MAX_EXP 16384
#define MSUN_LDBL_MIN_EXP (-16381)
#define MSUN_LDBL_MANH_SIZE 48
#define MSUN_LDBL_NBIT 0

namespace msun_rt {

inline thread_local softfloat_state sf_state{softfloat_round_near_even, 0, softfloat_tininess_afterRounding, 80};

inline float128_t from_f64(double d) {
    union { double f; uint64_t u; } p{d};
    uint64_t sign = (p.u >> 63) << 63;
    uint32_t exp = static_cast<uint32_t>((p.u >> 52) & 0x7ffU);
    uint64_t frac = p.u & ((1ULL << 52) - 1);
    if (exp == 0) {
        if (frac == 0) return float128_t{0ULL, sign};
        int lz = __builtin_clzll(frac) - 11; // 1..52
        frac <<= lz;
        uint64_t mant = frac & ((1ULL << 52) - 1);
        uint64_t e128 = static_cast<uint64_t>(16383 - 1022 - lz);
        return float128_t{mant << 60, sign | (e128 << 48) | (mant >> 4)};
    }
    if (exp == 0x7ffU) {
        if (frac == 0) return float128_t{0ULL, sign | (0x7fffULL << 48)};
        return float128_t{frac << 60, sign | (0x7fffULL << 48) | (1ULL << 47) | (frac >> 4)};
    }
    uint64_t e128 = static_cast<uint64_t>(exp) + (16383ULL - 1023ULL);
    return float128_t{frac << 60, sign | (e128 << 48) | (frac >> 4)};
}

inline float128_t from_i64(int64_t v) {
    if (v == 0) return float128_t{0ULL, 0ULL};
    uint64_t sign = v < 0 ? (1ULL << 63) : 0ULL;
    uint64_t mag = v < 0 ? (~static_cast<uint64_t>(v) + 1ULL) : static_cast<uint64_t>(v);
    int lz = __builtin_clzll(mag);
    uint64_t mant = (mag << lz) << 1; // drop implicit leading 1
    uint64_t e128 = static_cast<uint64_t>(16383 + 63 - lz);
    return float128_t{mant << 48, sign | (e128 << 48) | (mant >> 16)};
}

inline float128_t from_u64(uint64_t mag) {
    if (mag == 0) return float128_t{0ULL, 0ULL};
    int lz = __builtin_clzll(mag);
    uint64_t mant = (mag << lz) << 1;
    uint64_t e128 = static_cast<uint64_t>(16383 + 63 - lz);
    return float128_t{mant << 48, (e128 << 48) | (mant >> 16)};
}

struct F128 {
    float128_t w;

    F128() = default;
    static constexpr F128 raw(uint64_t hi, uint64_t lo) {
        F128 r{};
        r.w.v[0] = lo;
        r.w.v[1] = hi;
        return r;
    }
    F128(float128_t x) : w(x) {}
    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    F128(T x) {
        if constexpr (std::is_same_v<T, bool>) {
            w = from_i64(x ? 1 : 0);
        } else if constexpr (std::is_floating_point_v<T>) {
            w = from_f64(static_cast<double>(x));
        } else if constexpr (std::is_signed_v<T>) {
            w = from_i64(static_cast<int64_t>(x));
        } else {
            w = from_u64(static_cast<uint64_t>(x));
        }
    }

    explicit operator double() const { union { float64_t f; double d; } u{f128_to_f64(&sf_state, w)}; return u.d; }
    explicit operator float() const { union { float32_t f; float s; } u{f128_to_f32(&sf_state, w)}; return u.s; }
    explicit operator int64_t() const { return static_cast<int64_t>(f128_to_i64(&sf_state, w, softfloat_round_minMag, false)); }
    explicit operator int32_t() const { return static_cast<int32_t>(f128_to_i32(&sf_state, w, softfloat_round_minMag, false)); }

    F128 operator+() const { return *this; }
    F128 operator-() const { return F128(f128_complement_sign(w)); }
    F128& operator+=(const F128& r) { w = f128_add(&sf_state, w, r.w); return *this; }
    F128& operator-=(const F128& r) { w = f128_sub(&sf_state, w, r.w); return *this; }
    F128& operator*=(const F128& r) { w = f128_mul(&sf_state, w, r.w); return *this; }
    F128& operator/=(const F128& r) { w = f128_div(&sf_state, w, r.w); return *this; }
};

inline F128 operator+(const F128& a, const F128& b) { return F128(f128_add(&sf_state, a.w, b.w)); }
inline F128 operator-(const F128& a, const F128& b) { return F128(f128_sub(&sf_state, a.w, b.w)); }
inline F128 operator*(const F128& a, const F128& b) { return F128(f128_mul(&sf_state, a.w, b.w)); }
inline F128 operator/(const F128& a, const F128& b) { return F128(f128_div(&sf_state, a.w, b.w)); }
inline bool operator==(const F128& a, const F128& b) { return f128_eq(&sf_state, a.w, b.w); }
inline bool operator!=(const F128& a, const F128& b) { return !f128_eq(&sf_state, a.w, b.w); }
inline bool operator<(const F128& a, const F128& b) { return f128_lt(&sf_state, a.w, b.w); }
inline bool operator<=(const F128& a, const F128& b) { return f128_le(&sf_state, a.w, b.w); }
inline bool operator>(const F128& a, const F128& b) { return f128_lt(&sf_state, b.w, a.w); }
inline bool operator>=(const F128& a, const F128& b) { return f128_le(&sf_state, b.w, a.w); }

union IEEEl2bits {
    F128 e;
    struct {
        uint64_t manl;
        uint64_t manh : 48;
        uint64_t exp : 15;
        uint64_t sign : 1;
    } bits;
    struct {
        uint64_t manl;
        uint64_t manh : 48;
        int64_t expsign : 16;
    } xbits;
};
static_assert(sizeof(IEEEl2bits) == 16, "IEEEl2bits size");

static inline F128 fabsl(F128 x) {
    x.w.v[1] &= ~(1ULL << 63);
    return x;
}

static inline F128 rnintl(F128 x) {
    IEEEl2bits u;
    u.e = x;
    if (u.bits.exp >= 16383U + 112U) return x;
    constexpr F128 magic = F128::raw(0x406f800000000000ULL, 0ULL); // 0x1.8p112
    F128 mag = u.bits.sign ? -magic : magic;
    F128 r = (x + mag) - mag;
    if (r == F128::raw(0ULL, 0ULL)) {
        r.w.v[1] |= (static_cast<uint64_t>(u.bits.sign) << 63);
    }
    return r;
}

static inline int64_t i64rint(F128 x) {
    return static_cast<int64_t>(f128_to_i64(&sf_state, x.w, softfloat_round_near_even, false));
}

} // namespace msun_rt

#define __always_inline inline __attribute__((__always_inline__))
#define ENTERI()
#define ENTERIT(x)
#define RETURNI(x) return (x)
#define RETURNF(x) return (x)
#define STRICT_ASSIGN(type, lval, rval) ((lval) = (rval))
#define _2sumF(a, b) do { \
    msun_rt::F128 __w = (a) + (b); \
    (b) = ((a) - __w) + (b); \
    (a) = __w; \
} while (0)
#define _3sumF(a, b, c) do { \
    msun_rt::F128 __tmp = (c); \
    _2sumF(__tmp, (a)); \
    (b) += (a); \
    (a) = __tmp; \
} while (0)
#define nan_mix(x, y) ((x) + (y))
#define EXTRACT_LDBL128_WORDS(ix0, ix1, ix2, d) do { \
    msun_rt::IEEEl2bits ew_u; ew_u.e = (d); \
    (ix0) = ew_u.xbits.expsign; (ix1) = ew_u.bits.manh; (ix2) = ew_u.bits.manl; \
} while (0)
#define INSERT_LDBL128_WORDS(d, ix0, ix1, ix2) do { \
    msun_rt::IEEEl2bits iw_u; \
    iw_u.xbits.expsign = (ix0); iw_u.bits.manh = (ix1); iw_u.bits.manl = (ix2); \
    (d) = iw_u.e; \
} while (0)
#define SET_LDBL_EXPSIGN(d, v) do { \
    msun_rt::IEEEl2bits se_u; se_u.e = (d); se_u.xbits.expsign = (v); (d) = se_u.e; \
} while (0)
#define RETURNSPI(r) return ((r)->hi + (r)->lo)

#define MSUN_PI_4 msun_rt::F128::raw(0x3ffe921fb54442d1ULL, 0x8469898cc51701b8ULL)

namespace FEXCore::msun_128bit {
    msun_rt::F128 __kernel_sinl(msun_rt::F128 x, msun_rt::F128 y, int iy);
    msun_rt::F128 __kernel_cosl(msun_rt::F128 x, msun_rt::F128 y);
    msun_rt::F128 __kernel_tanl(msun_rt::F128 x, msun_rt::F128 y, int iy);
    int __kernel_rem_pio2(double *x, double *y, int e0, int nx, int prec);
    msun_rt::F128 atanl(msun_rt::F128 x);

    float128_t atan2l(float128_t y, float128_t x);
    float128_t cosl(float128_t x);
    float128_t exp2l(float128_t x);
    float128_t log2l(float128_t x);
    float128_t sinl(float128_t x);
    float128_t tanl(float128_t x);
}
