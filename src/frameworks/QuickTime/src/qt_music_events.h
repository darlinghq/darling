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

#ifndef QT_MUSIC_EVENTS_H
#define QT_MUSIC_EVENTS_H

#include <stddef.h>
#include <stdint.h>

/* The QuickTime Music Architecture's music events, as stored in a tune header
 * and in the samples of a music ('musi') track (QuickTime Music Architecture,
 * "Music Events"; QuickTime File Format, "Music Media"). Events are sequences
 * of big-endian long words. Private to QuickTime.framework. */

#define QT_MUSIC_MAX_PARTS 64

/* One part of a tune: the note request of the tune header. */
struct qt_music_part {
    uint16_t number;
    int32_t gm_number;   /* 1..128 instruments, 16385..16512 drum kits */
};

enum qt_music_kind {
    QT_MUSIC_NOTE,        /* pitch, velocity, duration */
    QT_MUSIC_CONTROL      /* controller, value: signed 8.8 fixed point */
};

struct qt_music_event {
    double time;          /* parsed: media time units; the player: seconds */
    double duration;      /* notes only, in the same units */
    float pitch;          /* notes only: MIDI note number with a fraction */
    int32_t value;        /* controller value, 8.8 */
    uint16_t part;
    uint16_t controller;
    uint8_t kind;
    uint8_t velocity;     /* notes only */
    uint32_t offset;      /* of the event in the parsed data */
};

struct qt_music_events {
    struct qt_music_event *items;
    size_t count, capacity;
};

/* Read the note requests of a tune header. Returns the number of parts
 * stored (at most QT_MUSIC_MAX_PARTS). */
__attribute__((visibility("hidden")))
size_t qt_music_parse_header(const uint8_t *data, size_t length,
                             struct qt_music_part *parts);

/* Append the notes and controller changes of one sample, which starts at
 * media time start. Returns 0, or -1 when memory runs out. A truncated or
 * unknown event ends the sample. */
__attribute__((visibility("hidden")))
int qt_music_parse_sample(const uint8_t *data, size_t length, double start,
                          struct qt_music_events *out);

/* The length in bytes, with the end marker, of a sequence that must end in
 * one, and in *duration the sum of its rests. Stops reading at limit bytes.
 * Returns 0 for a sequence with no end marker before an event that is not
 * whole or not known. */
__attribute__((visibility("hidden")))
size_t qt_music_sequence_length(const uint8_t *data, size_t limit,
                                double *duration);

/* The MIDI pan position (0 left, 64 centre, 127 right) of a pan controller
 * value: 1.0 to 2.0 (256..512) is left to right (QuickTime Music
 * Architecture, "Controller Numbers"). */
__attribute__((visibility("hidden")))
int qt_music_midi_pan(int32_t value);

__attribute__((visibility("hidden")))
int qt_music_events_add(struct qt_music_events *list,
                        const struct qt_music_event *event);

__attribute__((visibility("hidden")))
void qt_music_events_free(struct qt_music_events *list);

#endif
