// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_sound.h"
#include "iigs_tools_internal.h"

#include <string.h>

enum { NO_CHIP = 0x0810, BAD_RANGE, NOT_STARTED, BAD_GENERATOR, BAD_MODE, IN_USE, TWICE = 0x0818, NO_SYNTHESIZER = 0x1923 };
enum { FREE_FORM = 1, NOTE = 2, MIDI = 4 }; /* who uses a generator */
enum { PAGE = 256, SOUND_MEMORY = 0x10000, OSCILLATORS = 32, FULL = 0x0f, BLOCK = 18 };

void iigs_generator_control(struct iigs_sound *sound, unsigned number, uint8_t user, const struct iigs_note *note)
{
	const uint8_t bytes[] = {
		user, (uint8_t)number, note ? note->semitone : 0, note ? note->volume : 0, note ? note->bend : 0, note ? note->depth : 0,
	};
	if (sound->started)
		iigs_guest_write(sound->memory, sound->page + 16 * number, bytes, note ? sizeof(bytes) : 2);
}

void iigs_generator_halt(struct iigs_sound *sound, unsigned number)
{
	for (unsigned i = 2 * number; sound->doc && i < 2 * number + 2; ++i) {
		iigs_doc_set(sound->doc, IIGS_DOC_CONTROL + i, sound->doc->reg[IIGS_DOC_CONTROL + i] | IIGS_DOC_HALT);
		sound->doc->interrupts &= ~(UINT32_C(1) << i);
	}
	sound->generators[number].playing = sound->generators[number].ready = false;
	if (number < IIGS_NOTE_GENERATORS)
		sound->notes[number].on = false;
}

/* The parameter block of a wave: address, size in pages, frequency, buffers in the sound memory, their size, next block, volume */
static bool open_wave(const struct iigs_sound *sound, struct iigs_generator *generator)
{
	uint8_t block[BLOCK];
	uint32_t from = generator->next;
	generator->next = 0;
	if (!iigs_guest_read(sound->memory, from, block, sizeof(block)))
		return false;
	unsigned pages = iigs_read(block + 4, 2);
	generator->from = iigs_read(block, 4) & 0xffffff;
	generator->left = (pages ? pages : 0x10000) * PAGE;
	generator->frequency = (uint16_t)iigs_read(block + 6, 2);
	generator->page = block[9];
	generator->size = block[10] & 7;
	generator->next = iigs_read(block + 12, 4) & 0xffffff;
	generator->volume = block[16];
	return true;
}

/* Fill the buffer of one of the two oscillators. A byte of zero is the end of a wave (volume 3, page 47-4). */
static void fill(struct iigs_sound *sound, unsigned number, unsigned which)
{
	struct iigs_generator *generator = &sound->generators[number];
	struct iigs_doc *doc = sound->doc;
	if (!generator->left && !(generator->next && open_wave(sound, generator)))
		generator->left = 0;
	unsigned size = (unsigned)PAGE << generator->size, filled = 0;
	/* The two buffers are one after the other. The chip takes the bits of the address below the size from its accumulator. */
	unsigned start = ((((unsigned)generator->page << 8) & ~(size - 1)) + which * size) & (SOUND_MEMORY - 1);
	while (filled < size && generator->left) {
		uint8_t *to = doc->ram + start + filled;
		if (!iigs_guest_read(sound->memory, generator->from, to, PAGE)) {
			generator->left = 0;
			break;
		}
		const uint8_t *zero = memchr(to, 0, PAGE);
		generator->from += PAGE;
		generator->left = zero ? 0 : generator->left - PAGE;
		filled += zero ? (unsigned)(zero - to) : PAGE;
		if (zero)
			break;
	}
	if (filled < size)
		doc->ram[start + filled] = 0;
	generator->ends = !generator->left && !generator->next;
	generator->last = (uint8_t)which;
	unsigned i = 2 * number + which;
	/* The last buffer does not start the other oscillator again. */
	unsigned mode = generator->ends ? IIGS_DOC_ONE_SHOT : IIGS_DOC_SWAP;
	iigs_doc_set(doc, IIGS_DOC_CONTROL + i, (uint8_t)((unsigned)generator->channel << 4 | IIGS_DOC_WITH_INTERRUPT | mode | IIGS_DOC_HALT));
	iigs_doc_set(doc, IIGS_DOC_LOW + i, (uint8_t)generator->frequency);
	iigs_doc_set(doc, IIGS_DOC_HIGH + i, (uint8_t)(generator->frequency >> 8));
	iigs_doc_set(doc, IIGS_DOC_VOLUME + i, generator->volume);
	iigs_doc_set(doc, IIGS_DOC_POINTER + i, (uint8_t)(start >> 8));
	iigs_doc_set(doc, IIGS_DOC_SIZE + i, (uint8_t)(generator->size << 3 | generator->size));
}

