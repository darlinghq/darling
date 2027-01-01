// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Note Synthesizer (Toolbox Reference 3, chapter 41): notes with an envelope, vibrato and bend, each on a pair of oscillators

#include "iigs_sound.h"
#include "iigs_tools_internal.h"

#include <math.h>

enum { TWICE = 0x1901, NO_SOUND_TOOLS, NONE_LEFT = 0x1921, BAD_GENERATOR, NOT_STARTED, IS_ON, BAD_INSTRUMENT = 0x1a06 };
enum { LOCKED = 128, HEAD = 32, WAVE = 6, FULL = 127, NO_BEND = 64, USUAL_RATE = 500, NOTE = 2, MIDI = 4 };

static void halt(struct iigs_sound *sound, unsigned number)
{
	iigs_generator_halt(sound, number);
	iigs_generator_control(sound, number, sound->notes[number].priority ? NOTE : 0, NULL);
}

static void set_tone(struct iigs_sound *sound, unsigned number)
{
	struct iigs_note *note = &sound->notes[number];
	/* Page 41-8: a program changes the bend, and with it the vibrato, of a note that sounds in the control block. */
	uint8_t knobs[2];
	if (iigs_guest_read(sound->memory, sound->page + 16 * number + 4, knobs, sizeof(knobs))) {
		note->bend = knobs[0] & FULL;
		note->depth = knobs[1] & FULL;
	}
	/* A triangle. GUESS: a depth of 127 is a semitone up and down, and the speed is the step in a wave of 1024 updates. */
	double at = (note->swing & 0xffff) / 65536.0, wave = at < 0.5 ? 4 * at - 1 : 3 - 4 * at;
	/* Page 41-8: at 127 the bend is the whole range. 64 is none, so the way down is one step longer. */
	int wheel = note->bend - NO_BEND;
	double semitones = note->range * wheel / (wheel < 0 ? 64.0 : 63.0) + wave * note->depth / 127.0;
	double bend = pow(2, semitones / 12);
	/* 16 steps are 6 decibels, of the note and of the envelope alike. */
	int loud = (note->level >> 8) + note->volume - 2 * FULL;
	uint8_t volume = (uint8_t)lround(255 * pow(2, loud / 16.0));
	for (unsigned i = 0; i < 2; ++i) {
		double tone = note->tone[i] * bend;
		uint16_t value = tone > UINT16_MAX ? UINT16_MAX : (uint16_t)tone;
		unsigned oscillator = 2 * number + i;
		iigs_doc_set(sound->doc, IIGS_DOC_LOW + oscillator, (uint8_t)value);
		iigs_doc_set(sound->doc, IIGS_DOC_HIGH + oscillator, (uint8_t)(value >> 8));
		iigs_doc_set(sound->doc, IIGS_DOC_VOLUME + oscillator, volume);
	}
}

/* Chapter 47, page 47-7: the sequencer comes before the other routines, and those before the notes. */
void iigs_notes_update(struct iigs_sound *sound)
{
	iigs_sequencer_interrupt(sound->audio);
	/* An interrupt that comes while the ones before are not done is lost. GUESS: the routine has registers of 16 bits, which the manuals do
	 * not say. It is code of the program like any that a tool set calls, and one that a compiler makes does not set the widths itself. */
	if (sound->routine && sound->audio->waiting < sizeof(sound->audio->routines) / sizeof(*sound->audio->routines) / 2)
		iigs_audio_queue(sound->audio, (struct iigs_audio_routine){.address = sound->routine});
	for (unsigned i = 0; i < IIGS_NOTE_GENERATORS; ++i) {
		struct iigs_note *note = &sound->notes[i];
		if (!note->on)
			continue;
		int32_t to = note->envelope[note->segment].level << 8, step = note->envelope[note->segment].step;
		if (note->level < to)
			note->level = note->level + step < to ? note->level + step : to;
		else
			note->level = note->level - step > to ? note->level - step : to;
		note->swing += (uint32_t)note->speed << 6;
		/* A segment without a step is the sustain, and lasts until NoteOff. */
		if (note->level == to && (step || note->segment >= note->release)) {
			if (note->segment == IIGS_ENVELOPE - 1 || !to) {
				note->priority = 0;
				halt(sound, i);
				continue;
			}
			++note->segment;
			if (!note->envelope[note->segment].step && note->priority < LOCKED)
				note->priority = note->priority > note->less ? note->priority - note->less : 1;
		}
		set_tone(sound, i);
	}
}

