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

#ifndef QT_EDITS_H
#define QT_EDITS_H

#include <stddef.h>
#include <stdint.h>

#include "qt_mov_probe.h"

/* Track edit lists, private to QuickTime.framework.
 *
 * A track is a sequence of segments. Each segment lasts a number of track
 * time units (the movie time scale) and either plays media from a media time
 * at a rate, or is empty (media time -1). Media data is never copied: two
 * segments may refer to the same media times.
 *
 * Only segments at normal rate (16.16 value 0x10000) can be created, edited
 * or mapped. Track time t in a segment that starts at s and plays media from
 * m maps to m + floor((t - s) * media scale / movie scale). A media segment
 * that is cut keeps this mapping. A fractional media origin after a cut
 * cannot be represented by elst and is refused. Adjacent empty segments
 * are merged.
 *
 * Every function returns QT_EDITS_OK on success and leaves the list
 * unchanged on failure. */

#define QT_EDITS_MAX 65536u        /* segments per track */
#define QT_EDITS_RATE_ONE 0x10000

struct qt_edit {
    int32_t duration;      /* track time units, > 0 */
    int32_t media_time;    /* media time units, or -1 for an empty segment */
    int32_t rate;          /* 16.16 fixed point */
    int32_t media_extent;  /* exact media duration placed by an insertion,
                              0 when only the rounded mapping is known */
};

struct qt_edit_list {
    struct qt_edit *edits;
    uint32_t count;
};

enum qt_edits_status {
    QT_EDITS_OK = 0,
    QT_EDITS_INVALID_ARGUMENT = -1,
    QT_EDITS_OUT_OF_RANGE = -2,   /* time outside the track */
    QT_EDITS_UNSUPPORTED = -3,    /* outside the supported subset or limits */
    QT_EDITS_TOO_LONG = -4,       /* duration would not fit a TimeValue */
    QT_EDITS_TOO_SHORT = -5,      /* media segment shorter than one track unit */
    QT_EDITS_NO_MEMORY = -6,
    QT_EDITS_BAD_LIST = -7        /* stored edit list is inconsistent */
};

/* Kinds of interesting times, as selected by the public search flags. */
enum {
    QT_EDITS_NEXT_MEDIA_SAMPLE = 1,
    QT_EDITS_NEXT_TRACK_EDIT = 2
};

__attribute__((visibility("hidden")))
void qt_edits_free(struct qt_edit_list *list);

/* Sum of the segment durations. The list invariant keeps it in a TimeValue. */
__attribute__((visibility("hidden")))
int32_t qt_edits_duration(const struct qt_edit_list *list);

/* Total duration of the empty segments at the start of the track. */
__attribute__((visibility("hidden")))
int32_t qt_edits_offset(const struct qt_edit_list *list);

/* A list that plays a whole media of media_duration units from time zero
 * at normal rate, the mapping of a track that has no edit list. */
__attribute__((visibility("hidden")))
int qt_edits_is_whole_media(const struct qt_edit_list *list,
                            int64_t media_duration, int32_t movie_scale,
                            int32_t media_scale);

/* The segment at track time t, 0 <= t < duration. */
__attribute__((visibility("hidden")))
int qt_edits_segment_at(const struct qt_edit_list *list, int32_t t,
                        uint32_t *index, int32_t *start);

/* Media time at track time t, or -1 in an empty segment and outside the
 * track. */
__attribute__((visibility("hidden")))
int qt_edits_media_time(const struct qt_edit_list *list, int32_t t,
                        int32_t movie_scale, int32_t media_scale,
                        int32_t *media_time);

/* Insert media [media_time, media_time + media_duration) at track time
 * position (0 <= position). A position after the end of the track leaves
 * empty time up to it. The media must lie within [0, media_limit). The
 * segment lasts the media duration converted to track units, rounded down,
 * and at least one unit. An insertion that continues, at the end of the
 * segment before position, the exact media placed there merges with it. */
__attribute__((visibility("hidden")))
int qt_edits_insert_media(struct qt_edit_list *list, int32_t position,
                          int32_t media_time, int32_t media_duration,
                          int32_t rate, int32_t movie_scale,
                          int32_t media_scale, int64_t media_limit);

__attribute__((visibility("hidden")))
int qt_edits_insert_empty(struct qt_edit_list *list, int32_t position,
                          int32_t duration, int32_t movie_scale,
                          int32_t media_scale);

/* Remove only the requested interval. Trailing empty time may remain in
 * memory after deletion; the MOV writer rejects such a list until the
 * caller removes that time or appends media. */
__attribute__((visibility("hidden")))
int qt_edits_delete(struct qt_edit_list *list, int32_t start,
                    int32_t duration, int32_t movie_scale,
                    int32_t media_scale);

/* Replace the empty segments at the start of the track by one empty
 * segment of offset units (none when offset is 0). */
__attribute__((visibility("hidden")))
int qt_edits_set_offset(struct qt_edit_list *list, int32_t offset);

/* Convert committed movie durations into *out, a new list. The conversion
 * must be exact for every segment and fit a TimeValue. This uses the same
 * information before and after serialization, without hidden media extents. */
__attribute__((visibility("hidden")))
int qt_edits_rescale(const struct qt_edit_list *list, int32_t old_scale,
                     int32_t new_scale, int32_t media_scale,
                     struct qt_edit_list *out);

/* Next interesting time from track time t (0 <= t <= duration), forward or
 * backward. kinds is a combination of QT_EDITS_NEXT_*: a track edit is the
 * start of a segment, a media sample is the start of a sample of one media
 * time unit within a media segment. With edge_ok, t itself qualifies.
 * Searching backward, the segment (or sample) that holds t counts as t:
 * the time found is before its start (with edge_ok, at its start). In a
 * media segment with edge_ok and a forward search, a sample that starts at
 * t qualifies, and otherwise the search goes on from t + 1 (as on a
 * macOS 10.14.4 Movie Toolbox).
 * *found is -1 and *duration 0 when nothing qualifies; otherwise *duration
 * is the distance from *found to the next interesting time in the direction
 * of the search (forward: the next start of the same kind, within the
 * segment; backward: the interesting time before *found, 0 when there is
 * none). */
__attribute__((visibility("hidden")))
int qt_edits_next_time(const struct qt_edit_list *list, unsigned kinds,
                       int32_t t, int backward, int edge_ok,
                       int32_t movie_scale, int32_t media_scale,
                       int32_t *found, int32_t *duration);

/* Build a list from the entries of a movie file. Returns
 * QT_EDITS_UNSUPPORTED for valid entries outside the supported subset
 * (a rate other than normal, a zero duration) and QT_EDITS_BAD_LIST for
 * entries that contradict the file (a media time before -1, or a media
 * segment whose complete normal-rate range lies outside the media).
 * Both scales and media_duration must fit positive signed 32-bit values
 * (media_duration may also be zero). Outputs are unchanged on failure. */
__attribute__((visibility("hidden")))
int qt_edits_from_entries(const struct qt_mov_edit_entry *entries,
                          size_t count,
                          int64_t media_duration, int32_t movie_scale,
                          int32_t media_scale, struct qt_edit_list *out);

#endif
