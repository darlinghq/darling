// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_audio.h"

#include "iigs_tools_internal.h"

void iigs_audio_queue(struct iigs_audio *audio, struct iigs_audio_routine routine)
{
	unsigned size = sizeof(audio->routines) / sizeof(*audio->routines);
	if (routine.address && audio->waiting < size)
		audio->routines[(audio->first + audio->waiting++) % size] = routine;
}

/* Chapters 38 and 40: the routines have the data bank of the tool set's start, one of its direct pages, and no interrupts. */
static struct iigs_guest_request next_routine(struct iigs_audio *audio)
{
	struct iigs_audio_routine routine = audio->routines[audio->first];
	audio->first = (audio->first + 1) % (sizeof(audio->routines) / sizeof(*audio->routines));
	--audio->waiting;
	struct iigs_guest_request request = {
		.target = routine.address, .native = true, .registers = {.a = routine.a, .d = routine.page, .dbr = routine.bank, .p = routine.is_interrupt ? IIGS_P_I | IIGS_P_M | IIGS_P_X : IIGS_P_I},
	};
	if (routine.has_word) {
		request.result_size = 2; /* it is still there when the routine returns */
		iigs_write(request.arguments, 2, routine.word);
	}
	return request;
}

static uint16_t call_returned(struct iigs_invocation *call)
{
	uint16_t error = iigs_sequencer_continue(call->context);
	return iigs_audio_answer(call, call->returned->token ? (uint16_t)call->returned->token : error);
}

uint16_t iigs_audio_answer(struct iigs_invocation *call, uint16_t error)
{
	struct iigs_audio *audio = call->context;
	if (audio->waiting) {
		call->guest = next_routine(audio);
		call->guest.resume = call_returned;
		call->guest.token = error;
	}
	return error;
}

static uint16_t interrupt_returned(struct iigs_invocation *call);

static bool enter(struct iigs_audio *audio, struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_guest_request request = next_routine(audio);
	request.resume = interrupt_returned;
	if (iigs_guest_enter(dispatch, cpu, &request))
		return true;
	dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return false;
}

static struct iigs_audio *audio_of(const struct iigs_dispatch *dispatch)
{
	return dispatch->toolsets[0x20].context;
}

static uint16_t interrupt_returned(struct iigs_invocation *call)
{
	struct iigs_audio *audio = audio_of(call->dispatch);
	iigs_sequencer_continue(audio);
	if (audio->waiting)
		enter(audio, call->dispatch, call->cpu);
	return 0;
}

bool iigs_audio_run_routines(struct iigs_audio *audio, struct iigs_cpu *cpu)
{
	struct iigs_dispatch *dispatch = audio->dispatch;
	/* They are interrupts, so a program can keep them away. */
	if (!audio->waiting || cpu->p & IIGS_P_I || dispatch->guest_depth || dispatch->launch.active || dispatch->oom.active)
		return true;
	dispatch->result = (struct iigs_dispatch_result){0};
	return enter(audio, dispatch, cpu);
}

uint32_t iigs_audio_block_end(const struct iigs_audio *audio, uint32_t address)
{
	uint32_t handle;
	struct iigs_mm_block block;
	enum { FIND_HANDLE = 0x1a };
	if (!iigs_mm_call(audio->dispatch->mm, FIND_HANDLE, 0, &address, &handle) && handle && iigs_mm_info(audio->dispatch->mm, handle, &block) &&
		iigs_range(block.address, block.size))
		return block.address + block.size;
	/* GUESS: memory that is not the Memory Manager's ends with its bank. */
	return (address & 0xff0000) + 0x10000;
}

/* Audio Compression and Expansion. Chapter 27 says how large the data are, but not what the codes mean, and no other manual at hand
 * does. The calls check their parameters and then answer that the function is not implemented, for which the tool set has an error. */
enum {
	ACTIVE = 0x1d01, BAD_PAGE, NOT_ACTIVE, NO_SUCH_INFORMATION, BAD_METHOD, BAD_SOURCE, BAD_DESTINATION, OVERLAP, NOT_IMPLEMENTED = 0x1dff,
	PAGE_SIZE = 256,
};

static bool data_range(const struct iigs_audio *audio, uint32_t handle, uint32_t offset, uint32_t size, bool write, uint32_t *address)
{
	struct iigs_mm_block block;
	if (!iigs_mm_info(audio->dispatch->mm, handle, &block) || !block.address || offset > block.size || size > block.size - offset)
		return false;
	*address = block.address + offset;
	return iigs_guest_range(audio->memory, *address, size, write);
}