/* The interrupts of the chip: a buffer is played. */
static void refill(struct iigs_sound *sound)
{
	struct iigs_doc *doc = sound->doc;
	for (unsigned number = 0; number < IIGS_GENERATORS; ++number) {
		struct iigs_generator *generator = &sound->generators[number];
		for (unsigned bit; generator->playing && doc->interrupts & (bit = UINT32_C(1) << (2 * number + generator->turn));) {
			unsigned which = generator->turn;
			doc->interrupts &= ~bit;
			generator->turn ^= 1;
			if (!generator->ends) {
				fill(sound, number, which);
			} else if (generator->last == which) {
				iigs_generator_halt(sound, number);
				iigs_generator_control(sound, number, 0, NULL);
			}
		}
	}
}

void iigs_sound_render(struct iigs_sound *sound, int16_t *samples, size_t count)
{
	struct iigs_doc *doc = sound->doc;
	for (size_t i = 0; i < count; ++i) {
		/* 0.4 Hz is 2 in 5 seconds. */
		sound->elapsed += sound->notes_started && !sound->notes_paused ? 2u * sound->rate : 0;
		for (; sound->elapsed >= 5 * IIGS_DOC_RATE; sound->elapsed -= 5 * IIGS_DOC_RATE)
			iigs_notes_update(sound);
		samples[i] = 0;
		if (doc) {
			iigs_doc_render(doc, samples + i, 1);
			if (doc->interrupts)
				refill(sound);
		}
		iigs_speech_mix(sound, samples + i);
	}
}

bool iigs_sound_sounds(const struct iigs_sound *sound)
{
	return sound->speech.playing || (sound->doc && iigs_doc_sounds(sound->doc));
}

bool iigs_sound_used(struct iigs_sound *sound)
{
	bool used = sound->speech.used || (sound->doc && sound->doc->used);
	sound->speech.used = false;
	if (sound->doc)
		sound->doc->used = false;
	return used;
}

static uint16_t start_tools(struct iigs_sound *sound, uint16_t page)
{
	if (sound->started)
		return TWICE;
	if (!sound->doc)
		return NO_CHIP;
	for (unsigned i = 0; i < IIGS_GENERATORS; ++i)
		sound->generators[i] = (struct iigs_generator){0};
	iigs_doc_set(sound->doc, IIGS_DOC_ENABLE, 2 * OSCILLATORS); /* volume 3, page 47-9: 32 is standard */
	sound->page = page;
	sound->started = true;
	for (unsigned i = 0; i < IIGS_GENERATORS; ++i)
		iigs_generator_control(sound, i, 0, NULL);
	return 0;
}

