// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Speech from phoneme codes: a voice of a pulse and noise through three resonances. It makes 16-bit samples for one channel.
#ifndef IIGS_SPEECH_H
#define IIGS_SPEECH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	IIGS_SPEECH_RATE = 26320, /* samples in a second */
	IIGS_SPEECH_TEXT = 255,   /* the most characters */
	IIGS_SPEECH_SECONDS = 28, /* the text is cut there */
	IIGS_SPEECH_MAX = IIGS_SPEECH_RATE * IIGS_SPEECH_SECONDS,
};

struct iigs_speech_settings {
	unsigned volume, speed, pitch; /* 0 is the lowest; a larger speed is a shorter text */
	bool high;                     /* a high voice in place of a low one */
};

struct iigs_speech_phone {
	uint16_t formants[3], glide[2];
	unsigned frames, closure; /* closure: so many frames at the start of a stop are nearly silent */
	float pitch, voicing, friction;
	bool fall; /* the pitch falls at the end of a sentence */
};

struct iigs_speech_filter {
	float previous, older, pole, decay, gain;
};

struct iigs_speech {
	struct iigs_speech_phone phones[IIGS_SPEECH_TEXT];
	struct iigs_speech_filter filters[3];
	unsigned count, phone, offset, frames, played;
	float phase, pulse, volume, dc_state;
	int32_t dc_integral;
	uint32_t noise;
};

/* Take a text apart. Characters that are no code are left out. */
void iigs_speech_prepare(struct iigs_speech *speech, const uint8_t *text, size_t length, const struct iigs_speech_settings *settings);
/* The next samples; fewer than count at the end */
unsigned iigs_speech_render(struct iigs_speech *speech, int16_t *samples, unsigned count);

#endif
