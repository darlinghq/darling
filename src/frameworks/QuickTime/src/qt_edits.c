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

#include "qt_edits.h"

#include <stdlib.h>
#include <string.h>

/* Every edit produces a new array, allocated before the list changes, so a
 * failure leaves the list as it was. An edit adds at most three segments. */
struct builder {
    struct qt_edit *edits;
    uint32_t count;
    uint32_t capacity;
};

static int builder_init(struct builder *b, uint32_t count)
{
    b->count = 0;
    b->capacity = count + 3;
    b->edits = malloc((size_t)b->capacity * sizeof(*b->edits));
    return b->edits ? QT_EDITS_OK : QT_EDITS_NO_MEMORY;
}

/* Append a segment; an empty segment after an empty segment extends it.
 * The caller has bounded the total duration. */
static void push(struct builder *b, struct qt_edit e)
{
    if (e.media_time < 0 && b->count &&
        b->edits[b->count - 1].media_time < 0) {
        b->edits[b->count - 1].duration += e.duration;
        return;
    }
    b->edits[b->count++] = e;
}

static int commit(struct qt_edit_list *list, struct builder *b)
{
    if (b->count > QT_EDITS_MAX) {
        free(b->edits);
        return QT_EDITS_UNSUPPORTED;
    }
    free(list->edits);
    list->edits = b->count ? b->edits : NULL;
    list->count = b->count;
    if (!b->count)
        free(b->edits);
    return QT_EDITS_OK;
}

/* floor(units * to / from) for 0 <= units <= INT32_MAX and positive scales:
 * the product stays below 2^62. */
static uint64_t convert(uint64_t units, int32_t from, int32_t to)
{
    return units * (uint32_t)to / (uint32_t)from;
}

static uint64_t ceil_div(uint64_t a, uint64_t b)
{
    return a / b + (a % b != 0);
}

/* Append the parts of the segments of list that lie in [from, to). The
 * media time of a piece that starts inside a media segment follows the
 * mapping of the segment, rounded down. */
static int slice(const struct qt_edit_list *list, int32_t from, int32_t to,
                 int32_t movie_scale, int32_t media_scale, struct builder *b)
{
    int64_t start = 0;

    for (uint32_t i = 0; i < list->count && start < to; ++i) {
        const struct qt_edit *e = &list->edits[i];
        int64_t end = start + e->duration;
        int64_t lo = start > from ? start : from;
        int64_t hi = end < to ? end : to;

        if (lo < hi) {
            struct qt_edit piece = *e;

            piece.duration = (int32_t)(hi - lo);
            if (lo != start || hi != end)
                piece.media_extent = 0;
            if (e->media_time >= 0 && lo > start) {
                /* elst stores integral media origins. Reject a fractional
                 * cut rather than silently change the surviving mapping. */
                uint64_t offset = (uint64_t)(lo - start) *
                                  (uint32_t)media_scale;
                if (offset % (uint32_t)movie_scale)
                    return QT_EDITS_UNSUPPORTED;
                uint64_t m = (uint64_t)e->media_time +
                             offset / (uint32_t)movie_scale;
                if (m > INT32_MAX)
                    return QT_EDITS_BAD_LIST;
                piece.media_time = (int32_t)m;
            }
            push(b, piece);
        }
        start = end;
    }
    return QT_EDITS_OK;
}

void qt_edits_free(struct qt_edit_list *list)
{
    free(list->edits);
    list->edits = NULL;
    list->count = 0;
}

int32_t qt_edits_duration(const struct qt_edit_list *list)
{
    int64_t total = 0;

    for (uint32_t i = 0; i < list->count; ++i)
        total += list->edits[i].duration;
    return (int32_t)total;
}

int32_t qt_edits_offset(const struct qt_edit_list *list)
{
    /* Adjacent empty segments are merged: at most one leads the track. */
    if (list->count && list->edits[0].media_time < 0)
        return list->edits[0].duration;
    return 0;
}

int qt_edits_is_whole_media(const struct qt_edit_list *list,
                            int64_t media_duration, int32_t movie_scale,
                            int32_t media_scale)
{
    if (list->count != 1 || media_duration <= 0 ||
        media_duration > INT32_MAX || movie_scale <= 0 || media_scale <= 0)
        return 0;

    const struct qt_edit *e = &list->edits[0];

    return e->media_time == 0 && e->rate == QT_EDITS_RATE_ONE &&
           (uint64_t)e->duration ==
               convert((uint64_t)media_duration, media_scale, movie_scale);
}

