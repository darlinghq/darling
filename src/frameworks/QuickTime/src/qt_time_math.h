/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef QT_TIME_MATH_H
#define QT_TIME_MATH_H
#include <stdint.h>
#include <stdbool.h>

struct qt_time_magnitude {
    uint64_t low;
    uint32_t high;
};

static inline uint64_t qt_time_abs(int64_t value)
{
    return value < 0 ? (uint64_t)(-(value + 1)) + 1 : (uint64_t)value;
}

/* Multiply a 64-bit magnitude by a positive 31-bit scale, then divide
 * the 96-bit product in 32-bit limbs. No native 128-bit type is needed.
 * The rounding policy below is a partial compatibility model.
 * It does not reproduce every recorded output or overflow artifact. */
static inline struct qt_time_magnitude qt_time_scaled(int64_t value,
                                                      uint32_t from,
                                                      uint32_t to)
{
    uint64_t mag = qt_time_abs(value);
    uint64_t p0 = (uint64_t)(uint32_t)mag * to;
    uint64_t p1 = (mag >> 32) * to + (p0 >> 32);
    uint32_t limb[3] = {(uint32_t)p0, (uint32_t)p1, (uint32_t)(p1 >> 32)};
    uint64_t rem = 0;
    for (int i = 2; i >= 0; --i) {
        uint64_t word = (rem << 32) | limb[i];
        limb[i] = (uint32_t)(word / from);
        rem = word % from;
    }
    struct qt_time_magnitude result = {
        ((uint64_t)limb[1] << 32) | limb[0], limb[2]
    };
    /* QUIRK: for observed inexact scale increases, signed
     * truncation is followed by an increment of one tick.
     * Evidence: tier-2 black-box ConvertTimeScale calls on
     * macOS 10.14.6 (18G9323), recorded vectors 14 and 1620:
     * (1, 7, 1000000) -> 142858; (-1, 3, 1000000) -> -333332.
     * This is a partial model, not a complete rounding contract.
     * Test: test_quirk_timescale_rounding in quicktime_time_records.c.
     */
    if (to > from && rem) {
        if (value < 0) {
            uint64_t old = result.low;
            --result.low;
            result.high -= old == 0;
        } else {
            uint64_t old = result.low;
            ++result.low;
            result.high += result.low < old;
        }
    }
    /* QUIRK: a negative duration whose conversion reaches zero
     * is observed to remain negative rather than become zero.
     * Evidence: tier-2 public ConvertTimeScale observation on
     * macOS 10.14.6 (18G9323), recorded vector 1611:
     * (-1, 1000000, 1) -> -1.
     * Test: test_quirk_timescale_rounding in quicktime_time_records.c.
     */
    if (value < 0 && !result.high && !result.low)
        result.low = 1;
    return result;
}

/* One signed conversion policy for TimeRecord and TimeBase. On failure,
 * including overflow, leave the caller's destination unchanged. */
static inline bool qt_time_convert(int64_t value, int32_t from, int32_t to,
                                   int64_t *out)
{
    if (!out || from <= 0 || to <= 0)
        return false;

    /* QUIRK: macOS 10.14.6 (18G9323), public ConvertTimeScale:
     * INT64_MIN converts to -1 when the positive time scale changes.
     * Same-scale conversion preserves INT64_MIN. Recorded vectors:
     * direct-fresh:4:1 (3 -> 1), direct-fresh:28:1 (1 -> 3),
     * and direct-fresh:412:1 (600 -> 600).
     * Keep this separate from the general rounding and AddTime/SubtractTime
     * arithmetic. Test: test_quirk_timescale_int64_min. */
    if (value == INT64_MIN && from != to) {
        *out = -1;
        return true;
    }

    struct qt_time_magnitude q = qt_time_scaled(value, (uint32_t)from,
                                               (uint32_t)to);
    uint64_t limit = (uint64_t)INT64_MAX + (unsigned)(value < 0);
    if (q.high || q.low > limit)
        return false;
    if (value < 0 && q.low == (UINT64_C(1) << 63))
        *out = INT64_MIN;
    else
        *out = value < 0 ? -(int64_t)q.low : (int64_t)q.low;
    return true;
}

/* Convert rhs with the shared rounding rule, then add or subtract.
 * Retain the wide intermediate until after cancellation. Invalid scales
 * and unrepresentable results leave the output unchanged. */
static inline int qt_time_calculate(int64_t lhs, int32_t lhs_scale,
                                    int64_t rhs, int32_t rhs_scale,
                                    int subtract, int64_t *out)
{
    if (!out || lhs_scale <= 0 || rhs_scale <= 0)
        return -1;

    uint64_t a = qt_time_abs(lhs);
    struct qt_time_magnitude b = qt_time_scaled(rhs, (uint32_t)rhs_scale,
                                               (uint32_t)lhs_scale);
    int a_negative = lhs < 0;
    int negative = (rhs < 0) != (subtract != 0);

    if (a_negative == negative) {
        uint64_t old = b.low;
        b.low += a;
        b.high += b.low < old;
    } else if (b.high || b.low >= a) {
        uint64_t old = b.low;
        b.low -= a;
        b.high -= old < a;
    } else {
        b.low = a - b.low;
        negative = a_negative;
    }

    uint64_t limit = (uint64_t)INT64_MAX + (unsigned)negative;
    if (b.high || b.low > limit)
        return -1;

    if (negative && b.low == (UINT64_C(1) << 63))
        *out = INT64_MIN;
    else
        *out = negative ? -(int64_t)b.low : (int64_t)b.low;
    return 0;
}
#endif
