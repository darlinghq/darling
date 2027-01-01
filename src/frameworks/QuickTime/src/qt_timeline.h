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

#ifndef QT_TIMELINE_H
#define QT_TIMELINE_H

#include <stdint.h>

/* Movie time state, in movie time units: a time scale, a duration, the
 * active segment [begin, end] and the current position. Private to
 * QuickTime.framework. Every function returns 0 on success and -1 on
 * invalid input, and leaves the timeline unchanged on failure. */
struct qt_timeline {
    int32_t scale;
    int32_t duration;
    int32_t begin;
    int32_t end;
    int32_t position;
    /* Playback. Rates are Fixed (16.16): 0x00010000 is normal speed. The
     * clock reading is nanoseconds from any monotonic source; the fraction is
     * the part of a time unit not yet added to the position. */
    int32_t rate;
    int32_t preferred_rate;
    uint64_t clock;
    double fraction;
    /* How many times the position was set (qt_timeline_seek), and where it
     * was set last: what a time base tells a jump from playback by. */
    uint32_t jumps;
    int32_t jump_position;
};

__attribute__((visibility("hidden")))
int qt_timeline_init(struct qt_timeline *t, int32_t scale, int32_t duration);

/* Convert every time to a new scale, rounding down. Fails when the duration
 * does not fit a TimeValue or when a nonempty duration or active segment
 * would collapse to zero. */
__attribute__((visibility("hidden")))
int qt_timeline_rescale(struct qt_timeline *t, int32_t scale);

/* Bring the position up to date for the clock reading, advancing it by the
 * elapsed time times the rate and clamping it to the active segment. */
__attribute__((visibility("hidden")))
void qt_timeline_advance(struct qt_timeline *t, uint64_t now);

/* Change the rate; the position is advanced to the clock reading first. */
__attribute__((visibility("hidden")))
void qt_timeline_set_rate(struct qt_timeline *t, int32_t rate, uint64_t now);

/* Move the position, clamped to the active segment. */
__attribute__((visibility("hidden")))
void qt_timeline_seek(struct qt_timeline *t, int32_t position, uint64_t now);

/* True when the position is at the end of the active segment and the rate is
 * not negative, or at its beginning and the rate is negative. */
__attribute__((visibility("hidden")))
int qt_timeline_done(const struct qt_timeline *t);

#endif
