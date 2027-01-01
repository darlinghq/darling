// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Note Sequencer (Toolbox Reference 3, chapter 40): it plays phrases of patterns of items of 32 bits, from the interrupts of the Note
// Synthesizer or step by step.

#include "iigs_audio.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>

enum {
	NO_ROOM = 0x1a00, BAD_ITEM, TOO_DEEP, STARTED, NO_NOTE, NOT_STARTED, BAD_INSTRUMENT, /* table 40-1 */
	BAD_SOUND_PAGE = 0x0810, NO_SOUND = 0x0812, NO_GENERATOR = 0x1921, NO_MIDI_TOOLS = 0x2004,
};
enum { DEEPEST = 12, TRACKS = 16, NOTES = 32, ITEMS_AT_ONCE = 256 };
enum { STEP_MODE = 1, WITH_MIDI = 0x8000 };       /* the mode of SeqStartUp */
enum { NO_INTERNAL_VOICE = 0x8000 };              /* in the index of an instrument */
#define NO_VOICE UINT32_MAX
#define DONE UINT32_MAX /* the end of a phrase or of a pattern */

/* A phrase or a pattern: the first entry after the header, the end of its block, and the entry to read next */
struct list {
	uint32_t body, end, next;
};

struct track {
	uint16_t flags, priority, instrument;
	uint8_t bend;
	int depth;
};

struct note {
	bool active, midi;
	bool direct; /* by midiNoteOn, which has a channel and no track */
	uint32_t voice;
	uint16_t duration; /* in ticks; 0 until a command ends it */
	uint8_t pitch, track, channel;
};

struct iigs_sequencer {
	struct list phrases[DEEPEST + 1], pattern;
	struct track tracks[TRACKS];
	struct note notes[NOTES];
	uint32_t base, end; /* of the block with the sequence */
	uint32_t instruments, error_handler, completion, exclusive;
	uint16_t page, mode, increment, interrupts, timer, pause, phrase_item, pattern_item;
	uint8_t bank, level;
	bool active, relative, enabled, in_pattern;
	bool holds;           /* the pause is a delay, in which no note ends */
	bool has_exclusive;
	bool in_routine;      /* the sequence goes on when a routine of the program has returned */
};

static bool read_long(const struct iigs_audio *audio, uint32_t address, uint32_t end, uint32_t *value)
{
	uint8_t bytes[4];
	if (address > end || end - address < sizeof(bytes) || !iigs_guest_read(audio->memory, address, bytes, sizeof(bytes)))
		return false;
	*value = iigs_read(bytes, sizeof(bytes));
	return true;
}

/* What a handle refers to. The handle is any address with a pointer: sequences often are parts of a program. */
static bool dereference(const struct iigs_audio *audio, uint32_t handle, uint32_t *base, uint32_t *end)
{
	if (!handle || !read_long(audio, handle, IIGS_RAM_SIZE, base) || !*base || *base >= IIGS_RAM_SIZE)
		return false;
	*end = iigs_audio_block_end(audio, *base);
	return *end > *base;
}

static bool instrument_table(const struct iigs_audio *audio, uint32_t handle, uint32_t *base, uint32_t *end, uint32_t *count)
{
	uint8_t bytes[2];
	if (!dereference(audio, handle, base, end) || *end - *base < sizeof(bytes) || !iigs_guest_read(audio->memory, *base, bytes, sizeof(bytes)))
		return false;
	*count = iigs_read(bytes, sizeof(bytes));
	return *count <= (*end - *base - sizeof(bytes)) / 4;
}

static bool instrument(const struct iigs_audio *audio, unsigned index, uint32_t *pointer)
{
	uint32_t base, end, count;
	return instrument_table(audio, audio->sequencer->instruments, &base, &end, &count) && index < count &&
		read_long(audio, base + 2 + index * 4, end, pointer) && *pointer && *pointer < IIGS_RAM_SIZE;
}