void iigs_notes_stop(struct iigs_sound *sound)
{
	iigs_notes_release_clock(sound);
	for (unsigned i = 0; sound->notes_started && i < IIGS_NOTE_GENERATORS; ++i) {
		bool on = sound->notes[i].on, used = sound->notes[i].priority;
		sound->notes[i].priority = 0;
		if (on || used)
			halt(sound, i);
	}
	sound->notes_started = false;
	sound->routine = 0;
}

uint16_t iigs_notes_start(struct iigs_sound *sound, uint16_t rate, uint32_t routine)
{
	if (sound->notes_started)
		return TWICE;
	if (!sound->started)
		return NO_SOUND_TOOLS;
	for (unsigned i = 0; i < IIGS_NOTE_GENERATORS; ++i)
		sound->notes[i] = (struct iigs_note){0};
	sound->rate = rate ? rate : USUAL_RATE;
	sound->routine = routine;
	sound->elapsed = 0;
	sound->notes_paused = false;
	sound->notes_started = true;
	return 0;
}

/* The first wave of a list that goes up to the note */
static bool pick_wave(const struct iigs_sound *sound, uint32_t list, unsigned count, unsigned semitone, uint8_t wave[WAVE])
{
	for (unsigned i = 0; i < count; ++i) {
		if (!iigs_guest_read(sound->memory, list + i * WAVE, wave, WAVE))
			return false;
		if (wave[0] >= semitone)
			return true;
	}
	return false;
}

static uint16_t note_on(struct iigs_sound *sound, unsigned number, unsigned pitch, unsigned volume, uint32_t instrument, unsigned bend, int depth)
{
	struct iigs_note *note = &sound->notes[number];
	uint8_t head[HEAD], waves[2][WAVE];
	bool there[2];
	if (note->on && note->semitone == (pitch & FULL))
		return IS_ON;
	if (!iigs_guest_read(sound->memory, instrument, head, sizeof(head)))
		return BAD_INSTRUMENT;
	sound->serial += 256;
	struct iigs_note next = {
		.semitone = pitch & FULL, .volume = volume & FULL, .release = head[24] & 7, .less = head[25], .priority = note->priority,
		.range = head[26], .depth = depth < 0 ? head[27] & FULL : (uint8_t)depth, .speed = head[28], .bend = (uint8_t)bend,
		.voice = sound->serial | number,
	};
	for (unsigned i = 0; i < IIGS_ENVELOPE; ++i) {
		next.envelope[i].level = head[3 * i] & FULL;
		next.envelope[i].step = (uint16_t)iigs_read(head + 3 * i + 1, 2);
	}
	/* GUESS: the first step of the envelope belongs to NoteOn, not to the next update. A NoteOff right after NoteOn would leave the note
	 * silent otherwise: its release would begin at a level of zero. */
	int32_t first = next.envelope[0].level << 8;
	next.level = next.envelope[0].step < first ? next.envelope[0].step : first;
	there[0] = pick_wave(sound, instrument + HEAD, head[30], next.semitone, waves[0]);
	there[1] = pick_wave(sound, instrument + HEAD + head[30] * WAVE, head[31], next.semitone, waves[1]);
	iigs_generator_halt(sound, number);
	*note = next;
	for (unsigned i = 0; i < 2; ++i) {
		unsigned oscillator = 2 * number + i;
		if (!there[i])
			continue;
		/* Page 47-11, for a table with one turn of the wave. The last field is a number of semitones with 8 bits of fraction. */
		double hertz = 440 * pow(2, (next.semitone - 69 + (int16_t)iigs_read(waves[i] + 4, 2) / 256.0) / 12);
		note->tone[i] = hertz * (1 << (17 + (waves[i][2] & 7))) / (894886.0 / 34);
		iigs_doc_set(sound->doc, IIGS_DOC_POINTER + oscillator, waves[i][1]);
		iigs_doc_set(sound->doc, IIGS_DOC_SIZE + oscillator, waves[i][2]);
	}
	iigs_generator_control(sound, number, NOTE, note);
	set_tone(sound, number);
	for (unsigned i = 0; i < 2; ++i) {
		if (there[i])
			iigs_doc_set(sound->doc, IIGS_DOC_CONTROL + 2 * number + i, waves[i][3] & (uint8_t)~IIGS_DOC_WITH_INTERRUPT);
	}
	note->on = there[0] || there[1];
	return 0;
}