int qt_edits_segment_at(const struct qt_edit_list *list, int32_t t,
                        uint32_t *index, int32_t *start)
{
    int64_t s = 0;

    if (t < 0)
        return QT_EDITS_OUT_OF_RANGE;
    for (uint32_t i = 0; i < list->count; ++i) {
        if (t < s + list->edits[i].duration) {
            *index = i;
            *start = (int32_t)s;
            return QT_EDITS_OK;
        }
        s += list->edits[i].duration;
    }
    return QT_EDITS_OUT_OF_RANGE;
}

int qt_edits_media_time(const struct qt_edit_list *list, int32_t t,
                        int32_t movie_scale, int32_t media_scale,
                        int32_t *media_time)
{
    uint32_t i;
    int32_t s;

    if (movie_scale <= 0 || media_scale <= 0 || !media_time)
        return QT_EDITS_INVALID_ARGUMENT;
    if (qt_edits_segment_at(list, t, &i, &s) != QT_EDITS_OK) {
        *media_time = -1;
        return QT_EDITS_OK;
    }

    const struct qt_edit *e = &list->edits[i];

    if (e->media_time < 0) {
        *media_time = -1;
        return QT_EDITS_OK;
    }
    if (e->rate != QT_EDITS_RATE_ONE)
        return QT_EDITS_UNSUPPORTED;

    uint64_t m = (uint64_t)e->media_time +
                 convert((uint64_t)(t - s), movie_scale, media_scale);

    if (m > INT32_MAX)
        return QT_EDITS_BAD_LIST;
    *media_time = (int32_t)m;
    return QT_EDITS_OK;
}

int qt_edits_insert_media(struct qt_edit_list *list, int32_t position,
                          int32_t media_time, int32_t media_duration,
                          int32_t rate, int32_t movie_scale,
                          int32_t media_scale, int64_t media_limit)
{
    struct builder b;
    int32_t total = qt_edits_duration(list);
    int status;

    if (movie_scale <= 0 || media_scale <= 0 || media_time < 0 ||
        media_duration <= 0 ||
        (int64_t)media_time + media_duration > media_limit)
        return QT_EDITS_INVALID_ARGUMENT;
    if (rate != QT_EDITS_RATE_ONE)
        return QT_EDITS_UNSUPPORTED;
    if (position < 0)
        return QT_EDITS_OUT_OF_RANGE;

    /* A position after the end of the track leaves empty time up to it. */
    uint64_t gap = position > total ? (uint64_t)position - (uint64_t)total : 0;
    uint64_t duration = convert((uint64_t)media_duration, media_scale,
                                movie_scale);

    if (gap)
        position = total;

    if ((status = builder_init(&b, list->count)) != QT_EDITS_OK)
        return status;
    if ((status = slice(list, 0, position, movie_scale, media_scale, &b)))
        goto fail;
    if (gap) {
        if (gap + (uint64_t)total > INT32_MAX) {
            status = QT_EDITS_TOO_LONG;
            goto fail;
        }
        push(&b, (struct qt_edit){ (int32_t)gap, -1, QT_EDITS_RATE_ONE, 0 });
    }

    struct qt_edit *last = b.count ? &b.edits[b.count - 1] : NULL;

    if (last && last->media_time >= 0 && last->media_extent > 0 &&
        last->rate == rate &&
        (int64_t)last->media_time + last->media_extent == media_time) {
        /* Continue the exact media of the previous segment. */
        uint64_t extent = (uint64_t)last->media_extent + media_duration;
        uint64_t merged = convert(extent, media_scale, movie_scale);

        if (extent > INT32_MAX ||
            (uint64_t)total - (uint64_t)last->duration + merged > INT32_MAX) {
            status = QT_EDITS_TOO_LONG;
            goto fail;
        }
        last->duration = (int32_t)merged;
        last->media_extent = (int32_t)extent;
    } else {
        /* A segment lasts at least one track unit, however short the media. */
        if (!duration)
            duration = 1;
        if ((uint64_t)total + gap + duration > INT32_MAX) {
            status = QT_EDITS_TOO_LONG;
            goto fail;
        }
        push(&b, (struct qt_edit){ (int32_t)duration, media_time, rate,
                                   media_duration });
    }
    if ((status = slice(list, position, total, movie_scale, media_scale, &b)))
        goto fail;
    return commit(list, &b);

fail:
    free(b.edits);
    return status;
}