static bool on_midi(const struct iigs_sequencer *sequencer, const struct track *track)
{
	return sequencer->mode & track->flags & WITH_MIDI;
}

static uint16_t message(struct iigs_audio *audio, unsigned status, unsigned first, unsigned second, unsigned size)
{
	const uint8_t bytes[] = {(uint8_t)status, first & 127, second & 127};
	return iigs_midi_send(audio, status >= 0xf8 ? UINT32_MAX : 0, bytes, size); /* a negative time is for the real-time commands */
}

static void end_note(struct iigs_audio *audio, struct note *note)
{
	const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
	if (note->voice != NO_VOICE && synthesizer->note_off)
		synthesizer->note_off(synthesizer->context, note->voice, note->pitch);
	note->voice = NO_VOICE;
	/* When there is no room for the MIDI command, the next tick tries again. */
	note->active = note->midi && iigs_midi_output_ready(audio) == 0 && message(audio, 0x80u | note->channel, note->pitch, 0, 3);
	note->duration = 1;
}

static void all_notes_off(struct iigs_audio *audio)
{
	for (unsigned i = 0; i < NOTES; ++i) {
		if (audio->sequencer->notes[i].active)
			end_note(audio, &audio->sequencer->notes[i]);
	}
}

/* The note that sounds, or else a free place, or NULL */
static struct note *find_note(struct iigs_sequencer *sequencer, unsigned track, unsigned pitch, bool direct)
{
	struct note *room = NULL;
	for (unsigned i = 0; i < NOTES; ++i) {
		struct note *note = &sequencer->notes[i];
		if (note->active && note->pitch == pitch && note->track == track && note->direct == direct)
			return note;
		if (!note->active && !room)
			room = note;
	}
	return room;
}

static uint16_t play_note(struct iigs_audio *audio, unsigned number, unsigned pitch, unsigned volume, unsigned duration)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
	const struct track *track = &sequencer->tracks[number];
	struct note *note = find_note(sequencer, number, pitch, false);
	if (note && note->active)
		end_note(audio, note);
	else if (!volume)
		return NO_NOTE;
	if (!volume)
		return 0;
	if (!note || note->active)
		return NO_ROOM;
	struct note next = {
		.voice = NO_VOICE, .midi = on_midi(sequencer, track), .duration = (uint16_t)duration, .pitch = (uint8_t)pitch, .track = (uint8_t)number,
		.channel = track->flags >> 8 & 15,
	};
	if (!(track->instrument & NO_INTERNAL_VOICE)) {
		uint32_t pointer;
		if (!instrument(audio, track->instrument, &pointer))
			return BAD_INSTRUMENT;
		if (!synthesizer->note_on)
			return NO_GENERATOR;
		uint16_t error = synthesizer->note_on(synthesizer->context, track->priority, pitch, volume, pointer, track->bend, track->depth,
			&next.voice);
		if (error)
			return error;
		/* The generator may have been that of another note of ours. */
		for (unsigned i = 0; i < NOTES; ++i) {
			struct note *other = &sequencer->notes[i];
			if (other->active && other->voice != NO_VOICE && (other->voice & 0xff) == (next.voice & 0xff)) {
				other->voice = NO_VOICE;
				other->active = other->midi;
			}
		}
	}
	uint16_t error = next.midi ? message(audio, 0x90u | next.channel, pitch, volume, 3) : 0;
	next.active = next.voice != NO_VOICE || (next.midi && !error);
	next.midi &= !error;
	*note = next;
	return error;
}

/* midiNoteOn and midiNoteOff. The notes are kept so that turnNotesOff can end them. */
static uint16_t direct_note(struct iigs_audio *audio, unsigned channel, unsigned pitch, unsigned velocity, bool on)
{
	struct note *note = find_note(audio->sequencer, channel, pitch, true);
	if (on && !note)
		return NO_ROOM;
	uint16_t error = message(audio, (on ? 0x90u : 0x80u) | channel, pitch, velocity, 3);
	if (note && !error)
		*note = (struct note){
			.active = on && velocity, .midi = true, .direct = true, .voice = NO_VOICE, .pitch = (uint8_t)pitch, .track = (uint8_t)channel,
			.channel = (uint8_t)channel,
		};
	return error;
}

