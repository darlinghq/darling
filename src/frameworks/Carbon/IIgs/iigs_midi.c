// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The MIDI Tool Set (Toolbox Reference 3, chapter 38): packets with times in two buffers, a clock, and the bytes to and from an interface
// of the host

#include "iigs_audio.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum { /* table 38-1 */
	NOT_STARTED = 0x2000, BAD_PACKET, BAD_ARRAY, BUFFER_FULL, NO_TOOLS, OUTPUT_OFF, NO_BUFFER = 0x2007, BAD_DRIVER, BAD_FREQUENCY, CLOCK_WRAPPED,
	NO_DEVICE = 0x200c, NOT_AVAILABLE = 0x2080, NO_CONNECTION = 0x2084, NO_SOUND = 0x0812, NO_SYNTHESIZER = 0x1923,
};
enum {
	HEADER = 6,          /* of a packet: a length that does not count itself, and a time */
	MOST = 32768, LEAST = 32, USUAL = 8192, /* bytes in a buffer */
	USUAL_FREQUENCY = 13160, DELAY_UNIT = 76, /* microseconds */
	PACKETS_AT_ONCE = 256, CHANNELS = 16, PITCHES = 128,
};
/* A clock stands at a time from 0 to this; larger ones are negative. */
#define LATEST INT32_MAX

/* A buffer in the memory of the guest. Where it begins and ends is only known here. */
struct ring {
	uint32_t address, handle; /* the handle if it is ours */
	unsigned size, head, used, peak;
};

enum { REAL_TIME, ERROR, INPUT, OUTPUT, ROUTINES };

struct iigs_midi {
	struct ring in, out;
	uint32_t routines[ROUTINES];
	uint32_t clock, fraction;       /* of a tick, in millionths */
	uint64_t elapsed, next_send;    /* microseconds */
	unsigned frequency, delay, directions;
	uint16_t owner, page, error;    /* the error is for the next MidiReadPacket */
	uint8_t bank;
	bool device, input, output, running, packets_in, packets_out, running_status, exclusive_wanted;
	/* the message that comes in */
	unsigned count, needed;
	uint32_t time;
	uint8_t status_in, status_out;
	bool exclusive, skipping, synchronizing; /* skipping: a message that is not wanted; synchronizing: until its first status byte */
	/* the notes that are on, and those of them, or of all, that miFlushOutput still has to turn off */
	bool notes[CHANNELS * PITCHES], every_note;
	unsigned off_next, off_end;
	uint8_t message[MOST], work[MOST];
};

static bool ring_copy(const struct iigs_audio *audio, const struct ring *ring, unsigned offset, uint8_t *bytes, unsigned count, bool write)
{
	unsigned at = (ring->head + offset) % ring->size, first = count < ring->size - at ? count : ring->size - at;
	if (count > ring->size)
		return false;
	if (write)
		return iigs_guest_write(audio->memory, ring->address + at, bytes, first) &&
			iigs_guest_write(audio->memory, ring->address, bytes + first, count - first);
	return iigs_guest_read(audio->memory, ring->address + at, bytes, first) &&
		iigs_guest_read(audio->memory, ring->address, bytes + first, count - first);
}

static void ring_drop(struct ring *ring, unsigned count)
{
	ring->head = (ring->head + count) % ring->size;
	ring->used -= count;
}

static void ring_empty(struct ring *ring)
{
	ring->head = ring->used = ring->peak = 0;
}

static void ring_release(struct iigs_audio *audio, struct ring *ring)
{
	if (ring->handle)
		iigs_mm_dispose(audio->dispatch->mm, ring->handle);
	*ring = (struct ring){0};
}

/* The size of the first packet with its header, or 0 */
static unsigned ring_first(const struct iigs_audio *audio, const struct ring *ring, uint32_t *time)
{
	uint8_t header[HEADER];
	if (ring->used < HEADER || !ring_copy(audio, ring, 0, header, HEADER, false))
		return 0;
	unsigned size = iigs_read(header, 2) + 2;
	*time = iigs_read(header + 2, 4);
	return size > HEADER && size <= ring->used ? size : 0;
}

