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