int qt_edits_insert_empty(struct qt_edit_list *list, int32_t position,
                          int32_t duration, int32_t movie_scale,
                          int32_t media_scale)
{
    struct builder b;
    int32_t total = qt_edits_duration(list);
    int status;

    if (movie_scale <= 0 || media_scale <= 0 || duration <= 0)
        return QT_EDITS_INVALID_ARGUMENT;
    if (position < 0 || position > total)
        return QT_EDITS_OUT_OF_RANGE;
    /* Empty time at the end is implicit, never an inserted segment.
     * Equality uses our unsupported-subset error, not an Apple oracle. */
    if (position == total)
        return QT_EDITS_UNSUPPORTED;
    if ((int64_t)total + duration > INT32_MAX)
        return QT_EDITS_TOO_LONG;
    if ((status = builder_init(&b, list->count)) != QT_EDITS_OK)
        return status;
    if ((status = slice(list, 0, position, movie_scale, media_scale, &b)) ==
        QT_EDITS_OK) {
        push(&b, (struct qt_edit){ duration, -1, QT_EDITS_RATE_ONE, 0 });
        status = slice(list, position, total, movie_scale, media_scale, &b);
    }
    if (status != QT_EDITS_OK) {
        free(b.edits);
        return status;
    }
    return commit(list, &b);
}

int qt_edits_delete(struct qt_edit_list *list, int32_t start,
                    int32_t duration, int32_t movie_scale,
                    int32_t media_scale)
{
    struct builder b;
    int32_t total = qt_edits_duration(list);
    int status;

    if (movie_scale <= 0 || media_scale <= 0 || start < 0 || duration <= 0)
        return QT_EDITS_INVALID_ARGUMENT;
    if ((int64_t)start + duration > total)
        return QT_EDITS_OUT_OF_RANGE;
    if ((status = builder_init(&b, list->count)) != QT_EDITS_OK)
        return status;
    if ((status = slice(list, 0, start, movie_scale, media_scale, &b)) ==
        QT_EDITS_OK)
        status = slice(list, start + duration, total, movie_scale,
                       media_scale, &b);
    if (status != QT_EDITS_OK) {
        free(b.edits);
        return status;
    }
    return commit(list, &b);
}

int qt_edits_set_offset(struct qt_edit_list *list, int32_t offset)
{
    struct builder b;
    int32_t total = qt_edits_duration(list);
    int32_t lead = qt_edits_offset(list);
    int status;

    if (offset < 0)
        return QT_EDITS_INVALID_ARGUMENT;
    if ((int64_t)total - lead + offset > INT32_MAX)
        return QT_EDITS_TOO_LONG;
    if ((status = builder_init(&b, list->count)) != QT_EDITS_OK)
        return status;
    if (offset)
        push(&b, (struct qt_edit){ offset, -1, QT_EDITS_RATE_ONE, 0 });
    /* Only whole segments follow the leading empty one: scales unused. */
    for (uint32_t i = lead ? 1 : 0; i < list->count; ++i)
        push(&b, list->edits[i]);
    return commit(list, &b);
}

int qt_edits_rescale(const struct qt_edit_list *list, int32_t old_scale,
                     int32_t new_scale, int32_t media_scale,
                     struct qt_edit_list *out)
{
    uint64_t total = 0;
    struct qt_edit *edits = NULL;

    if (old_scale <= 0 || new_scale <= 0 || media_scale <= 0 || !out)
        return QT_EDITS_INVALID_ARGUMENT;
    if (list->count) {
        edits = malloc((size_t)list->count * sizeof(*edits));
        if (!edits)
            return QT_EDITS_NO_MEMORY;
    }
    for (uint32_t i = 0; i < list->count; ++i) {
        struct qt_edit e = list->edits[i];
        /* The committed movie interval is authoritative, including after
         * an elst round trip. Hidden insertion extents must not recover
         * time that the original movie scale could not represent. */
        uint64_t product = (uint64_t)e.duration * (uint32_t)new_scale;
        if (product % (uint32_t)old_scale) {
            free(edits);
            return QT_EDITS_UNSUPPORTED;
        }
        uint64_t d = product / (uint32_t)old_scale;

        total += d;
        if (!d || total > INT32_MAX) {
            free(edits);
            return d ? QT_EDITS_TOO_LONG : QT_EDITS_TOO_SHORT;
        }
        e.duration = (int32_t)d;
        e.media_extent = 0;
        edits[i] = e;
    }
    out->edits = edits;
    out->count = list->count;
    return QT_EDITS_OK;
}