/* An urgent packet goes before all others. */
static bool ring_add(const struct iigs_audio *audio, struct ring *ring, uint32_t time, uint8_t *data, unsigned count, bool urgent)
{
	unsigned size = count + HEADER;
	uint8_t header[HEADER];
	struct ring next = *ring;
	if (size > ring->size - ring->used)
		return false;
	if (urgent)
		next.head = (ring->head + ring->size - size) % ring->size;
	iigs_write(header, 2, count + 4);
	iigs_write(header + 2, 4, time);
	unsigned offset = urgent ? 0 : ring->used;
	if (!ring_copy(audio, &next, offset, header, HEADER, true) || !ring_copy(audio, &next, offset + HEADER, data, count, true))
		return false;
	next.used += size;
	if (next.peak < next.used)
		next.peak = next.used;
	*ring = next;
	return true;
}

/* Pages 38-37 and 38-38: a buffer of the program stays where it is and is in one bank. */
static uint16_t set_buffer(struct iigs_audio *audio, struct ring *ring, uint32_t record)
{
	uint8_t bytes[6];
	struct iigs_mm *mm = audio->dispatch->mm;
	struct iigs_mm_block block;
	if (!iigs_guest_read(audio->memory, record, bytes, sizeof(bytes)))
		return BAD_ARRAY;
	struct ring next = {.size = iigs_read(bytes, 2), .address = iigs_read(bytes + 2, 4)};
	if (!next.size)
		next.size = USUAL;
	if (next.size < LEAST || next.size > MOST)
		return BAD_ARRAY;
	if (!next.address) {
		uint16_t error = iigs_mm_allocate(mm, next.size, audio->midi->owner, IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_NO_CROSS, 0, &next.handle);
		if (error)
			return error;
		if (iigs_mm_info(mm, next.handle, &block))
			next.address = block.address;
	}
	if ((next.address & 0xffff) + next.size > 0x10000 || !iigs_guest_range(audio->memory, next.address, next.size, true)) {
		ring_release(audio, &next);
		return BAD_ARRAY;
	}
	ring_release(audio, ring);
	*ring = next;
	return 0;
}

/* The service routines (pages 38-9 to 38-13). The first two get a word on the stack.
 * GUESS: the direct page is the first of the three; the chapter says only that it is one of them. */
static void service(struct iigs_audio *audio, unsigned number, uint16_t word)
{
	const struct iigs_midi *midi = audio->midi;
	iigs_audio_queue(audio, (struct iigs_audio_routine){
		.address = midi->routines[number], .page = midi->page, .bank = midi->bank, .word = word, .has_word = number == REAL_TIME || number == ERROR,
	});
}

static void set_error(struct iigs_audio *audio, uint16_t error)
{
	audio->midi->error = error;
	if (error == CLOCK_WRAPPED || error == NO_CONNECTION)
		service(audio, ERROR, error);
}

static void clear_input(struct iigs_midi *midi)
{
	ring_empty(&midi->in);
	midi->count = midi->error = 0;
	midi->exclusive = midi->skipping = false;
}

static void received(struct iigs_audio *audio, uint32_t time, uint8_t *bytes, unsigned count)
{
	struct ring *ring = &audio->midi->in;
	bool first = !ring->used;
	if (!ring_add(audio, ring, time, bytes, count, false))
		set_error(audio, BUFFER_FULL);
	else if (first)
		service(audio, INPUT, 0);
}

static void received_message(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	if (midi->count)
		received(audio, midi->time, midi->message, midi->count);
	midi->count = 0;
}

/* How many bytes a message has (MIDI 1.0) */
static unsigned message_size(uint8_t status)
{
	if (status < 0xf0)
		return (status & 0xe0) == 0xc0 ? 2 : 3;
	return status == 0xf2 ? 3 : status == 0xf1 || status == 0xf3 ? 2 : 1;
}

/* Page 38-8: up to four bytes as they come */
static void receive_raw(struct iigs_audio *audio, uint8_t byte)
{
	enum { RAW_BYTES = 4 };
	struct iigs_midi *midi = audio->midi;
	if (byte >= 0x80) {
		bool ends = byte == 0xf7 && midi->skipping;
		midi->skipping = byte == 0xf0 && !midi->exclusive_wanted;
		if (ends)
			return;
	}
	if (midi->skipping)
		return;
	if (!midi->count)
		midi->time = midi->clock;
	midi->message[midi->count++] = byte;
	if (midi->count == RAW_BYTES)
		received_message(audio);
}