static void queue(struct iigs_audio *audio, uint32_t address, uint16_t a)
{
	const struct iigs_sequencer *sequencer = audio->sequencer;
	iigs_audio_queue(audio, (struct iigs_audio_routine){.address = address, .page = sequencer->page, .bank = sequencer->bank, .a = a});
}

/* The sequence is over. Notes that have a duration still end when it is up; the others go on until the program turns them off, as the
 * description of StopSeq says. */
static uint16_t finish(struct iigs_audio *audio, uint16_t error)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	sequencer->active = sequencer->in_routine = false;
	if (error)
		queue(audio, sequencer->error_handler, error);
	queue(audio, sequencer->completion, 0);
	return error;
}

static uint16_t jump(struct iigs_sequencer *sequencer, int index)
{
	/* GUESS: item 0 is the first one after the header. */
	if (index < 0 || (uint32_t)index >= (sequencer->pattern.end - sequencer->pattern.body) / 4)
		return BAD_ITEM;
	sequencer->pattern.next = sequencer->pattern.body + 4 * (uint32_t)index;
	return 0;
}

enum {
	PITCH_BEND, TEMPO, NOTES_OFF, JUMP, VIBRATO, PROGRAM, SET_REGISTER, IF_GO, INCREMENT_REGISTER,
	DECREMENT_REGISTER, /* GUESS: page 40-18 has no number for it, and 9 is the one that is missing in the series */
	MIDI_NOTE_OFF, MIDI_NOTE_ON, MIDI_KEY_PRESSURE,
	MIDI_CONTROL,       /* GUESS: likewise, page 40-21, and 13 */
	MIDI_PROGRAM, MIDI_CHANNEL_PRESSURE, MIDI_PITCH_BEND, MIDI_CHANNEL_MODE, MIDI_EXCLUSIVE, MIDI_COMMON, MIDI_REAL_TIME,
	MIDI_EXCLUSIVE_BANK, CALL_ROUTINE = 30,
};

/* The registers are bytes 2 to 9 of the direct page (page 40-17), where the program can see them. */
static uint16_t register_command(struct iigs_audio *audio, unsigned command, unsigned first, unsigned second)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	uint32_t address = sequencer->page + 2u + (first & 7);
	uint8_t value;
	if (!iigs_guest_read(audio->memory, address, &value, 1))
		return BAD_ITEM;
	switch (command) {
	case SET_REGISTER: value = (uint8_t)((value & 0xf0) | first >> 3); break;
	case INCREMENT_REGISTER: ++value; break;
	case DECREMENT_REGISTER: --value; break;
	case IF_GO: return (value & 15u) == first >> 3 ? jump(sequencer, sequencer->pattern_item + (int8_t)second) : 0;
	}
	return iigs_guest_write(audio->memory, address, &value, 1) ? 0 : BAD_ITEM;
}