/* Starts of the samples of a media segment, in track units from the start
 * of the segment: sample k (one media unit) starts at ceil(k * p / q), with
 * p the movie and q the media time scale. All values stay below 2^63. */
static uint64_t next_after(uint64_t x, uint64_t p, uint64_t q)
{
    uint64_t k = x * q / p + 1;
    return ceil_div(k * p, q);
}

static uint64_t last_before(uint64_t x, uint64_t p, uint64_t q)
{
    uint64_t k = (x - 1) * q / p;   /* x >= 1 */
    return ceil_div(k * p, q);
}

static void consider(int backward, int64_t time, int64_t length,
                     int64_t *best, int64_t *best_length)
{
    if (*best < 0 || (backward ? time > *best : time < *best) ||
        (time == *best && length < *best_length)) {
        *best = time;
        *best_length = length;
    }
}

static int next_time(const struct qt_edit_list *list, unsigned kinds,
                     int32_t t, int backward, int edge_ok,
                     int32_t movie_scale, int32_t media_scale,
                     int32_t *found, int32_t *duration)
{
    int32_t total = qt_edits_duration(list);
    int64_t best = -1, best_length = 0;
    uint64_t p = (uint64_t)movie_scale, q = (uint64_t)media_scale;

    if (!kinds || (kinds & ~(unsigned)(QT_EDITS_NEXT_MEDIA_SAMPLE |
                                       QT_EDITS_NEXT_TRACK_EDIT)) ||
        movie_scale <= 0 || media_scale <= 0 || !found || !duration)
        return QT_EDITS_INVALID_ARGUMENT;
    if (t < 0 || t > total)
        return QT_EDITS_OUT_OF_RANGE;
    if (kinds & QT_EDITS_NEXT_MEDIA_SAMPLE)
        for (uint32_t i = 0; i < list->count; ++i)
            if (list->edits[i].media_time >= 0 &&
                list->edits[i].rate != QT_EDITS_RATE_ONE)
                return QT_EDITS_UNSUPPORTED;

    /* Backward, a segment is searched from its own start: the search looks
     * for the start of an earlier segment, or with edge_ok for the start of
     * the segment that holds t. At or after the end, from t itself. */
    int64_t from = t, start = 0;

    for (uint32_t i = 0; i < list->count; ++i) {
        if (t < start + list->edits[i].duration) {
            from = start;
            break;
        }
        start += list->edits[i].duration;
    }
    start = 0;
    for (uint32_t i = 0; i < list->count; ++i) {
        const struct qt_edit *e = &list->edits[i];
        int64_t d = e->duration;

        if (kinds & QT_EDITS_NEXT_TRACK_EDIT) {
            if (backward ? (start < from || (edge_ok && start == from))
                         : (start > t || (edge_ok && start == t)))
                consider(backward, start, d, &best, &best_length);
        }
        if ((kinds & QT_EDITS_NEXT_MEDIA_SAMPLE) && e->media_time >= 0) {
            int64_t x = t - start;
            int64_t u = -1;

            if (!backward) {
                if (x < 0)
                    u = 0;
                else if (x < d) {
                    /* With edge_ok a sample that starts at t qualifies;
                     * otherwise the search goes on from the time after t. */
                    if (edge_ok && last_before((uint64_t)x + 1, p, q) ==
                                   (uint64_t)x)
                        u = x;
                    else
                        u = (int64_t)next_after((uint64_t)x + (edge_ok ? 1 : 0),
                                                p, q);
                }
                if (u >= d)
                    u = -1;
            } else if (x >= d) {
                u = (int64_t)last_before((uint64_t)d, p, q);
            } else if (x >= 0) {
                /* Backward, the search starts from the sample that holds t:
                 * it finds an earlier sample, or with edge_ok that sample. */
                uint64_t held = last_before((uint64_t)x + 1, p, q);

                if (edge_ok)
                    u = (int64_t)held;
                else if (held > 0)
                    u = (int64_t)last_before(held, p, q);
            }
            if (u >= 0) {
                int64_t next = (int64_t)next_after((uint64_t)u, p, q);
                consider(backward, start + u, (next < d ? next : d) - u,
                         &best, &best_length);
            }
        }
        start += d;
    }

    /* The end of a nonempty track is an implicit empty edit. */
    if (list->count && (kinds & QT_EDITS_NEXT_TRACK_EDIT) &&
        (backward ? (total < t || (edge_ok && total == t))
                  : (total > t || (edge_ok && total == t))))
        consider(backward, total, 0, &best, &best_length);

    *found = (int32_t)best;
    *duration = best < 0 ? 0 : (int32_t)best_length;
    return QT_EDITS_OK;
}

