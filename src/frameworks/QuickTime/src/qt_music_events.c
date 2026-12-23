/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#include "qt_music_events.h"

#include <stdlib.h>

/* Event types: the top three bits of the first word for the one-word events,
 * the top four bits for the others. */
enum {
    EVENT_REST = 0, EVENT_NOTE = 1, EVENT_CONTROL = 2, EVENT_MARKER = 3,
    EVENT_XNOTE = 9, EVENT_XCONTROL = 10, EVENT_KNOB = 11, EVENT_GENERAL = 15
};
enum { GENERAL_NOTE_REQUEST = 1 };
enum { MARKER_END = 0 };
/* A note request: 8 bytes of request information, then a tone description
 * whose last field is the General MIDI number. */
enum { NOTE_REQUEST_LENGTH = 84, NOTE_REQUEST_GM = 80 };

static uint32_t word_at(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static unsigned type_of(uint32_t word)
{
    unsigned type = word >> 29;
    return type > 3 ? word >> 28 : type;
}

/* The length of the event at data in bytes, or 0 when it is not whole. */
static size_t event_length(const uint8_t *data, size_t remaining)
{
    uint32_t word;
    size_t words = 1;

    if (remaining < 4)
        return 0;
    word = word_at(data);
    switch (type_of(word)) {
    case EVENT_REST:
    case EVENT_NOTE:
    case EVENT_CONTROL:
    case EVENT_MARKER:
        break;
    case EVENT_XNOTE:
    case EVENT_XCONTROL:
    case EVENT_KNOB:
        words = 2;
        break;
    case EVENT_GENERAL:
        words = word & 0xffff;
        if (words < 2)
            return 0;
        break;
    default:
        return 0;
    }
    return words <= remaining / 4 ? words * 4 : 0;
}

int qt_music_midi_pan(int32_t value)
{
    /* QUIRK: from 9.0 up, a value is a MIDI pan position in 8.8 (0x4000 is
     * the centre), which the documentation gives no meaning; 2.0 to 9.0 are
     * the right end; and 0 is the left end, not the centre. QuickTime's own
     * MIDI import writes the documented 1.0..2.0, but files made before write
     * MIDI positions. Evidence: black-box (tier 2), music movies rendered to
     * AIFF by QuickTime on Mac OS X 10.14.4: 0..256 sound left, 384 centre,
     * 512..2176 right, 2304 and 4096 left, 16384 centre, 32512 right.
     * Test: pan() in tests/src/quicktime_music_events.c */
    if (value >= 9 * 256)
        return value >> 8 > 127 ? 127 : value >> 8;

    int32_t pan = (value - 256) / 2;
    return pan < 0 ? 0 : pan > 127 ? 127 : pan;
}

int qt_music_events_add(struct qt_music_events *list,
                        const struct qt_music_event *event)
{
    if (list->count == list->capacity) {
        size_t capacity = list->capacity ? list->capacity * 2 : 256;
        struct qt_music_event *items;

        if (capacity > SIZE_MAX / sizeof(*items))
            return -1;
        items = realloc(list->items, capacity * sizeof(*items));
        if (!items)
            return -1;
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = *event;
    return 0;
}

void qt_music_events_free(struct qt_music_events *list)
{
    free(list->items);
    list->items = NULL;
    list->count = list->capacity = 0;
}

size_t qt_music_sequence_length(const uint8_t *data, size_t limit,
                                double *duration)
{
    size_t off = 0, size;
    double total = 0;

    while ((size = event_length(data + off, limit - off)) != 0) {
        uint32_t w = word_at(data + off);

        off += size;
        if (type_of(w) == EVENT_REST)
            total += w & 0xffffff;
        else if (type_of(w) == EVENT_MARKER &&
                 ((w >> 16) & 0xff) == MARKER_END && (w & 0xffff) == 0) {
            if (duration)
                *duration = total;
            return off;
        }
    }
    return 0;
}

size_t qt_music_parse_header(const uint8_t *data, size_t length,
                             struct qt_music_part *parts)
{
    size_t off = 0, count = 0, size;

    while ((size = event_length(data + off, length - off)) != 0) {
        uint32_t first = word_at(data + off);

        if (type_of(first) == EVENT_MARKER &&
            ((first >> 16) & 0xff) == MARKER_END)
            break;
        if (type_of(first) == EVENT_GENERAL &&
            ((word_at(data + off + size - 4) >> 16) & 0x3fff) ==
                GENERAL_NOTE_REQUEST &&
            size == NOTE_REQUEST_LENGTH + 8 && count < QT_MUSIC_MAX_PARTS) {
            parts[count].number = (first >> 16) & 0xfff;
            parts[count].gm_number =
                (int32_t)word_at(data + off + 4 + NOTE_REQUEST_GM);
            ++count;
        }
        off += size;
    }
    return count;
}

int qt_music_parse_sample(const uint8_t *data, size_t length, double start,
                          struct qt_music_events *out)
{
    size_t off = 0, size;
    double now = start;

    while ((size = event_length(data + off, length - off)) != 0) {
        uint32_t w = word_at(data + off);
        uint32_t w2 = size > 4 ? word_at(data + off + 4) : 0;
        struct qt_music_event e = { 0 };

        e.offset = (uint32_t)off;
        off += size;
        e.time = now;
        switch (type_of(w)) {
        case EVENT_REST:
            now += w & 0xffffff;
            continue;
        case EVENT_NOTE:
            e.part = (w >> 24) & 0x1f;
            e.pitch = (float)(((w >> 18) & 0x3f) + 32);
            e.velocity = (w >> 11) & 0x7f;
            e.duration = w & 0x7ff;
            break;
        case EVENT_XNOTE: {
            uint32_t pitch = w & 0xffff;

            e.part = (w >> 16) & 0xfff;
            /* Below 128 a MIDI note number, else 8.8 fixed point. */
            e.pitch = pitch < 128 ? (float)pitch : (float)pitch / 256.0f;
            e.velocity = (w2 >> 22) & 0x7f;
            e.duration = w2 & 0x3fffff;
            break;
        }
        case EVENT_CONTROL:
            e.kind = QT_MUSIC_CONTROL;
            e.part = (w >> 24) & 0x1f;
            e.controller = (w >> 16) & 0xff;
            e.value = (int16_t)(w & 0xffff);
            break;
        case EVENT_XCONTROL:
            e.kind = QT_MUSIC_CONTROL;
            e.part = (w >> 16) & 0xfff;
            e.controller = w2 & 0xffff;
            e.value = (int16_t)(w & 0xffff);
            break;
        case EVENT_MARKER:
            if (((w >> 16) & 0xff) == MARKER_END && (w & 0xffff) == 0)
                return 0;
            continue;
        default:
            /* Knob and general events change nothing that is played. */
            continue;
        }
        if (e.kind == QT_MUSIC_NOTE && (!e.velocity || !e.duration))
            continue;
        if (qt_music_events_add(out, &e) != 0)
            return -1;
    }
    return 0;
}