static uint16_t allocate(struct iigs_sound *sound, unsigned asked, unsigned *generator)
{
	unsigned best = IIGS_NOTE_GENERATORS;
	struct iigs_note *notes = sound->notes;
	for (unsigned i = 0; i < IIGS_NOTE_GENERATORS; ++i) {
		const uint8_t *control = &sound->doc->reg[IIGS_DOC_CONTROL + 2 * i];
		/* A generator of the Free-Form Synthesizer or of the program's own is not to be had. */
		bool other = sound->generators[i].playing || sound->generators[i].ready || sound->generators[i].user >= 8 ||
			(!notes[i].on && !(control[0] & control[1] & IIGS_DOC_HALT));
		if (!other && notes[i].priority < LOCKED && (!notes[i].priority || notes[i].priority < asked) &&
			(best == IIGS_NOTE_GENERATORS || notes[i].priority < notes[best].priority))
			best = i;
	}
	if (best == IIGS_NOTE_GENERATORS)
		return NONE_LEFT;
	notes[best].priority = asked > LOCKED ? LOCKED : asked;
	halt(sound, best);
	*generator = best;
	return 0;
}

static void note_off(struct iigs_sound *sound, unsigned number, unsigned pitch)
{
	struct iigs_note *note = &sound->notes[number];
	if (note->on && note->semitone == pitch && note->segment < note->release) {
		note->segment = note->release;
		if (note->priority < LOCKED)
			note->priority = (note->priority + 1) / 2;
	}
}

uint16_t iigs_notes_play(void *context, unsigned priority, unsigned pitch, unsigned volume, uint32_t instrument, unsigned bend, int depth,
	uint32_t *voice)
{
	struct iigs_sound *sound = context;
	unsigned generator;
	if (!sound->notes_started)
		return NOT_STARTED;
	uint16_t error = allocate(sound, priority, &generator);
	if (error)
		return error;
	error = note_on(sound, generator, pitch, volume, instrument, bend, depth);
	struct iigs_note *note = &sound->notes[generator];
	if (error || !note->on)
		note->priority = 0;
	*voice = error ? 0 : note->voice;
	return error;
}

static struct iigs_note *find_voice(struct iigs_sound *sound, uint32_t voice)
{
	unsigned number = voice & 0xff;
	struct iigs_note *note = number < IIGS_NOTE_GENERATORS ? &sound->notes[number] : NULL;
	return sound->notes_started && note && note->on && note->voice == voice ? note : NULL;
}

void iigs_notes_release(void *context, uint32_t voice, unsigned pitch)
{
	if (find_voice(context, voice))
		note_off(context, voice & 0xff, pitch);
}

void iigs_notes_control(void *context, uint32_t voice, unsigned bend, int depth)
{
	struct iigs_sound *sound = context;
	struct iigs_note *note = find_voice(sound, voice);
	if (!note)
		return;
	note->bend = (uint8_t)bend;
	if (depth >= 0)
		note->depth = (uint8_t)depth;
	iigs_generator_control(sound, voice & 0xff, NOTE, note);
	set_tone(sound, voice & 0xff);
}