int qt_edits_from_entries(const struct qt_mov_edit_entry *entries,
                          size_t count, int64_t media_duration,
                          int32_t movie_scale, int32_t media_scale,
                          struct qt_edit_list *out)
{
    struct builder b;
    uint64_t total = 0;
    int status = QT_EDITS_OK;

    if (!out || (count && !entries) || movie_scale <= 0 ||
        media_scale <= 0 || media_duration < 0)
        return QT_EDITS_INVALID_ARGUMENT;
    if (media_duration > INT32_MAX)
        return QT_EDITS_UNSUPPORTED;
    if (count > QT_EDITS_MAX)
        return QT_EDITS_UNSUPPORTED;
    for (size_t i = 0; i < count; ++i) {
        const struct qt_mov_edit_entry *e = &entries[i];

        if (e->media_time < -1 ||
            (e->media_time >= 0 && e->media_time >= media_duration))
            return QT_EDITS_BAD_LIST;
        if (e->rate != QT_EDITS_RATE_ONE || e->duration == 0)
            status = QT_EDITS_UNSUPPORTED;
        /* Bound every operand before multiplication. Each product is
         * below 2^62 and their sum below 2^63, including on i386. */
        if (e->duration > INT32_MAX ||
            e->duration > (uint64_t)INT32_MAX - total)
            return QT_EDITS_UNSUPPORTED;
        if (e->media_time >= 0 && e->rate == QT_EDITS_RATE_ONE &&
            (uint64_t)e->media_time * (uint32_t)movie_scale +
            (uint64_t)e->duration * (uint32_t)media_scale >
            (uint64_t)media_duration * (uint32_t)movie_scale)
            return QT_EDITS_BAD_LIST;
        total += e->duration;
    }
    if (count && entries[count - 1].media_time < 0)
        status = QT_EDITS_UNSUPPORTED;
    if (status != QT_EDITS_OK)
        return status;
    if (total > INT32_MAX)
        return QT_EDITS_UNSUPPORTED;
    if (!count) {
        out->edits = NULL;
        out->count = 0;
        return QT_EDITS_OK;
    }
    if ((status = builder_init(&b, (uint32_t)count)) != QT_EDITS_OK)
        return status;
    for (size_t i = 0; i < count; ++i)
        push(&b, (struct qt_edit){ (int32_t)entries[i].duration,
                                   entries[i].media_time, entries[i].rate,
                                   0 });
    out->edits = b.edits;
    out->count = b.count;
    return QT_EDITS_OK;
}

int qt_edits_next_time(const struct qt_edit_list *list, unsigned kinds,
                       int32_t t, int backward, int edge_ok,
                       int32_t movie_scale, int32_t media_scale,
                       int32_t *found, int32_t *duration)
{
    int32_t at, length;
    int status = next_time(list, kinds, t, backward, edge_ok, movie_scale,
                           media_scale, &at, &length);

    if (status != QT_EDITS_OK)
        return status;
    if (backward && at >= 0) {
        /* The duration runs in the direction of the search: from the time
         * found back to the interesting time before it, 0 when there is
         * none. */
        int32_t before, unused;

        status = next_time(list, kinds, at, 1, 0, movie_scale, media_scale,
                           &before, &unused);
        if (status != QT_EDITS_OK)
            return status;
        length = before >= 0 ? at - before : 0;
    }
    *found = at;
    *duration = at < 0 ? 0 : length;
    return QT_EDITS_OK;
}
