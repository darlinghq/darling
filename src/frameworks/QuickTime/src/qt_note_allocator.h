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

#ifndef QT_NOTE_ALLOCATOR_H
#define QT_NOTE_ALLOCATOR_H

/* Note channels, as the Note Allocator component and the Tune Player built on
 * it use them. Private to QuickTime.framework. A NoteChannel is a serial
 * number, so that a disposed one is told apart from any later one. */

#include <QuickTime/QuickTimeMusic.h>
#include <pthread.h>
#include <stdint.h>

#if !__LP64__

/* Guards the note channels and the tune players. Every function below is
 * called with it held. Do not hold it while calling the Component Manager,
 * which holds its own lock while it opens and closes the components. */
__attribute__((visibility("hidden")))
extern pthread_mutex_t qt_na_lock;

/* A channel for a General MIDI instrument or drum kit number, owned by a note
 * allocator instance. NULL when memory runs out. A channel beyond what the
 * synthesizers have stays silent. */
__attribute__((visibility("hidden")))
NoteChannel qt_na_channel_new(ComponentInstance owner, int32_t instrument);

__attribute__((visibility("hidden")))
int qt_na_channel_valid(NoteChannel channel);

__attribute__((visibility("hidden")))
void qt_na_channel_dispose(NoteChannel channel);

/* Start the synthesizer of the channel. */
__attribute__((visibility("hidden")))
void qt_na_channel_start(NoteChannel channel);

/* Start a note; the returned serial number stops it. 0 when nothing was
 * started. */
__attribute__((visibility("hidden")))
uint32_t qt_na_note_on(NoteChannel channel, float pitch, int velocity);

__attribute__((visibility("hidden")))
void qt_na_note_off(NoteChannel channel, uint32_t note);

__attribute__((visibility("hidden")))
void qt_na_controller(NoteChannel channel, int controller, int32_t value);

__attribute__((visibility("hidden")))
void qt_na_reset_controllers(NoteChannel channel);

/* The volume of the tune that plays on the channel, which scales the
 * channel's own. */
__attribute__((visibility("hidden")))
void qt_na_tune_volume(NoteChannel channel, double volume);

#endif

#endif
