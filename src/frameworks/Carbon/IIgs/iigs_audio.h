// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Note Sequencer ($1A), the MIDI Tool Set ($20) and Audio Compression and Expansion ($1D) (Toolbox Reference 3, chapters 40, 38 and
// 27). The sounds are the Note Synthesizer's and the MIDI interface is the host's; both are reached through the callbacks here.
#ifndef IIGS_AUDIO_H
#define IIGS_AUDIO_H

#include "iigs_handlers.h"

enum { IIGS_MIDI_IN = 1, IIGS_MIDI_OUT = 2 };

/* Each callback may be left out; the errors are those of the MIDI Tool Set. */
struct iigs_midi_port {
	void *context;
	/* Open the interface in a slot, or an external one. directions tells what it can do. */
	uint16_t (*open)(void *context, unsigned slot, bool external, unsigned *directions);
	void (*close)(void *context);
	bool (*send)(void *context, const uint8_t *bytes, unsigned count);
	/* The bytes that have come in, up to a number */
	unsigned (*receive)(void *context, uint8_t *bytes, unsigned capacity, uint16_t *error);
};

/* The Sound Tool Set and the Note Synthesizer */
struct iigs_synthesizer {
	void *context;
	bool (*sound_active)(void *context);
	uint16_t (*start)(void *context, uint16_t page, uint16_t update_rate); /* both tool sets */
	uint16_t (*stop)(void *context);
	void (*interrupts)(void *context, bool enabled);
	/* bend is 64 for none, and depth that of the vibrato, or -1 for the instrument's own. The low byte of voice is the generator, which
	 * the Note Synthesizer may give to another note later; the rest tells the notes apart. */
	uint16_t (*note_on)(void *context, unsigned priority, unsigned pitch, unsigned volume, uint32_t instrument, unsigned bend, int depth,
		uint32_t *voice);
	void (*note_off)(void *context, uint32_t voice, unsigned pitch);
	void (*note_control)(void *context, uint32_t voice, unsigned bend, int depth);
	uint16_t (*reserve_clock)(void *context); /* a generator for the clock of the MIDI Tool Set */
	void (*release_clock)(void *context);
};

/* A routine of the program that one of the tool sets calls: a service routine, an error handler, or one out of a sequence */
struct iigs_audio_routine {
	uint32_t address;
	uint16_t page, a, word;
	uint8_t bank;
	bool is_interrupt; /* it has registers of 8 bits, and page and bank 0 */
	bool has_word; /* word is on the stack above the return address, and stays there */
};

struct iigs_audio {
	/* the embedder's */
	struct iigs_memory *memory;
	struct iigs_synthesizer synthesizer;
	struct iigs_midi_port port;
	/* the tool sets' */
	struct iigs_dispatch *dispatch;
	struct iigs_sequencer *sequencer;
	struct iigs_midi *midi;
	bool compression;
	struct iigs_audio_routine routines[128];
	unsigned first, waiting;
};

bool iigs_audio_register(struct iigs_audio *audio, struct iigs_dispatch *dispatch);
void iigs_audio_close(struct iigs_audio *audio);

/* An interrupt of the Note Synthesizer, at its update rate */
void iigs_sequencer_interrupt(struct iigs_audio *audio);
/* So much time has passed: the clock goes on, and data are sent and received. */
void iigs_midi_advance(struct iigs_audio *audio, uint32_t microseconds);
/* Have the program's routines run that wait after these two. As iigs_tools_poll, between two instructions of the program, but not
 * while it has interrupts disabled; false if the processor cannot go on. */
bool iigs_audio_run_routines(struct iigs_audio *audio, struct iigs_cpu *cpu);

/* Between the files of these tool sets */
uint16_t iigs_sequencer_call(struct iigs_invocation *call);
uint16_t iigs_midi_call(struct iigs_invocation *call);
void iigs_sequencer_close(struct iigs_audio *audio);
void iigs_midi_close(struct iigs_audio *audio);
/* A routine for later; address 0 is none. */
void iigs_audio_queue(struct iigs_audio *audio, struct iigs_audio_routine routine);
/* The answer of a call, which waits until the routines are done. */
uint16_t iigs_audio_answer(struct iigs_invocation *call, uint16_t error);
/* A routine has returned: go on with the sequence if that has waited for it. */
uint16_t iigs_sequencer_continue(struct iigs_audio *audio);
/* The end of the block that an address is in */
uint32_t iigs_audio_block_end(const struct iigs_audio *audio, uint32_t address);
uint16_t iigs_midi_output_ready(const struct iigs_audio *audio);
uint16_t iigs_midi_send(struct iigs_audio *audio, uint32_t stamp, const uint8_t *data, unsigned count);
uint16_t iigs_midi_send_packet(struct iigs_audio *audio, uint32_t address, uint32_t *written);
void iigs_midi_input(struct iigs_audio *audio);

#endif