static void receive_exclusive(struct iigs_audio *audio, uint8_t byte)
{
	struct iigs_midi *midi = audio->midi;
	if (byte >= 0x80) {
		/* It ends with $F7, which some devices leave out (page 38-8). */
		if (!midi->skipping) {
			midi->message[midi->count++] = 0xf7;
			received_message(audio);
		}
		midi->count = 0;
		midi->exclusive = false;
	} else if (!midi->skipping && midi->count + 1 < MOST - HEADER) {
		midi->message[midi->count++] = byte;
	} else if (!midi->skipping) {
		midi->skipping = true;
		set_error(audio, BUFFER_FULL);
	}
}

static void receive(struct iigs_audio *audio, uint8_t byte)
{
	struct iigs_midi *midi = audio->midi;
	if (byte >= 0xf8) { /* a real-time command, which can be in the middle of another message */
		if (midi->routines[REAL_TIME]) {
			service(audio, REAL_TIME, byte);
		} else if (!midi->packets_in) {
			received_message(audio);
			received(audio, midi->clock, &byte, 1);
		}
		return;
	}
	if (midi->synchronizing && byte < 0x80)
		return;
	midi->synchronizing = false;
	if (!midi->packets_in) {
		receive_raw(audio, byte);
		return;
	}
	if (midi->exclusive) {
		receive_exclusive(audio, byte);
		if (byte < 0x80 || byte == 0xf7)
			return;
	}
	if (byte >= 0x80) {
		if (midi->count)
			set_error(audio, BAD_PACKET);
		midi->time = midi->clock;
		midi->message[0] = byte;
		midi->count = 1;
		midi->needed = message_size(byte);
		midi->status_in = byte < 0xf0 ? byte : 0;
		midi->exclusive = byte == 0xf0;
		midi->skipping = midi->exclusive && !midi->exclusive_wanted;
		if (midi->exclusive)
			return;
	} else {
		if (!midi->count) { /* running status */
			if (!midi->status_in) {
				set_error(audio, BAD_PACKET);
				return;
			}
			midi->time = midi->clock;
			midi->message[midi->count++] = midi->status_in;
			midi->needed = message_size(midi->status_in);
		}
		midi->message[midi->count++] = byte;
	}
	if (midi->count == midi->needed)
		received_message(audio);
}

void iigs_midi_input(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	const struct iigs_midi_port *port = &audio->port;
	uint8_t bytes[32];
	unsigned count = sizeof(bytes);
	/* The routines of the program run first, before their list is full. */
	while (midi && midi->input && port->receive && audio->waiting < sizeof(audio->routines) / sizeof(*audio->routines) / 2 && count == sizeof(bytes)) {
		uint16_t error = 0;
		count = port->receive(port->context, bytes, sizeof(bytes), &error);
		if (error)
			set_error(audio, error);
		for (unsigned i = 0; i < count && i < sizeof(bytes); ++i)
			receive(audio, bytes[i]);
	}
	if (midi && !midi->packets_in)
		received_message(audio);
}

static bool valid_packet(const uint8_t *data, unsigned count)
{
	bool exclusive = data[0] == 0xf0;
	if (data[0] < 0x80 || (!exclusive && message_size(data[0]) != count))
		return false;
	/* The sample on page 40-24 has no $F7 at the end of the exclusive message. */
	for (unsigned i = 1; i < count; ++i) {
		if (data[i] >= 0x80 && !(exclusive && data[i] == 0xf7 && i == count - 1))
			return false;
	}
	return true;
}

/* The packet in work. A full buffer is no error: nothing is written then (page 38-51). */
static uint16_t write_packet(struct iigs_audio *audio, uint32_t time, unsigned count, uint32_t *written)
{
	struct iigs_midi *midi = audio->midi;
	if (!midi->out.size)
		return NO_BUFFER;
	if (!count || (midi->packets_out && !valid_packet(midi->work, count)))
		return BAD_PACKET;
	if (ring_add(audio, &midi->out, time, midi->work, count, time > LATEST))
		*written = count + HEADER;
	return 0;
}

