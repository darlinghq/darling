/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef QT28_CONVERT_H
#define QT28_CONVERT_H

#include "qt_time_math.h"

/*
 * Experimental duration-conversion policy.
 * QT27 black-box observations, Mojave 18G9323.
 * This is not a complete Apple arithmetic contract.
 * Do not substitute this helper into AddTime/SubtractTime.
 */
static inline bool qt28_convert(
    int64_t v, int32_t f, int32_t t, int64_t *out)
{
    const uint64_t edge = UINT64_C(1) << 63;

    if (!out || f <= 0 || t <= 0)
        return false;

    if (f == t) {
        *out = v;
        return true;
    }

    /* Observed INT64_MIN conversion quirk. */
    if (v == INT64_MIN) {
        *out = -1;
        return true;
    }

    const uint64_t m = qt_time_abs(v);
    const bool neg = v < 0;

    const uint32_t low = (uint32_t)(
        (uint64_t)(uint32_t)m * (uint32_t)t
    );

    const bool bit =
        (low & UINT32_C(0x80000000)) != 0;

    const uint64_t rem =
        ((m % (uint32_t)f) *
         (uint64_t)(uint32_t)t) % (uint32_t)f;

    const struct qt_time_magnitude q =
        qt_time_scaled(v, (uint32_t)f, (uint32_t)t);

    const bool overflow =
        q.high ||
        q.low > (uint64_t)INT64_MAX + (unsigned)neg;

    /*
     * Rounded positive crossing has precedence over
     * the alternative overflow-sentinel family.
     */
    if (!neg && t > f &&
        !q.high && q.low == edge && rem) {

        *out = INT64_MIN;

    } else if (overflow && f <= 2 && bit) {

        *out = neg
            ? -INT64_C(9223372032559808512)
            :  INT64_C(9223372032559808512);

    } else if (neg && t > f &&
               (q.high || q.low >= edge - 1)) {

        *out = -INT64_C(9223372034707292159);

    } else if (overflow) {

        *out = neg
            ? -INT64_C(9223372034707292159)
            :  INT64_C(9223372034707292161);

    } else {

        int64_t z = neg
            ? (q.low == edge
                ? INT64_MIN
                : -(int64_t)q.low)
            : (int64_t)q.low;

        /*
         * Retain the narrow QT27 odd-multiply-3 rule.
         * Do not generalize to other multipliers.
         */
        if (v > 0 && f == 1 && t == 3 &&
            (m & 1) && bit &&
            z <= INT64_MAX - 3)
            z += 3;

        *out = z;
    }

    return true;
}
#endif