void iigs_sound_close(struct iigs_sound *sound)
{
	iigs_notes_stop(sound);
	for (unsigned i = 0; sound->started && i < IIGS_GENERATORS; ++i)
		iigs_generator_halt(sound, i);
	sound->started = false;
}

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static uint16_t housekeeping(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	switch (function(call)) {
	case 0x02: return start_tools(sound, (uint16_t)call->arguments[0]);
	case 0x06: call->value = sound->started ? 0xffff : 0; return 0;
	}
	iigs_sound_close(sound);
	if (function(call) != 0x03 && sound->doc) { /* SoundBootInit and SoundReset */
		iigs_doc_start(sound->doc);
		if (function(call) == 0x01)
			memset(sound->doc->ram, 0, SOUND_MEMORY);
	}
	return 0;
}

static uint16_t sound_memory(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	uint32_t address = call->arguments[0], start = call->arguments[1], count = call->arguments[2];
	if (!sound->doc)
		return NO_CHIP;
	/* GUESS: the same error for the other address, which has none in the manual */
	if (start + count > SOUND_MEMORY)
		return BAD_RANGE;
	bool done = function(call) == 0x09 ? iigs_guest_read(sound->memory, address, sound->doc->ram + start, count) :
		iigs_guest_write(sound->memory, address, sound->doc->ram + start, count);
	return done ? 0 : BAD_RANGE;
}

static uint8_t user_of(const struct iigs_sound *sound, unsigned number)
{
	const struct iigs_generator *generator = &sound->generators[number];
	if (generator->playing || generator->ready)
		return FREE_FORM;
	if (sound->clock == number + 1)
		return MIDI;
	if (sound->notes_started && number < IIGS_NOTE_GENERATORS && (sound->notes[number].priority || sound->notes[number].on))
		return NOTE;
	return generator->user;
}

static void play(struct iigs_sound *sound, unsigned number)
{
	struct iigs_generator *generator = &sound->generators[number];
	unsigned control = IIGS_DOC_CONTROL + 2 * number;
	generator->ready = false;
	generator->playing = true;
	generator->turn = 0;
	iigs_doc_set(sound->doc, control, sound->doc->reg[control] & (uint8_t)~IIGS_DOC_HALT);
}

/* FFStartSound and FFSetUpSound */
static uint16_t set_up(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	unsigned word = call->arguments[0], number = word >> 8 & 15;
	if (!sound->started)
		return NOT_STARTED;
	if (number >= IIGS_GENERATORS)
		return BAD_GENERATOR;
	if ((word & 15) != FREE_FORM)
		return BAD_MODE;
	/* A sound of this synthesizer is replaced. GUESS: the error for a generator in use is for the other synthesizers. */
	uint8_t user = user_of(sound, number);
	if (user == NOTE || user == MIDI)
		return IN_USE;
	iigs_generator_halt(sound, number);
	struct iigs_generator *generator = &sound->generators[number];
	*generator = (struct iigs_generator){.channel = word >> 12 & 15, .next = call->arguments[1] & 0xffffff, .ready = true};
	fill(sound, number, 0);
	if (!generator->ends)
		fill(sound, number, 1);
	iigs_generator_control(sound, number, FREE_FORM, NULL);
	if (function(call) == 0x0e)
		play(sound, number);
	return 0;
}

static uint16_t play_or_stop(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	for (unsigned i = 0; sound->doc && i < IIGS_GENERATORS; ++i) {
		if (!(call->arguments[0] >> i & 1))
			continue;
		if (function(call) == 0x16) {
			if (sound->generators[i].ready)
				play(sound, i);
			continue;
		}
		if (sound->clock == i + 1)
			continue;
		iigs_generator_halt(sound, i);
		sound->generators[i].user = 0;
		if (i < IIGS_NOTE_GENERATORS)
			sound->notes[i].priority = 0;
		iigs_generator_control(sound, i, 0, NULL);
	}
	return 0;
}

