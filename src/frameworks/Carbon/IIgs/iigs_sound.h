// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Tool Set ($08; Toolbox Reference 2, chapter 21, and 3, chapter 47), the Note Synthesizer ($19; volume 3, chapter 41) and the
// speech tool sets ($32 and $33; see iigs_speech_tools.c). The first two only set the registers and the memory of the sound chip, so what they play and what a program does to the chip itself are one
// sound. They have no clock of their own: time goes on with the samples that the embedder asks for.
#ifndef IIGS_SOUND_H
#define IIGS_SOUND_H

#include "iigs_audio.h"
#include "iigs_doc.h"
#include "iigs_speech.h"

enum { IIGS_GENERATORS = 15, IIGS_NOTE_GENERATORS = 14, IIGS_ENVELOPE = 8 };

/* A generator is a pair of oscillators. This is the Free-Form Synthesizer's use of it: a wave of any length goes through two buffers in
 * the sound memory, one of which is filled while the other one plays. */
struct iigs_generator {
	uint8_t user;            /* what SetDOCReg has said, or 0 */
	bool playing, ready;     /* ready: FFSetUpSound has filled the buffers */
	bool ends;               /* the wave ends with a buffer that is filled, that of the oscillator last */
	uint8_t last, turn;      /* turn: the oscillator, 0 or 1, that ends next */
	uint8_t channel, volume, size, page;
	uint16_t frequency;
	uint32_t from, left, next; /* the rest of the wave, and the parameter block after it, or 0 */
};

struct iigs_note {
	bool on;
	uint8_t semitone, volume, segment, release, less, speed, range, bend, depth;
	unsigned priority;       /* 0: the generator is free */
	struct {
		uint8_t level;
		uint16_t step;
	} envelope[IIGS_ENVELOPE];
	int32_t level;           /* with 8 bits of fraction */
	uint32_t swing;          /* the place in the wave of the vibrato, in 16 bits */
	uint32_t voice;          /* tells this note from others on the generator */
	double tone[2];          /* the frequencies for the oscillators, without bend and vibrato */
};

struct iigs_sound {
	/* the embedder's */
	struct iigs_memory *memory;
	struct iigs_doc *doc;    /* NULL if there is no chip */
	struct iigs_audio *audio; /* registered first; the routines of the program are called through it, and it gets this as its synthesizer */
	/* the tool sets' */
	struct iigs_dispatch *dispatch;
	bool started, notes_started, notes_paused;
	uint16_t page;
	uint32_t table;          /* the handle of the block that GetTableAddress answers with */
	struct iigs_generator generators[IIGS_GENERATORS];
	struct iigs_note notes[IIGS_NOTE_GENERATORS];
	uint16_t rate;           /* updates of the notes, in units of 0.4 Hz */
	uint32_t routine, serial, elapsed;
	uint8_t clock;           /* the generator of the MIDI clock, and one more, or 0 */
	struct {
		bool started[2], playing;
		bool waits;          /* a call waits for the end; voice and stack tell which */
		bool used;           /* started; see iigs_sound_used */
		unsigned voice;
		uint16_t stack;
		struct iigs_speech text;
	} speech;
};

bool iigs_sound_register(struct iigs_sound *sound, struct iigs_dispatch *dispatch);
void iigs_sound_close(struct iigs_sound *sound);
/* Whether the program has started one of the tool sets or written to the chip since the last call of this. The embedder can make its
 * device ready then, before there is anything to hear. */
bool iigs_sound_used(struct iigs_sound *sound);
/* Whether there is anything to hear */
bool iigs_sound_sounds(const struct iigs_sound *sound);
/* The next samples, IIGS_DOC_RATE of them in a second, for one channel. Notes, sequences and the program's update routine go on with them;
 * see iigs_audio_run_routines for the latter. */
void iigs_sound_render(struct iigs_sound *sound, int16_t *samples, size_t count);

/* Between the files of these tool sets */
extern const struct iigs_handler_table iigs_note_handlers;
bool iigs_speech_register(struct iigs_sound *sound, struct iigs_dispatch *dispatch);
/* Add the next sample of the text that is spoken, if any. */
void iigs_speech_mix(struct iigs_sound *sound, int16_t *sample);
void iigs_generator_halt(struct iigs_sound *sound, unsigned number);
/* Write the first bytes of a generator control block (volume 3, figure 41-4) into the direct page of the program. */
void iigs_generator_control(struct iigs_sound *sound, unsigned number, uint8_t user, const struct iigs_note *note);
uint16_t iigs_notes_start(struct iigs_sound *sound, uint16_t rate, uint32_t routine);
void iigs_notes_stop(struct iigs_sound *sound);
void iigs_notes_update(struct iigs_sound *sound);
uint16_t iigs_notes_play(void *context, unsigned priority, unsigned pitch, unsigned volume, uint32_t instrument, unsigned bend, int depth,
	uint32_t *voice);
void iigs_notes_release(void *context, uint32_t voice, unsigned pitch);
void iigs_notes_control(void *context, uint32_t voice, unsigned bend, int depth);
uint16_t iigs_notes_reserve_clock(void *context);
void iigs_notes_release_clock(void *context);

#endif