static uint16_t midi_command(struct iigs_audio *audio, unsigned command, unsigned first, unsigned low, unsigned high)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	unsigned channel = first & 15, count = first >> 3 & 3;
	uint32_t written;
	uint16_t error;
	if (!(sequencer->mode & WITH_MIDI))
		return 0;
	switch (command) {
	case MIDI_NOTE_OFF: case MIDI_NOTE_ON: return direct_note(audio, channel, low & 127, high & 127, command == MIDI_NOTE_ON);
	case MIDI_KEY_PRESSURE: return message(audio, 0xa0 | channel, low, high, 3);
	case MIDI_CONTROL: case MIDI_CHANNEL_MODE: return message(audio, 0xb0 | channel, low, high, 3);
	case MIDI_PROGRAM: return message(audio, 0xc0 | channel, low, 0, 2);
	case MIDI_CHANNEL_PRESSURE: return message(audio, 0xd0 | channel, low, 0, 2);
	case MIDI_PITCH_BEND: return message(audio, 0xe0 | channel, low, high, 3);
	case MIDI_COMMON: return count == 3 || !(first & 7) ? BAD_ITEM : message(audio, 0xf0 | (first & 7), low, high, count + 1);
	case MIDI_REAL_TIME: return message(audio, 0xf8 | (low & 7), 0, 0, 1);
	case MIDI_EXCLUSIVE_BANK:
		sequencer->exclusive = (low | high << 8) << 16;
		sequencer->has_exclusive = true;
		return 0;
	case MIDI_EXCLUSIVE:
		if (!sequencer->has_exclusive)
			return BAD_ITEM;
		sequencer->has_exclusive = false;
		error = iigs_midi_send_packet(audio, sequencer->exclusive | low | high << 8, &written);
		return error ? error : written ? 0 : NO_ROOM;
	}
	return BAD_ITEM;
}

static uint16_t change_sound(struct iigs_audio *audio, unsigned number, bool vibrato, uint32_t value)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
	struct track *track = &sequencer->tracks[number];
	if (vibrato)
		track->depth = (int)value;
	else
		track->bend = (uint8_t)value;
	for (unsigned i = 0; synthesizer->note_control && i < NOTES; ++i) {
		const struct note *note = &sequencer->notes[i];
		if (note->active && !note->direct && note->voice != NO_VOICE && note->track == number)
			synthesizer->note_control(synthesizer->context, note->voice, track->bend, track->depth);
	}
	return 0;
}

static uint16_t control_command(struct iigs_audio *audio, uint32_t item)
{
	enum { BOTH, INTERNAL, EXTERNAL }; /* the reserved bits of three commands */
	struct iigs_sequencer *sequencer = audio->sequencer;
	unsigned command = item & 127, first = item >> 8 & 127, second = item >> 16 & 255, where = item >> 24 & 7, number = item >> 27 & 15;
	struct track *track = &sequencer->tracks[number];
	unsigned channel = track->flags >> 8 & 15;
	bool midi = on_midi(sequencer, track) && where != INTERNAL;
	uint32_t pointer;
	switch (command) {
	case PITCH_BEND: case VIBRATO: case PROGRAM:
		if (where > EXTERNAL || (command == VIBRATO && where == EXTERNAL))
			return BAD_ITEM;
		if (where != EXTERNAL && command == PROGRAM) {
			if (!instrument(audio, first, &pointer))
				return BAD_INSTRUMENT;
			track->instrument = (uint16_t)((track->instrument & NO_INTERNAL_VOICE) | first);
		} else if (where != EXTERNAL) {
			change_sound(audio, number, command == VIBRATO, first);
		}
		if (!midi)
			return 0;
		return command == PITCH_BEND ? message(audio, 0xe0 | channel, 0, first, 3) :
			command == VIBRATO ? message(audio, 0xb0 | channel, second, first, 3) : message(audio, 0xc0 | channel, second, 0, 2);
	case TEMPO:
		sequencer->increment = (uint16_t)first;
		sequencer->interrupts = 0;
		return 0;
	case NOTES_OFF: all_notes_off(audio); return 0;
	case JUMP: return jump(sequencer, (int)(first << 8 | second));
	case SET_REGISTER: case IF_GO: case INCREMENT_REGISTER: case DECREMENT_REGISTER: return register_command(audio, command, first, second);
	case CALL_ROUTINE:
		pointer = item >> 16 | (uint32_t)sequencer->bank << 16;
		if (!iigs_tool_target(audio->memory, pointer))
			return BAD_ITEM;
		queue(audio, pointer, 0);
		sequencer->in_routine = true;
		return 0;
	}
	return midi_command(audio, command, first, second, item >> 24);
}