static uint16_t status(struct iigs_invocation *call)
{
	const struct iigs_sound *sound = call->context;
	unsigned number = call->arguments[0];
	/* Volume 3, page 47-2: a generator is active while someone has it, also between two notes. */
	for (unsigned i = 0; function(call) == 0x10 && i < IIGS_GENERATORS; ++i)
		call->value |= (uint32_t)(user_of(sound, i) != 0) << i;
	if (function(call) == 0x10)
		return 0;
	if (number >= IIGS_GENERATORS)
		return BAD_GENERATOR;
	const struct iigs_generator *generator = &sound->generators[number];
	bool note = number < IIGS_NOTE_GENERATORS && sound->notes[number].on;
	if (function(call) == 0x14) {
		call->value = generator->playing || note ? 0 : 0xffff;
		return 0;
	}
	/* GUESS: figure 21-3 has the word like this. The control block itself begins otherwise (volume 3, figure 41-4). */
	uint8_t user = user_of(sound, number);
	call->value = (uint32_t)user << 8 | number;
	if (user == FREE_FORM)
		call->value |= (uint32_t)generator->channel << 4 | (generator->next ? 0 : 0x8000);
	return 0;
}

static uint16_t volume(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	struct iigs_doc *doc = sound->doc;
	bool set = function(call) == 0x0d;
	unsigned number = call->arguments[set];
	if (!doc)
		return 0;
	if (number >= IIGS_GENERATORS) {
		/* "The system volume control uses only the upper nibble." */
		if (set)
			doc->control = (uint8_t)((doc->control & 0xf0u) | (call->arguments[0] >> 4 & FULL));
		else
			call->value = (doc->control & FULL) * 17u;
		return 0;
	}
	if (!set) {
		call->value = doc->reg[IIGS_DOC_VOLUME + 2 * number];
		return 0;
	}
	sound->generators[number].volume = (uint8_t)call->arguments[0];
	iigs_doc_set(doc, IIGS_DOC_VOLUME + 2 * number, (uint8_t)call->arguments[0]);
	iigs_doc_set(doc, IIGS_DOC_VOLUME + 2 * number + 1, (uint8_t)call->arguments[0]);
	return 0;
}

/* SetDOCReg and ReadDOCReg (volume 3, pages 47-19 to 47-22): a word, then six registers for each of the two oscillators */
static uint16_t registers(struct iigs_invocation *call)
{
	static const uint8_t order[] = {IIGS_DOC_LOW, IIGS_DOC_HIGH, IIGS_DOC_VOLUME, IIGS_DOC_POINTER, IIGS_DOC_SIZE, IIGS_DOC_CONTROL};
	static const uint8_t place[] = {0, 1, 2, 3, 5, 4}; /* the control register last: it starts the oscillator */
	struct iigs_sound *sound = call->context;
	bool set = function(call) == 0x17;
	uint32_t address = call->arguments[0];
	uint8_t block[14];
	if (!sound->doc || !iigs_guest_read(sound->memory, address, block, sizeof(block)))
		return 0;
	unsigned word = iigs_read(block, 2), number = word >> 8 & 15;
	for (unsigned i = 0; i < 2; ++i) {
		if (!(word & (i ? 0x4000 : 0x8000)))
			continue;
		for (unsigned j = 0; j < sizeof(order); ++j) {
			uint8_t *byte = &block[2 + 6 * i + place[j]];
			unsigned reg = order[j] + 2 * number + i;
			if (set)
				iigs_doc_set(sound->doc, reg, *byte);
			else
				*byte = sound->doc->reg[reg];
		}
	}
	/* Generator 15 is not one of the synthesizers'. */
	if (number >= IIGS_GENERATORS)
		return set || iigs_guest_write(sound->memory, address, block, sizeof(block)) ? 0 : BAD_RANGE;
	if (set) {
		sound->generators[number].user = word & 15;
		iigs_generator_control(sound, number, word & 15, NULL);
		return 0;
	}
	block[0] = (uint8_t)((block[0] & 0xf0) | user_of(sound, number));
	return iigs_guest_write(sound->memory, address, block, sizeof(block)) ? 0 : BAD_RANGE;
}