uint16_t iigs_midi_send(struct iigs_audio *audio, uint32_t time, const uint8_t *data, unsigned count)
{
	uint32_t written = 0;
	if (!audio->midi)
		return NO_TOOLS;
	memcpy(audio->midi->work, data, count);
	uint16_t error = write_packet(audio, time, count, &written);
	return error ? error : written ? 0 : BUFFER_FULL;
}

/* GUESS: MidiWritePacket has no errors in the manual. A packet that cannot be right gets those that the tool set has for it. */
uint16_t iigs_midi_send_packet(struct iigs_audio *audio, uint32_t address, uint32_t *written)
{
	uint8_t header[HEADER];
	*written = 0;
	if (!audio->midi)
		return NO_TOOLS;
	if (!iigs_guest_read(audio->memory, address, header, HEADER))
		return BAD_ARRAY;
	unsigned length = iigs_read(header, 2);
	if (length <= 4)
		return BAD_PACKET;
	if (length - 4 > MOST - HEADER)
		return 0;
	/* The packet can be one in the buffer itself, so it is copied first. */
	if (!iigs_guest_read(audio->memory, address + HEADER, audio->midi->work, length - 4))
		return BAD_ARRAY;
	return write_packet(audio, iigs_read(header + 2, 4), length - 4, written);
}

static bool send(struct iigs_audio *audio, uint8_t *data, unsigned count)
{
	struct iigs_midi *midi = audio->midi;
	const struct iigs_midi_port *port = &audio->port;
	uint8_t status = midi->status_out, command = data[0] & 0xf0;
	if (midi->packets_out && count == 3 && (command == 0x80 || command == 0x90) && data[1] < PITCHES)
		midi->notes[(data[0] & 15) * PITCHES + data[1]] = command == 0x90 && data[2];
	/* Leave out a status byte that is the same as the last one. Raw data can have several. */
	unsigned length = 0;
	for (unsigned i = 0; i < count; ++i) {
		uint8_t byte = data[i];
		if (byte >= 0x80 && byte < 0xf0) {
			if (midi->running_status && byte == status)
				continue;
			status = byte;
		} else if (byte >= 0xf0 && byte < 0xf8) {
			status = 0;
		}
		data[length++] = byte;
	}
	if (length && (!port->send || !port->send(port->context, data, length))) {
		midi->output = false;
		set_error(audio, NO_CONNECTION);
		return false;
	}
	midi->status_out = status;
	midi->next_send = midi->elapsed + (uint64_t)midi->delay * DELAY_UNIT;
	return true;
}

static bool nothing_to_send(const struct iigs_midi *midi)
{
	return !midi->out.used && midi->off_next == midi->off_end;
}

/* The next packet, or the next note to turn off. False if it has to wait. */
static bool send_next(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	bool late = midi->elapsed >= midi->next_send;
	if (midi->off_next < midi->off_end) {
		unsigned note = midi->off_next;
		if (!midi->every_note && !midi->notes[note]) {
			++midi->off_next;
			return true;
		}
		if (!late)
			return false;
		uint8_t off[] = {(uint8_t)(0x80 | note / PITCHES), (uint8_t)(note % PITCHES), 0};
		++midi->off_next;
		return send(audio, off, sizeof(off));
	}
	uint32_t time;
	unsigned size = ring_first(audio, &midi->out, &time);
	if (!size || !ring_copy(audio, &midi->out, HEADER, midi->work, size - HEADER, false)) {
		/* The program has written into the buffer. */
		ring_empty(&midi->out);
		set_error(audio, BAD_PACKET);
		return false;
	}
	/* Page 38-51: a negative time goes at once. */
	if (time <= LATEST && (time > midi->clock || !late))
		return false;
	ring_drop(&midi->out, size);
	return send(audio, midi->work, size - HEADER);
}

static void send_waiting(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	if (!midi->output || nothing_to_send(midi))
		return;
	for (unsigned i = 0; i < CHANNELS * PITCHES + PACKETS_AT_ONCE && !nothing_to_send(midi) && send_next(audio); ++i)
		;
	if (midi->output && nothing_to_send(midi))
		service(audio, OUTPUT, 0);
}