static uint16_t play_item(struct iigs_audio *audio, uint32_t item)
{
	const uint32_t DELAY = 0x80000000u, NOTE = 0x8000, CHORD = 0x80;
	struct iigs_sequencer *sequencer = audio->sequencer;
	uint16_t error = 0;
	if (item & NOTE) {
		unsigned pitch = item >> 8 & 127, duration = item >> 16 & 2047;
		if (pitch)
			error = play_note(audio, item >> 27 & 15, pitch, item & 127, duration);
		/* During a delay no note ends; during a filler note the others do (page 40-10).
		 * GUESS: a filler note takes its time without the delay bit too. In the sample on page 40-59 the patterns only then have the
		 * same length. */
		if (item & DELAY || !pitch) {
			sequencer->pause = (uint16_t)duration;
			sequencer->holds = pitch != 0;
		}
	} else {
		error = control_command(audio, item);
	}
	/* GUESS: "no delay" to the next item with the chord bit is taken to mean a tick without it. */
	if (!(item & CHORD) && !sequencer->pause)
		sequencer->pause = 1;
	return error;
}

/* An entry of a phrase: a pattern or another phrase. The top phrase is on level 0. */
static uint16_t enter_list(struct iigs_audio *audio, uint32_t entry, uint32_t target)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	struct list *phrase = &sequencer->phrases[sequencer->level];
	uint32_t kind, end = sequencer->end;
	if (sequencer->relative) {
		/* GUESS: from what the handle refers to, as page 40-55 says. The sample on page 40-58 counts from the handle, which is before it. */
		if (target >= sequencer->end - sequencer->base)
			return BAD_ITEM;
		target += sequencer->base;
	} else if (target < sequencer->base || target >= sequencer->end) {
		if (!target || target >= IIGS_RAM_SIZE)
			return BAD_ITEM;
		end = iigs_audio_block_end(audio, target);
	}
	if (!read_long(audio, target, end, &kind) || kind > 1)
		return BAD_ITEM;
	const struct list next = {.body = target + 4, .end = end, .next = target + 4};
	if (!kind) {
		sequencer->pattern = next;
		sequencer->in_pattern = true;
		sequencer->phrase_item = (uint16_t)((entry - phrase->body) / 4);
		sequencer->pattern_item = 0;
		return 0;
	}
	if (sequencer->level == DEEPEST)
		return TOO_DEEP;
	sequencer->phrases[++sequencer->level] = next;
	return 0;
}

/* Play until something takes time. A sequence that jumps in a circle goes on with the next tick. */
static uint16_t interpret(struct iigs_audio *audio)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	for (unsigned i = 0; i < ITEMS_AT_ONCE && sequencer->active && !sequencer->pause && !sequencer->in_routine; ++i) {
		if (!sequencer->increment && !(sequencer->mode & STEP_MODE))
			break;
		struct list *list = sequencer->in_pattern ? &sequencer->pattern : &sequencer->phrases[sequencer->level];
		uint32_t entry = list->next, word;
		uint16_t error = 0;
		if (!read_long(audio, entry, list->end, &word))
			return finish(audio, BAD_ITEM);
		list->next += 4;
		if (word == DONE) {
			if (sequencer->in_pattern)
				sequencer->in_pattern = false;
			else if (sequencer->level)
				--sequencer->level;
			else
				return finish(audio, 0);
		} else if (sequencer->in_pattern) {
			sequencer->pattern_item = (uint16_t)((entry - list->body) / 4);
			error = play_item(audio, word);
		} else {
			error = enter_list(audio, entry, word);
		}
		if (error)
			return finish(audio, error);
	}
	return 0;
}

uint16_t iigs_sequencer_continue(struct iigs_audio *audio)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	/* The routine can have stopped the sequence, or shut the tool set down. Others may still wait before it. */
	if (!sequencer || !sequencer->in_routine || audio->waiting)
		return 0;
	sequencer->in_routine = false;
	return interpret(audio);
}