/* The low-level routines (volume 2, pages 21-29 to 21-35), which take the registers of the hardware at $E1/C03C. The accumulator has 8 bits
 * and the index registers 16. The chip answers a read with the byte of the one before, so a read is two, and the next access is that of
 * X + 2, as the manual says. */
static uint16_t table_address(struct iigs_invocation *call)
{
	static const uint8_t read_register[] = {
		0xaf, 0x3c, 0xc0, 0xe1, 0x29, 0x0f, 0x09, 0x20, 0x8f, 0x3c, 0xc0, 0xe1, /* keep the volume, select registers, count up */
		0x8a, 0x8f, 0x3e, 0xc0, 0xe1,                                           /* TXA; STA the low byte of the address */
		0xaf, 0x3d, 0xc0, 0xe1, 0xaf, 0x3d, 0xc0, 0xe1, 0x6b,                   /* LDA twice; RTL */
	};
	static const uint8_t write_register[] = {
		0x48, 0xaf, 0x3c, 0xc0, 0xe1, 0x29, 0x0f, 0x09, 0x20, 0x8f, 0x3c, 0xc0, 0xe1, 0x8a, 0x8f, 0x3e, 0xc0, 0xe1,
		0x68, 0x8f, 0x3d, 0xc0, 0xe1, 0x6b, /* PLA; STA; RTL */
	};
	static const uint8_t read_memory[] = {
		0xaf, 0x3c, 0xc0, 0xe1, 0x29, 0x0f, 0x09, 0x60, 0x8f, 0x3c, 0xc0, 0xe1,
		0xda, 0x68, 0x8f, 0x3e, 0xc0, 0xe1, 0x68, 0x8f, 0x3f, 0xc0, 0xe1, /* PHX, and both bytes of the address */
		0xaf, 0x3d, 0xc0, 0xe1, 0xaf, 0x3d, 0xc0, 0xe1, 0x6b,
	};
	static const uint8_t write_memory[] = {
		0x48, 0xaf, 0x3c, 0xc0, 0xe1, 0x29, 0x0f, 0x09, 0x60, 0x8f, 0x3c, 0xc0, 0xe1,
		0xda, 0x68, 0x8f, 0x3e, 0xc0, 0xe1, 0x68, 0x8f, 0x3f, 0xc0, 0xe1, 0x68, 0x8f, 0x3d, 0xc0, 0xe1, 0x6b,
	};
	static const uint8_t read_next[] = {0xaf, 0x3d, 0xc0, 0xe1, 0x6b}, write_next[] = {0x8f, 0x3d, 0xc0, 0xe1, 0x6b};
	static const uint8_t stay[] = {0x48, 0xaf, 0x3c, 0xc0, 0xe1, 0x29, 0xdf, 0x8f, 0x3c, 0xc0, 0xe1, 0x68, 0x6b};
	enum { OSCILLATOR_TABLE = 6, GENERATOR_TABLE, CONTROL_TABLE, ENTRIES = 10, SIZE = 0x140 };
	static const struct {
		const uint8_t *code;
		uint8_t size;
	} routines[ENTRIES] = {
		{read_register, sizeof(read_register)}, {write_register, sizeof(write_register)}, {read_memory, sizeof(read_memory)},
		{write_memory, sizeof(write_memory)}, {read_next, sizeof(read_next)}, {write_next, sizeof(write_next)}, [9] = {stay, sizeof(stay)},
	};
	struct iigs_sound *sound = call->context;
	struct iigs_mm *mm = call->dispatch->mm;
	struct iigs_mm_block block;
	uint8_t bytes[SIZE] = {0};
	/* The block goes with the program that owns it. */
	if (!sound->table || !iigs_mm_info(mm, sound->table, &block) || !block.address || block.size != SIZE) {
		uint16_t error = iigs_mm_allocate(mm, SIZE, call->dispatch->launch.owner, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0, &sound->table);
		if (error || !iigs_mm_info(mm, sound->table, &block)) {
			sound->table = 0;
			return error;
		}
	}
	unsigned at = 4 * ENTRIES;
	for (unsigned i = 0; i < ENTRIES; ++i) {
		iigs_write(bytes + 4 * i, 4, block.address + at);
		if (routines[i].size)
			memcpy(bytes + at, routines[i].code, routines[i].size);
		at += routines[i].size;
		/* GUESS: the tables of the oscillators and the generators have bytes, and that of the control blocks has words, addresses in bank
		 * $00. The manual names them only. */
		for (unsigned n = 0; i == OSCILLATOR_TABLE && n < 16; ++n)
			bytes[at++] = (uint8_t)(2 * n);
		for (unsigned n = 0; i == GENERATOR_TABLE && n < OSCILLATORS; ++n)
			bytes[at++] = (uint8_t)(n / 2);
		for (unsigned n = 0; i == CONTROL_TABLE && n < 16; ++n, at += 2)
			iigs_write(bytes + at, 2, sound->page + 16 * n);
	}
	iigs_guest_write(sound->memory, block.address, bytes, sizeof(bytes));
	call->value = block.address;
	return 0;
}