void iigs_midi_advance(struct iigs_audio *audio, uint32_t microseconds)
{
	struct iigs_midi *midi = audio->midi;
	if (!midi)
		return;
	midi->elapsed += microseconds;
	if (midi->running) {
		uint64_t fraction = (uint64_t)microseconds * midi->frequency + midi->fraction, clock = midi->clock + fraction / 1000000;
		midi->clock = (uint32_t)clock;
		midi->fraction = (uint32_t)(fraction % 1000000);
		if (clock > UINT32_MAX)
			set_error(audio, CLOCK_WRAPPED);
	}
	iigs_midi_input(audio);
	send_waiting(audio);
}

uint16_t iigs_midi_output_ready(const struct iigs_audio *audio)
{
	const struct iigs_midi *midi = audio->midi;
	return !midi ? NO_TOOLS : !midi->out.size ? NO_BUFFER : midi->output ? 0 : NO_TOOLS;
}

static void close_device(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	if (midi->device && audio->port.close)
		audio->port.close(audio->port.context);
	midi->device = midi->input = midi->output = false;
	midi->directions = 0;
}

static void stop_clock(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	if (midi->running && audio->synthesizer.release_clock)
		audio->synthesizer.release_clock(audio->synthesizer.context);
	midi->running = false;
	midi->clock &= ~UINT32_C(0xff);
	midi->fraction = 0;
}

void iigs_midi_close(struct iigs_audio *audio)
{
	if (!audio->midi)
		return;
	close_device(audio);
	stop_clock(audio);
	ring_release(audio, &audio->midi->in);
	ring_release(audio, &audio->midi->out);
	free(audio->midi);
	audio->midi = NULL;
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_audio *audio = call->context;
	uint32_t page = call->arguments[1];
	enum { PAGES = 768 };
	/* GUESS: neither a second start nor pages that cannot be right have an error of their own. */
	if (audio->midi)
		return NOT_STARTED;
	if (!audio->synthesizer.sound_active || !audio->synthesizer.sound_active(audio->synthesizer.context))
		return NO_SOUND;
	if (!page || page % 256 || page + PAGES > 0x10000 || !iigs_guest_range(audio->memory, page, PAGES, true))
		return BAD_ARRAY;
	struct iigs_midi *midi = audio->midi = calloc(1, sizeof(*midi));
	if (!midi)
		return IIGS_MM_MEMORY;
	midi->owner = (uint16_t)call->arguments[0];
	midi->page = (uint16_t)page;
	midi->bank = call->cpu->dbr;
	midi->frequency = USUAL_FREQUENCY;
	midi->packets_in = midi->packets_out = midi->running_status = midi->exclusive_wanted = true;
	return 0;
}

static uint16_t clock_call(struct iigs_audio *audio, unsigned function, uint32_t argument)
{
	struct iigs_midi *midi = audio->midi;
	switch (function) {
	case 0: /* the low byte is that of the generator, and 0 while it stands still */
		if (argument > LATEST)
			return BAD_ARRAY;
		midi->clock = (argument & ~UINT32_C(0xff)) | (midi->running ? midi->clock & 0xff : 0);
		return 0;
	case 1:
		if (!midi->running) {
			const struct iigs_synthesizer *synthesizer = &audio->synthesizer;
			uint16_t error = synthesizer->reserve_clock ? synthesizer->reserve_clock(synthesizer->context) : NO_SYNTHESIZER;
			if (error)
				return error;
			midi->clock |= 1;
			midi->running = true;
		}
		return 0;
	case 2: stop_clock(audio); return 0;
	case 3:
		if (argument > UINT16_MAX)
			return BAD_FREQUENCY;
		midi->frequency = argument ? argument : USUAL_FREQUENCY;
		return 0;
	}
	return BAD_ARRAY; /* GUESS: there is no error for a number that is not a function, here and in the calls below. */
}

