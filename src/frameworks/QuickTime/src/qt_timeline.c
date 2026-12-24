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

#include "qt_timeline.h"

static int valid(const struct qt_timeline *t)
{
    return t->scale > 0 && t->duration >= 0 && t->begin >= 0 &&
           t->begin <= t->end && t->end <= t->duration &&
           t->position >= t->begin && t->position <= t->end;
}

int qt_timeline_init(struct qt_timeline *t, int32_t scale, int32_t duration)
{
    if (scale <= 0 || duration < 0)
        return -1;
    t->scale = scale;
    t->duration = duration;
    t->begin = 0;
    t->end = duration;
    t->position = 0;
    t->rate = 0;
    t->preferred_rate = 0x00010000;
    t->clock = 0;
    t->fraction = 0;
    t->jumps = 0;
    t->jump_position = 0;
    return 0;
}

/* value * to / from, rounded down; value >= 0 and from, to > 0 so the
 * product fits in 62 bits. */
static uint64_t convert(int32_t value, int32_t from, int32_t to)
{
    return (uint64_t)value * (uint64_t)to / (uint64_t)from;
}

int qt_timeline_rescale(struct qt_timeline *t, int32_t scale)
{
    uint64_t duration, begin, end, position, jump;

    if (scale <= 0 || !valid(t))
        return -1;
    if (scale == t->scale)
        return 0;

    duration = convert(t->duration, t->scale, scale);
    begin = convert(t->begin, t->scale, scale);
    end = convert(t->end, t->scale, scale);
    position = convert(t->position, t->scale, scale);
    jump = convert(t->jump_position, t->scale, scale);

    /* Rounding down keeps begin <= position <= end <= duration. */
    if (duration > INT32_MAX ||
        (t->duration > 0 && duration == 0) ||
        (t->end > t->begin && begin == end))
        return -1;

    t->scale = scale;
    t->duration = (int32_t)duration;
    t->begin = (int32_t)begin;
    t->end = (int32_t)end;
    t->position = (int32_t)position;
    t->jump_position = (int32_t)jump;
    return 0;
}

void qt_timeline_advance(struct qt_timeline *t, uint64_t now)
{
    uint64_t elapsed = now > t->clock ? now - t->clock : 0;
    t->clock = now;
    if (t->rate == 0 || elapsed == 0)
        return;

    /* A double keeps the sub-unit fraction; one position change never needs
     * more than 53 bits of precision. */
    double units = (double)elapsed * 1e-9 * ((double)t->rate / 65536.0) *
                   (double)t->scale + t->fraction;
    double target = (double)t->position + units;
    if (target >= (double)t->end) {
        t->position = t->end;
        t->fraction = 0;
    } else if (target <= (double)t->begin) {
        t->position = t->begin;
        t->fraction = 0;
    } else {
        double whole = (double)(int64_t)target;
        if (target < 0)
            whole -= 1;
        t->position = (int32_t)whole;
        t->fraction = target - whole;
    }
}

void qt_timeline_set_rate(struct qt_timeline *t, int32_t rate, uint64_t now)
{
    qt_timeline_advance(t, now);
    t->rate = rate;
}

void qt_timeline_seek(struct qt_timeline *t, int32_t position, uint64_t now)
{
    t->clock = now;
    t->fraction = 0;
    t->position = position < t->begin ? t->begin
                : position > t->end ? t->end : position;
    t->jumps++;
    t->jump_position = t->position;
}

int qt_timeline_done(const struct qt_timeline *t)
{
    return t->rate < 0 ? t->position <= t->begin : t->position >= t->end;
}