static const iigs_handler sound_functions[] = {
	[0x01] = housekeeping, [0x02] = housekeeping, [0x03] = housekeeping, [0x05] = housekeeping, [0x06] = housekeeping,
	[0x09] = sound_memory, [0x0a] = sound_memory, [0x0b] = table_address, [0x0c] = volume, [0x0d] = volume, [0x0e] = set_up,
	[0x0f] = play_or_stop, [0x10] = status, [0x11] = status, [0x14] = status, [0x15] = set_up, [0x16] = play_or_stop, [0x17] = registers,
	[0x18] = registers,
};
static const struct iigs_handler_table sound_handlers = IIGS_HANDLER_TABLE(sound_functions);

/* What the Note Sequencer and the MIDI Tool Set need */

static bool sound_active(void *context)
{
	return ((const struct iigs_sound *)context)->started;
}

static uint16_t start_both(void *context, uint16_t page, uint16_t rate)
{
	struct iigs_sound *sound = context;
	uint16_t error = start_tools(sound, page);
	if (error)
		return error;
	error = iigs_notes_start(sound, rate, 0);
	if (error)
		iigs_sound_close(sound);
	return error;
}

static uint16_t stop_both(void *context)
{
	struct iigs_sound *sound = context;
	uint16_t error = !sound->started ? NOT_STARTED : !sound->notes_started ? NO_SYNTHESIZER : 0;
	iigs_sound_close(sound);
	return error;
}

static void interrupts(void *context, bool enabled)
{
	((struct iigs_sound *)context)->notes_paused = !enabled;
}

bool iigs_sound_register(struct iigs_sound *sound, struct iigs_dispatch *dispatch)
{
	sound->dispatch = dispatch;
	sound->audio->synthesizer = (struct iigs_synthesizer){
		.context = sound, .sound_active = sound_active, .start = start_both, .stop = stop_both, .interrupts = interrupts,
		.note_on = iigs_notes_play, .note_off = iigs_notes_release, .note_control = iigs_notes_control,
		.reserve_clock = iigs_notes_reserve_clock, .release_clock = iigs_notes_release_clock,
	};
	/* The versions of System 6.0.1 (IIgs Technical Note 100) */
	return iigs_dispatch_register(dispatch, 0x08, (struct iigs_toolset){.version = 0x0303, .handlers = &sound_handlers, .context = sound}) &&
		iigs_dispatch_register(dispatch, 0x19, (struct iigs_toolset){.version = 0x0104, .handlers = &iigs_note_handlers, .context = sound}) &&
		iigs_speech_register(sound, dispatch);
}