/* Page 38-43. The driver is a file with code for an interface card. It is not loaded: the port of the host takes its place. */
static uint16_t device_call(struct iigs_audio *audio, unsigned function, uint32_t record)
{
	enum { SLOTS = 8, LONGEST_PATH = 64 };
	const struct iigs_midi_port *port = &audio->port;
	uint8_t bytes[5];
	if (function == 2) {
		close_device(audio);
		return 0;
	}
	if (function != 1 || !iigs_guest_read(audio->memory, record, bytes, sizeof(bytes)))
		return BAD_DRIVER;
	unsigned slot = iigs_read(bytes, 2), external = iigs_read(bytes + 2, 2);
	if (slot >= SLOTS || external > 1 || bytes[4] > LONGEST_PATH || !iigs_guest_range(audio->memory, record + 5, bytes[4], false))
		return BAD_DRIVER;
	close_device(audio);
	uint16_t error = port->open ? port->open(port->context, slot, external, &audio->midi->directions) : NOT_AVAILABLE;
	audio->midi->device = !error;
	return error;
}

static uint16_t start_transfer(struct iigs_audio *audio, bool output, uint32_t routine)
{
	struct iigs_midi *midi = audio->midi;
	if (!(output ? midi->out.size : midi->in.size))
		return NO_BUFFER;
	if (!midi->device)
		return NO_DEVICE;
	if (!(midi->directions & (output ? IIGS_MIDI_OUT : IIGS_MIDI_IN)))
		return NO_CONNECTION;
	if (routine && !iigs_tool_target(audio->memory, routine))
		return BAD_ARRAY;
	midi->routines[output ? OUTPUT : INPUT] = routine;
	if (!output) {
		if (!midi->input) {
			midi->count = midi->status_in = 0;
			midi->exclusive = midi->skipping = false;
			midi->synchronizing = true;
		}
		midi->input = true;
		if (midi->in.used)
			service(audio, INPUT, 0);
		return 0;
	}
	midi->output = true;
	/* GUESS: a program that starts with an empty buffer is asked for data at once. */
	if (nothing_to_send(midi))
		service(audio, OUTPUT, 0);
	send_waiting(audio);
	return 0;
}

static uint16_t flush_output(struct iigs_audio *audio, unsigned channel, unsigned method)
{
	enum { ALL_CHANNELS = 0x10, AT_ONCE = 0xffff };
	struct iigs_midi *midi = audio->midi;
	if (!midi->out.size)
		return NO_BUFFER;
	if (method == AT_ONCE) {
		ring_empty(&midi->out);
		midi->off_next = midi->off_end = 0;
		return 0;
	}
	if (!midi->output)
		return OUTPUT_OFF;
	if (channel > ALL_CHANNELS || method > 1)
		return BAD_ARRAY;
	ring_empty(&midi->out);
	midi->every_note = method;
	midi->off_next = channel == ALL_CHANNELS ? 0 : channel * PITCHES;
	midi->off_end = channel == ALL_CHANNELS ? CHANNELS * PITCHES : midi->off_next + PITCHES;
	send_waiting(audio);
	return 0;
}

static uint16_t wait_output(struct iigs_audio *audio)
{
	struct iigs_midi *midi = audio->midi;
	uint32_t time;
	if (!midi->out.size)
		return NO_BUFFER;
	send_waiting(audio);
	if (nothing_to_send(midi))
		return 0;
	/* GUESS: "may never return" is not taken literally. When nothing can go out any more, the program gets an error. */
	bool stuck = midi->off_next == midi->off_end && !midi->running && ring_first(audio, &midi->out, &time) && time <= LATEST && time > midi->clock;
	if (!midi->output || stuck)
		return OUTPUT_OFF;
	audio->dispatch->result.stop = IIGS_DISPATCH_MIDI_OUTPUT;
	return 0;
}

