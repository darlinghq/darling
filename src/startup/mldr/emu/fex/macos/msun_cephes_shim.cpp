// SPDX-License-Identifier: BSD-2-Clause
// Bridges FEXCore's 128-bit transcendental entry points to FreeBSD 14.2.0 msun ld128 over SoftFloat-3e.
#include "msun_f128.hpp"

namespace FEXCore::cephes_128bit {
    float128_t atan2l(float128_t y, float128_t x) { return FEXCore::msun_128bit::atan2l(y, x); }
    float128_t cosl(float128_t x) { return FEXCore::msun_128bit::cosl(x); }
    float128_t exp2l(float128_t x) { return FEXCore::msun_128bit::exp2l(x); }
    float128_t log2l(float128_t x) { return FEXCore::msun_128bit::log2l(x); }
    float128_t sinl(float128_t x) { return FEXCore::msun_128bit::sinl(x); }
    float128_t tanl(float128_t x) { return FEXCore::msun_128bit::tanl(x); }
}
