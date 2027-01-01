// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The host's side of the sound and MIDI tool sets: the samples go to a channel of the Sound Manager, and the MIDI interface is CoreMIDI's.
#ifndef IIGS_HOST_AUDIO_H
#define IIGS_HOST_AUDIO_H

#include "iigs_sound.h"

struct iigs_output;

/* NULL without memory. The sound must stay until the output is closed. */
struct iigs_output *iigs_output_create(struct iigs_sound *sound);
void iigs_output_close(struct iigs_output *output);
/* Make the sound for the next moments. Called often, at least every 50 ms, on the thread of the program. The time of the notes goes on
 * with this also without a sound device. */
void iigs_output_poll(struct iigs_output *output);

/* A port that finds CoreMIDI when a program opens it; false without memory */
bool iigs_midi_port_create(struct iigs_midi_port *port);
void iigs_midi_port_destroy(struct iigs_midi_port *port);

#endif
