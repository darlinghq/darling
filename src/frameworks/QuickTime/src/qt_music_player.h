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

#ifndef QT_MUSIC_PLAYER_H
#define QT_MUSIC_PLAYER_H

#include "qt_music_events.h"

/* The music of one movie, played by the music synthesizer audio unit
 * (kAudioUnitSubType_DLSSynth) on the default output, through AudioToolbox.
 * A thread sends the events as the movie's time passes them, so the music
 * goes on whether or not the program calls MoviesTask. Private to
 * QuickTime.framework. */
struct qt_music;

/* A synthesizer and its output: 16 parts. */
struct qt_music_engine;

/* One part of a synthesizer, with the state that the music controllers
 * change. Also what a note channel of the Note Allocator plays on. */
struct qt_music_voice {
    struct qt_music_engine *engine;   /* NULL: silent */
    uint8_t channel;                  /* MIDI channel, 0..15 */
    uint8_t expression;
    float bend, transpose;            /* semitones */
    double volume;                    /* linear, 0..1 */
};

/* An engine for the caller alone, or NULL when there is no synthesizer or
 * output. Release gives it back for the next user. */
__attribute__((visibility("hidden")))
struct qt_music_engine *qt_music_engine_acquire(void);

__attribute__((visibility("hidden")))
void qt_music_engine_release(struct qt_music_engine *engine);

/* Start the output, unless it runs already. */
__attribute__((visibility("hidden")))
void qt_music_engine_start(struct qt_music_engine *engine);

/* Reset the controllers and select the instrument. */
__attribute__((visibility("hidden")))
void qt_music_voice_setup(struct qt_music_voice *voice, int32_t gm_number);

__attribute__((visibility("hidden")))
void qt_music_voice_instrument(const struct qt_music_voice *voice,
                               int32_t gm_number);

/* A music event controller and its 8.8 fixed point value. */
__attribute__((visibility("hidden")))
void qt_music_voice_control(struct qt_music_voice *voice, int controller,
                            int32_t value);

__attribute__((visibility("hidden")))
void qt_music_voice_volume(struct qt_music_voice *voice, double volume);

/* Start a note; the pitch is a MIDI note number with a fraction. *id names
 * it for note_off. Returns 0 when nothing was started. */
__attribute__((visibility("hidden")))
int qt_music_voice_note_on(const struct qt_music_voice *voice, float pitch,
                           int velocity, uint32_t *id);

__attribute__((visibility("hidden")))
void qt_music_voice_note_off(const struct qt_music_voice *voice, uint32_t id);

/* Takes the events (their times in seconds of movie time), also on failure.
 * Returns NULL when memory runs out. */
__attribute__((visibility("hidden")))
struct qt_music *qt_music_new(const struct qt_music_part *parts,
                              size_t part_count,
                              struct qt_music_events *events);

/* Set up the synthesizer, which loads its sound bank, and start its output.
 * Call it before the movie's time starts. Without a sound bank, or without an
 * audio output, the music stays silent. */
__attribute__((visibility("hidden")))
void qt_music_prepare(struct qt_music *music);

/* The movie's state now: its rate (0 is stopped), its position and end in
 * seconds and its volume (8.8 fixed point). */
__attribute__((visibility("hidden")))
void qt_music_update(struct qt_music *music, double rate, double position,
                     double end, short volume);

__attribute__((visibility("hidden")))
void qt_music_free(struct qt_music *music);

#endif