/* The clock of the MIDI Tool Set takes a generator and the first page of the sound memory (page 38-34 and IIgs Technical Note 23).
 * GUESS: the page counts up, as a wave that tells the time would; no manual has its bytes. */
uint16_t iigs_notes_reserve_clock(void *context)
{
	struct iigs_sound *sound = context;
	unsigned generator;
	if (!sound->notes_started)
		return NOT_STARTED;
	uint16_t error = allocate(sound, LOCKED, &generator);
	if (error)
		return error;
	sound->clock = (uint8_t)(generator + 1);
	iigs_generator_control(sound, generator, MIDI, NULL);
	for (unsigned i = 0; i < 256; ++i)
		sound->doc->ram[i] = (uint8_t)(i < 255 ? i + 1 : 255);
	return 0;
}

void iigs_notes_release_clock(void *context)
{
	struct iigs_sound *sound = context;
	if (sound->clock) {
		sound->notes[sound->clock - 1].priority = 0;
		iigs_generator_control(sound, sound->clock - 1u, 0, NULL);
	}
	sound->clock = 0;
}

static uint16_t notes_call(struct iigs_invocation *call)
{
	struct iigs_sound *sound = call->context;
	unsigned function = call->report->number >> 8, number = call->arguments[0], generator;
	uint16_t error;
	switch (function) {
	case 0x01: case 0x05: iigs_notes_stop(sound); return 0;
	case 0x02: return iigs_notes_start(sound, (uint16_t)number, call->arguments[1] & 0xffffff);
	case 0x06: call->value = sound->notes_started ? 0xffff : 0; return 0;
	}
	/* GUESS: DeallocGen and NoteOn have this error too. The manual has it for the others, and no error for NoteOff and AllNotesOff. */
	if (!sound->notes_started)
		return function == 0x0c || function == 0x0d ? 0 : NOT_STARTED;
	switch (function) {
	case 0x03: iigs_notes_stop(sound); return 0;
	case 0x09:
		error = allocate(sound, number, &generator);
		if (!error)
			call->value = generator;
		return error;
	case 0x0a: case 0x0b: case 0x0c:
		if (number >= IIGS_NOTE_GENERATORS || number + 1 == sound->clock)
			return function == 0x0c ? 0 : BAD_GENERATOR; /* NoteOff has no errors. */
		if (function == 0x0a) {
			sound->notes[number].priority = 0;
			halt(sound, number);
		} else if (function == 0x0b) {
			error = note_on(sound, number, call->arguments[1], call->arguments[2], call->arguments[3] & 0xffffff, NO_BEND, -1);
			/* GUESS: an instrument that cannot be read is silent, because the call has no error for it. */
			return error == BAD_INSTRUMENT ? 0 : error;
		} else {
			note_off(sound, number, call->arguments[1]);
		}
		return 0;
	case 0x0d:
		for (unsigned i = 0; i < IIGS_NOTE_GENERATORS; ++i) {
			if (i + 1 == sound->clock || !(sound->notes[i].priority || sound->notes[i].on))
				continue;
			sound->notes[i].priority = 0;
			halt(sound, i);
		}
		return 0;
	case 0x0e:
		call->value = sound->rate;
		sound->rate = number ? (uint16_t)number : USUAL_RATE;
		return 0;
	case 0x0f:
		call->value = sound->routine;
		sound->routine = call->arguments[0] & 0xffffff;
		return 0;
	}
	return 0;
}

static const iigs_handler functions[] = {
	[0x01] = notes_call, [0x02] = notes_call, [0x03] = notes_call, [0x05] = notes_call, [0x06] = notes_call, [0x09] = notes_call,
	[0x0a] = notes_call, [0x0b] = notes_call, [0x0c] = notes_call, [0x0d] = notes_call, [0x0e] = notes_call, [0x0f] = notes_call,
};
const struct iigs_handler_table iigs_note_handlers = IIGS_HANDLER_TABLE(functions);