static uint16_t tick(struct iigs_audio *audio)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	bool ends = !sequencer->active || !sequencer->holds || sequencer->pause <= 1;
	for (unsigned i = 0; i < NOTES; ++i) {
		struct note *note = &sequencer->notes[i];
		if (!note->active || !note->duration || (note->duration == 1 && !ends))
			continue;
		if (!--note->duration)
			end_note(audio, note);
	}
	if (!sequencer->active)
		return 0;
	++sequencer->timer;
	if (sequencer->pause && --sequencer->pause)
		return 0;
	sequencer->holds = false;
	return interpret(audio);
}

void iigs_sequencer_interrupt(struct iigs_audio *audio)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	if (!sequencer || !sequencer->enabled || sequencer->mode & STEP_MODE || !sequencer->increment)
		return;
	if (++sequencer->interrupts >= sequencer->increment) {
		sequencer->interrupts = 0;
		tick(audio);
	}
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_audio *audio = call->context;
	const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
	uint16_t page = (uint16_t)call->arguments[0], mode = (uint16_t)call->arguments[1];
	enum { PAGES = 768 };
	if (audio->sequencer)
		return STARTED;
	/* GUESS: the error of the Sound Tool Set for pages that cannot be right */
	if (!page || page % 256 || !iigs_guest_range(audio->memory, page, PAGES, true) || page + PAGES > 0x10000)
		return BAD_SOUND_PAGE;
	if (mode & WITH_MIDI && !audio->midi)
		return NO_MIDI_TOOLS;
	uint16_t error = synthesizer->start ? synthesizer->start(synthesizer->context, page, (uint16_t)call->arguments[2]) : NO_SOUND;
	if (error)
		return error;
	struct iigs_sequencer *sequencer = calloc(1, sizeof(*sequencer));
	if (!sequencer) {
		if (synthesizer->stop)
			synthesizer->stop(synthesizer->context);
		return IIGS_MM_MEMORY;
	}
	sequencer->mode = mode;
	sequencer->increment = (uint16_t)call->arguments[3];
	sequencer->enabled = true;
	sequencer->page = (uint16_t)(page + 256);
	sequencer->bank = call->cpu->dbr;
	for (unsigned i = 0; i < TRACKS; ++i) {
		sequencer->tracks[i].bend = 64;
		sequencer->tracks[i].depth = -1;
	}
	const uint8_t registers[8] = {0};
	iigs_guest_write(audio->memory, sequencer->page + 2u, registers, sizeof(registers));
	audio->sequencer = sequencer;
	return 0;
}

static uint16_t shut_down(struct iigs_audio *audio)
{
	const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
	if (!audio->sequencer)
		return NOT_STARTED;
	all_notes_off(audio);
	free(audio->sequencer);
	audio->sequencer = NULL;
	return synthesizer->stop ? synthesizer->stop(synthesizer->context) : 0;
}

void iigs_sequencer_close(struct iigs_audio *audio)
{
	shut_down(audio);
}

static uint16_t start_sequence(struct iigs_audio *audio, const uint32_t *arguments, bool relative)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	uint32_t base, end, kind;
	uint16_t error = sequencer->mode & WITH_MIDI ? iigs_midi_output_ready(audio) : 0;
	if (error)
		return error;
	for (unsigned i = 0; i < 2; ++i) {
		if (arguments[i] && !iigs_tool_target(audio->memory, arguments[i]))
			return BAD_ITEM;
	}
	if (!dereference(audio, arguments[2], &base, &end) || !read_long(audio, base, end, &kind) || kind != 1)
		return BAD_ITEM;
	sequencer->error_handler = arguments[0];
	sequencer->completion = arguments[1];
	sequencer->base = base;
	sequencer->end = end;
	sequencer->relative = relative;
	sequencer->active = sequencer->enabled = true; /* page 40-61: the call also starts the interrupts. */
	sequencer->in_pattern = sequencer->holds = sequencer->has_exclusive = sequencer->in_routine = false;
	sequencer->level = 0;
	sequencer->timer = sequencer->pause = sequencer->interrupts = sequencer->phrase_item = sequencer->pattern_item = 0;
	sequencer->phrases[0] = (struct list){.body = base + 4, .end = end, .next = base + 4};
	sequencer->pattern = (struct list){0};
	if (audio->synthesizer.interrupts)
		audio->synthesizer.interrupts(audio->synthesizer.context, true);
	return sequencer->mode & STEP_MODE ? 0 : interpret(audio);
}

