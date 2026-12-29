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

#ifndef QT_SOUND_PLAYER_H
#define QT_SOUND_PLAYER_H

#include <stddef.h>
#include <stdint.h>

/* Plays the sampled sound of a movie: the uncompressed samples of its sound
 * tracks where their edits put them in the movie's time. */

/* One segment of a sound track. The samples stay the track's; the player is
 * freed before them. */
struct qt_sound_segment {
    const void *samples;
    uint32_t format;          /* 'raw ', 'twos' or 'sowt' */
    uint16_t channels;        /* 1 or 2, interleaved */
    uint16_t bits;            /* 8 or 16 */
    uint32_t frames;
    double rate;              /* sample frames a second of media time */
    double start, end;        /* where the segment plays, seconds of movie time */
    double media_start;       /* the media time at start, in seconds */
    double speed;             /* seconds of media time a second of movie time */
    double volume;            /* the track's, linear */
};

struct qt_sound;

/* Copies the segments. NULL when there are none or memory runs out. */
__attribute__((visibility("hidden")))
struct qt_sound *qt_sound_new(const struct qt_sound_segment *segments,
                              size_t count);

/* Starts the audio output, silent until the movie's rate is set: this can
 * block for a while. */
__attribute__((visibility("hidden")))
void qt_sound_prepare(struct qt_sound *sound);

/* The movie's state now: its rate (0 is stopped), its position and end in
 * seconds and its volume (8.8 fixed point, negative is muted). The output is
 * started when the movie first plays, if qt_sound_prepare has not; without an
 * audio output the sound stays silent. */
__attribute__((visibility("hidden")))
void qt_sound_update(struct qt_sound *sound, double rate, double position,
                     double end, short volume);

__attribute__((visibility("hidden")))
void qt_sound_free(struct qt_sound *sound);

/* The value of sample frame index, channel channel (0 or 1; a mono segment
 * gives its one channel for both), between -1 and 1. */
__attribute__((visibility("hidden")))
float qt_sound_sample(const struct qt_sound_segment *segment, uint32_t index,
                      unsigned channel);

#endif