static uint16_t control_call(struct iigs_audio *audio, unsigned function, uint32_t argument)
{
	struct iigs_midi *midi = audio->midi;
	uint16_t error;
	uint32_t time;
	switch (function) {
	case 0: case 1:
		if (argument && !iigs_tool_target(audio->memory, argument))
			return BAD_ARRAY;
		midi->routines[function == 0 ? REAL_TIME : ERROR] = argument;
		return 0;
	case 2:
		error = set_buffer(audio, &midi->in, argument);
		if (!error)
			clear_input(midi);
		return error;
	case 3: return set_buffer(audio, &midi->out, argument);
	case 4: case 5: return start_transfer(audio, function == 5, argument);
	case 6: midi->input = false; return 0;
	case 7: midi->output = false; return 0;
	case 8:
		if (!midi->in.size)
			return NO_BUFFER;
		clear_input(midi);
		return 0;
	case 9: return flush_output(audio, argument & 0xffff, argument >> 16);
	case 10:
		if (!midi->in.size)
			return NO_BUFFER;
		ring_drop(&midi->in, ring_first(audio, &midi->in, &time));
		return 0;
	case 11: return wait_output(audio);
	case 12: case 13:
		if (argument > 1)
			return BAD_ARRAY;
		*(function == 12 ? &midi->packets_in : &midi->packets_out) = argument;
		if (function == 12) {
			clear_input(midi);
			midi->status_in = 0;
		}
		return 0;
	case 14: memset(midi->notes, 0, sizeof(midi->notes)); return 0;
	case 15: midi->delay = argument & 0xffff; return 0;
	case 16:
		midi->running_status = argument & 0xffff;
		midi->status_out = 0; /* the next packet has its status byte in any case */
		return 0;
	case 17: midi->exclusive_wanted = argument & 0xffff; return 0;
	}
	return BAD_ARRAY;
}

static uint16_t information(struct iigs_audio *audio, unsigned function, uint32_t *value)
{
	struct iigs_midi *midi = audio->midi;
	struct ring *ring = function == 2 || function == 4 ? &midi->out : &midi->in;
	uint32_t time;
	switch (function) {
	case 0: case 1: case 2:
		if (!ring->size)
			return NO_BUFFER;
		/* GUESS: the length of a packet is what MidiReadPacket returns, with the length word. */
		*value = function ? ring->used : ring_first(audio, ring, &time);
		return 0;
	case 3: case 4:
		*value = ring->peak;
		ring->peak = ring->used;
		return 0;
	case 7: *value = midi->clock; return 0;
	case 8: *value = midi->frequency; return 0;
	}
	return BAD_ARRAY;
}

static uint16_t read_packet(struct iigs_audio *audio, uint32_t address, unsigned room, uint32_t *value)
{
	struct iigs_midi *midi = audio->midi;
	uint32_t time;
	if (!midi->in.size)
		return NO_BUFFER;
	iigs_midi_input(audio); /* page 38-23: the call polls */
	if (midi->error) {
		uint16_t error = midi->error;
		midi->error = 0;
		return error;
	}
	unsigned size = ring_first(audio, &midi->in, &time);
	if (!size) {
		bool damaged = midi->in.used;
		ring_empty(&midi->in);
		return damaged ? BAD_PACKET : 0;
	}
	/* The place for the packet may be in the buffer itself, so it is copied first. */
	if (size > room || !ring_copy(audio, &midi->in, 0, midi->work, size, false) || !iigs_guest_write(audio->memory, address, midi->work, size))
		return BAD_ARRAY;
	ring_drop(&midi->in, size);
	*value = size;
	return 0;
}

uint16_t iigs_midi_call(struct iigs_invocation *call)
{
	struct iigs_audio *audio = call->context;
	const uint32_t *arguments = call->arguments;
	unsigned function = call->report->number >> 8;
	switch (function) {
	case 0x01: case 0x03: case 0x05: iigs_midi_close(audio); return 0;
	case 0x02: return start_up(call);
	case 0x06: call->value = audio->midi ? 0xffff : 0; return 0;
	}
	if (!audio->midi)
		return NOT_STARTED;
	switch (function) {
	case 0x09: return iigs_audio_answer(call, control_call(audio, arguments[0], arguments[1]));
	case 0x0a: return device_call(audio, arguments[0], arguments[1]);
	case 0x0b: return clock_call(audio, arguments[0], arguments[1]);
	case 0x0c: return information(audio, arguments[0], &call->value);
	case 0x0d: return read_packet(audio, arguments[0], arguments[1], &call->value);
	case 0x0e: return iigs_midi_send_packet(audio, arguments[0], &call->value);
	}
	return 0;
}