static uint16_t stop_sequence(struct iigs_audio *audio, bool next)
{
	struct iigs_sequencer *sequencer = audio->sequencer;
	if (!sequencer->active)
		return 0;
	if (!next || !sequencer->level)
		return finish(audio, 0);
	--sequencer->level;
	sequencer->in_pattern = sequencer->holds = false;
	sequencer->pause = 0;
	return sequencer->mode & STEP_MODE ? 0 : interpret(audio);
}

static uint16_t set_track(struct iigs_audio *audio, const uint32_t *arguments)
{
	uint32_t pointer;
	unsigned number = arguments[2] & 0xff;
	/* GUESS: an instrument that the internal voices do not play need not be in the table. */
	if (number >= TRACKS || (!(arguments[1] & NO_INTERNAL_VOICE) && !instrument(audio, arguments[1], &pointer)))
		return BAD_INSTRUMENT;
	struct track *track = &audio->sequencer->tracks[number];
	track->priority = (uint16_t)arguments[0];
	track->instrument = (uint16_t)arguments[1];
	track->flags = (uint16_t)arguments[2];
	return 0;
}

static void location(struct iigs_invocation *call, const struct iigs_sequencer *sequencer)
{
	uint8_t result[6] = {0};
	iigs_write(result, 2, sequencer->level);
	if (sequencer->pattern.body) { /* page 40-46: the third item is number 3. */
		iigs_write(result + 2, 2, sequencer->pattern_item + 1u);
		iigs_write(result + 4, 2, sequencer->phrase_item + 1u);
	}
	iigs_tool_result(call, result, sizeof(result));
}

uint16_t iigs_sequencer_call(struct iigs_invocation *call)
{
	struct iigs_audio *audio = call->context;
	struct iigs_sequencer *sequencer = audio->sequencer;
	const uint32_t *arguments = call->arguments;
	uint32_t base, end, count;
	unsigned function = call->report->number >> 8;
	switch (function) {
	case 0x01: case 0x05: iigs_sequencer_close(audio); return 0;
	case 0x02: return start_up(call);
	case 0x03: return shut_down(audio);
	case 0x06: call->value = sequencer ? 0xffff : 0; return 0;
	}
	if (!sequencer)
		return NOT_STARTED;
	switch (function) {
	case 0x0a: call->value = sequencer->increment; /* fall through */
	case 0x09:
		sequencer->increment = function == 0x09 ? (uint16_t)arguments[0] : 0;
		sequencer->interrupts = 0;
		return 0;
	case 0x0b: call->value = sequencer->timer; return 0;
	case 0x0c: location(call, sequencer); return 0;
	case 0x0d: all_notes_off(audio); return 0;
	case 0x0e: return set_track(audio, arguments);
	case 0x0f: case 0x15: return iigs_audio_answer(call, start_sequence(audio, arguments, function == 0x15));
	case 0x10: return iigs_audio_answer(call, tick(audio));
	case 0x11: return iigs_audio_answer(call, stop_sequence(audio, arguments[0]));
	case 0x12:
		/* GUESS: the call has no errors, but a table that cannot be right gets the one for instruments. */
		if (arguments[0] && !instrument_table(audio, arguments[0], &base, &end, &count))
			return BAD_INSTRUMENT;
		sequencer->instruments = arguments[0];
		return 0;
	case 0x13: case 0x14:
		sequencer->enabled = function == 0x13;
		if (audio->synthesizer.interrupts)
			audio->synthesizer.interrupts(audio->synthesizer.context, sequencer->enabled);
		return 0;
	}
	return 0;
}
