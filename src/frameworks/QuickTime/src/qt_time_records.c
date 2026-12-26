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

#include <QuickTime/QuickTime.h>

#if !__LP64__
#include "qt_time_math.h"
#include "qt29_policy.h"

/* Duration-only subset of the Movie Toolbox time arithmetic.
 * TimeRecord has a signed 64-bit value stored in the public wide layout.
 * AddTime/SubtractTime only combine durations; ConvertTimeScale also takes a
 * time relative to a time base.
 *
 * See Apple's public Movie Time and Space documentation:
 * https://developer.apple.com/library/archive/documentation/QuickTime/RM/MovieInternals/MTTimeSpace/B-Chapter/2MovieTimeandSpace.html
 *
 * ConvertTimeScale uses a black-box compatibility policy, including
 * observed overflow artifacts. Invalid inputs and base-relative values
 * remain unsupported. AddTime/SubtractTime deliberately retain the
 * upstream wide-intermediate arithmetic in this conversion-only change.
 */

static int64_t record_value(const TimeRecord *record)
{
    return (int64_t)record->value.hi * INT64_C(4294967296)
           + (int64_t)record->value.lo;
}

static void record_store(TimeRecord *record, int64_t value)
{
    uint64_t bits = (uint64_t)value;
    uint32_t high = (uint32_t)(bits >> 32);

    record->value.hi = high <= INT32_MAX
        ? (int32_t)high
        : (int32_t)((int64_t)high - INT64_C(4294967296));
    record->value.lo = (uint32_t)bits;
}

/* A time relative to a time base is converted like a duration: only its
 * scale changes, and it stays relative to the same time base. */
void ConvertTimeScale(TimeRecord *record, TimeScale scale)
{
    int64_t value;

    if (!record)
        return;

    if (!qt29_convert(record_value(record), record->scale, scale, &value))
        return;

    record_store(record, value);
    record->scale = scale;
}

static void combine(TimeRecord *dst, const TimeRecord *src, int subtract)
{
    int64_t value;

    if (!dst || !src || dst->base || src->base)
        return;

    if (qt_time_calculate(record_value(dst), dst->scale,
                          record_value(src), src->scale,
                          subtract, &value) == 0)
        record_store(dst, value);
}

void AddTime(TimeRecord *dst, const TimeRecord *src)
{
    combine(dst, src, 0);
}

void SubtractTime(TimeRecord *dst, const TimeRecord *src)
{
    combine(dst, src, 1);
}
#endif