static uint16_t convert(const struct iigs_audio *audio, const uint32_t *arguments, bool expand)
{
	enum { HALF = 1, THREE_EIGHTHS = 2 };
	uint32_t blocks = arguments[4], method = arguments[5], source, destination;
	if (method != HALF && method != THREE_EIGHTHS)
		return BAD_METHOD;
	uint32_t plain = blocks * 512, packed = blocks * (method == HALF ? 256 : 192);
	uint32_t source_size = expand ? packed : plain, destination_size = expand ? plain : packed;
	if (!data_range(audio, arguments[0], arguments[1], source_size, false, &source))
		return BAD_SOURCE;
	if (!data_range(audio, arguments[2], arguments[3], destination_size, true, &destination))
		return BAD_DESTINATION;
	/* Compressed data may take the place of their source. GUESS: only from its start on. */
	if (source < destination + destination_size && destination < source + source_size && (expand || source != destination))
		return OVERLAP;
	return NOT_IMPLEMENTED;
}

static uint16_t compression(struct iigs_invocation *call)
{
	struct iigs_audio *audio = call->context;
	unsigned function = call->report->number >> 8;
	uint32_t argument = call->arguments[0];
	switch (function) {
	case 0x01: case 0x05: audio->compression = false; return 0;
	case 0x02:
		if (audio->compression)
			return ACTIVE;
		if (!argument || argument % PAGE_SIZE || !iigs_guest_range(audio->memory, argument, PAGE_SIZE, true))
			return BAD_PAGE;
		audio->compression = true;
		return 0;
	case 0x06: call->value = audio->compression ? 0xffff : 0; return 0;
	case 0x07:
		if (argument)
			return NO_SUCH_INFORMATION;
		call->value = PAGE_SIZE;
		return 0;
	}
	if (!audio->compression)
		return NOT_ACTIVE;
	if (function == 0x03)
		audio->compression = false;
	else if (function == 0x09 || function == 0x0a)
		return convert(audio, call->arguments, function == 0x0a);
	return 0; /* ACECompBegin and ACEExpBegin: there is no state to clear. */
}

static const iigs_handler compression_functions[] = {
	[0x01] = compression, [0x02] = compression, [0x03] = compression, [0x05] = compression, [0x06] = compression, [0x07] = compression,
	[0x09] = compression, [0x0a] = compression, [0x0b] = compression, [0x0c] = compression,
};
static const iigs_handler sequencer_functions[] = {
	[0x01] = iigs_sequencer_call, [0x02] = iigs_sequencer_call, [0x03] = iigs_sequencer_call, [0x05] = iigs_sequencer_call,
	[0x06] = iigs_sequencer_call, [0x09] = iigs_sequencer_call, [0x0a] = iigs_sequencer_call, [0x0b] = iigs_sequencer_call,
	[0x0c] = iigs_sequencer_call, [0x0d] = iigs_sequencer_call, [0x0e] = iigs_sequencer_call, [0x0f] = iigs_sequencer_call,
	[0x10] = iigs_sequencer_call, [0x11] = iigs_sequencer_call, [0x12] = iigs_sequencer_call, [0x13] = iigs_sequencer_call,
	[0x14] = iigs_sequencer_call, [0x15] = iigs_sequencer_call,
};
static const iigs_handler midi_functions[] = {
	[0x01] = iigs_midi_call, [0x02] = iigs_midi_call, [0x03] = iigs_midi_call, [0x05] = iigs_midi_call, [0x06] = iigs_midi_call,
	[0x09] = iigs_midi_call, [0x0a] = iigs_midi_call, [0x0b] = iigs_midi_call, [0x0c] = iigs_midi_call, [0x0d] = iigs_midi_call,
	[0x0e] = iigs_midi_call,
};
static const struct iigs_handler_table compression_handlers = IIGS_HANDLER_TABLE(compression_functions);
static const struct iigs_handler_table sequencer_handlers = IIGS_HANDLER_TABLE(sequencer_functions);
static const struct iigs_handler_table midi_handlers = IIGS_HANDLER_TABLE(midi_functions);

static void poll_input(void *context)
{
	iigs_midi_input(context);
}

bool iigs_audio_register(struct iigs_audio *audio, struct iigs_dispatch *dispatch)
{
	audio->dispatch = dispatch;
	dispatch->midi_poll.run = poll_input;
	dispatch->midi_poll.context = audio;
	/* The versions of System 6.0.1 (IIgs Technical Note 100) */
	return iigs_dispatch_register(dispatch, 0x1a, (struct iigs_toolset){.version = 0x0104, .handlers = &sequencer_handlers, .context = audio}) &&
		iigs_dispatch_register(dispatch, 0x1d, (struct iigs_toolset){.version = 0x0102, .handlers = &compression_handlers, .context = audio}) &&
		iigs_dispatch_register(dispatch, 0x20, (struct iigs_toolset){.version = 0x0103, .handlers = &midi_handlers, .context = audio});
}

void iigs_audio_close(struct iigs_audio *audio)
{
	iigs_sequencer_close(audio);
	iigs_midi_close(audio);
	audio->compression = false;
	audio->waiting = 0;
}
