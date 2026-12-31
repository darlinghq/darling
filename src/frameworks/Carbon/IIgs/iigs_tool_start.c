// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// StartUpTools and ShutDownTools (Toolbox Reference 3, chapter 51; System 6.0.1 Programmer's Reference, p. 32). They make the calls of
// the tool sets through the vector, as a program would, and wait for each.

#include "iigs_os_internal.h"
#include "iigs_tools_internal.h"

#include <string.h>

enum { BAD_RECORD = 0x0103, CANNOT_LOAD = 0x0104 };
enum { POINTER, HANDLE, RESOURCE };
enum { TOOL_LOCATOR = 1, MEMORY_MANAGER, DESK_MANAGER = 5, QUICKDRAW_AUXILIARY = 0x12, STANDARD_FILE = 0x17, NOTE_SEQUENCER = 0x1a,
	RESOURCE_MANAGER = 0x1e };

/* The StartStop record (figure 51-1): flags, video mode, file of resources, handle of the direct pages, number of tool sets; then for
 * each tool set its number and the least version. */
enum { RECORD = 12, ENTRY_SIZE = 4 };
#define STARTUP_TYPE 0x8013u

static struct iigs_tool_start *state(const struct iigs_invocation *call)
{
	return &call->dispatch->tools->starts[call->dispatch->guest_depth];
}

static uint16_t error_of(const struct iigs_invocation *call)
{
	return call->returned->registers.p & IIGS_P_C ? call->returned->registers.a : 0;
}

/* The parameters of the StartUp functions, each in its chapter: words, but for the last one of the Note Synthesizer. PAGE stands for
 * the direct pages of the tool set. */
enum { USER_ID = 0x10000, PAGE, MODE, WIDTH };
struct startup {
	uint8_t set, pages, count;
	uint32_t parameters[7];
};

static const struct startup *startup_of(uint8_t set)
{
	/* The order is that of table 51-2: each tool set after those that it needs. The others follow by their numbers, and the Desk
	 * Manager is the last. */
	static const struct startup startups[] = {
		{0x03, 0, 0, {0}},
		{0x04, 3, 4, {PAGE, MODE, 160, USER_ID}},
		{0x12, 0, 0, {0}},
		{0x06, 1, 7, {PAGE, 20, 0, WIDTH, 0, 200, USER_ID}},
		{0x08, 1, 1, {PAGE}},
		{0x0a, 1, 1, {PAGE}},
		{0x0b, 0, 0, {0}},
		{0x0e, 0, 1, {USER_ID}},
		{0x10, 1, 2, {USER_ID, PAGE}},
		{0x0f, 1, 2, {USER_ID, PAGE}},
		{0x16, 0, 0, {0}},
		{0x14, 1, 2, {USER_ID, PAGE}},
		{0x15, 0, 1, {USER_ID}},
		{0x1c, 0, 0, {0}},
		{0x1b, 1, 2, {USER_ID, PAGE}},
		{0x13, 2, 2, {USER_ID, PAGE}},
		{0x17, 1, 2, {USER_ID, PAGE}},
		{0x19, 0, 2, {0, 0}},
		{0x1a, 3, 4, {PAGE, 0, 0, 20}},
		{0x1d, 1, 1, {PAGE}},
		{0x20, 3, 2, {USER_ID, PAGE}},
		{0x22, 1, 2, {USER_ID, PAGE}},
		{0},
	};
	const struct startup *startup = startups;
	while (startup->set && startup->set != set)
		++startup;
	return startup;
}

static bool find_record(const struct iigs_invocation *call, const struct iigs_tool_start *start, uint32_t *address, uint32_t *size)
{
	struct iigs_mm_block block;
	*address = start->record & 0xffffff;
	*size = IIGS_RAM_SIZE - *address;
	if (start->kind == POINTER)
		return start->record != 0;
	if (!iigs_mm_info(call->dispatch->mm, start->record, &block) || !block.address)
		return false;
	*address = block.address;
	*size = block.size;
	return true;
}

/* Read the record and put its tool sets in order. */
static uint16_t read_record(const struct iigs_invocation *call, struct iigs_tool_start *start, bool starting)
{
	uint32_t address, size;
	uint8_t bytes[RECORD];
	if (!find_record(call, start, &address, &size) || size < RECORD || !iigs_guest_range(call->memory, address, RECORD, true) ||
		!iigs_guest_read(call->memory, address, bytes, RECORD))
		return BAD_RECORD;
	uint32_t count = iigs_read(bytes + 10, 2);
	if (iigs_read(bytes, 2) || count > (size - RECORD) / ENTRY_SIZE)
		return BAD_RECORD;
	start->mode = (uint16_t)iigs_read(bytes + 2, 2);
	if (!starting)
		start->pages = iigs_read(bytes + 6, 4);
	bool wanted[256] = {false};
	for (uint32_t i = 0; i < count; ++i) {
		uint8_t entry[ENTRY_SIZE];
		if (!iigs_guest_read(call->memory, address + RECORD + i * ENTRY_SIZE, entry, sizeof(entry)))
			return BAD_RECORD;
		uint16_t set = (uint16_t)iigs_read(entry, 2);
		if (iigs_tool_present(call->dispatch, set))
			wanted[set] = true;
	}
	/* The program has started the first two itself, and the Resource Manager is there in any case. */
	wanted[TOOL_LOCATOR] = wanted[MEMORY_MANAGER] = wanted[RESOURCE_MANAGER] = false;
	start->count = 0;
	bool last = wanted[DESK_MANAGER];
	wanted[DESK_MANAGER] = false;
	for (const struct startup *startup = startup_of(3); startup->set; ++startup) {
		if (wanted[startup->set])
			start->sets[start->count++] = startup->set;
		wanted[startup->set] = false;
	}
	for (unsigned set = 0; set < 256; ++set) {
		if (wanted[set])
			start->sets[start->count++] = (uint8_t)set;
	}
	if (last)
		start->sets[start->count++] = DESK_MANAGER;
	return 0;
}

static void dispose(const struct iigs_invocation *call, uint32_t *handle)
{
	if (*handle)
		(void)iigs_mm_dispose(call->dispatch->mm, *handle);
	*handle = 0;
}

/* Shut down in the reverse order, then give back the direct pages and the record, and shut down the Resource Manager (51-4). It goes on
 * after an error, and returns the first one. */
static uint16_t resources_stopped(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	call->value = 0;
	return start->error ? start->error : error_of(call);
}

static uint16_t stop_next(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	if (call->returned && start->stopping) {
		/* System 6.0.1 Programmer's Reference, p. 32: accessories may have shut down Standard File. */
		uint16_t error = start->sets[start->started] == STANDARD_FILE ? 0 : error_of(call);
		if (!start->error)
			start->error = error;
	}
	start->stopping = true;
	if (start->started) {
		iigs_tool_invoke(call, 0x0300u | start->sets[--start->started], NULL, 0, 0, stop_next);
		return 0;
	}
	dispose(call, &start->pages);
	if (start->disposes)
		dispose(call, &start->record);
	iigs_tool_invoke(call, 0x0300u | RESOURCE_MANAGER, NULL, 0, 0, resources_stopped);
	return 0;
}

static uint16_t fail(struct iigs_invocation *call, uint16_t error)
{
	state(call)->error = error;
	return stop_next(call);
}

/* The record says now what ShutDownTools wants to know. */
static uint16_t all_started(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	uint32_t address, size;
	uint8_t bytes[6];
	iigs_write(bytes, 2, start->file);
	iigs_write(bytes + 2, 4, start->pages);
	if (!find_record(call, start, &address, &size) || size < RECORD || !iigs_guest_write(call->memory, address + 4, bytes, sizeof(bytes)))
		return fail(call, BAD_RECORD);
	call->value = start->record;
	return 0;
}

static uint16_t start_next(struct iigs_invocation *call);

/* Volume 3, 51-3: the interrupts of the Note Sequencer are off until the program wants them. */
static uint16_t sequencer_started(struct iigs_invocation *call)
{
	uint16_t error = error_of(call);
	if (error)
		return fail(call, error);
	iigs_tool_invoke(call, 0x141a, NULL, 0, 0, start_next); /* StopInts */
	return 0;
}

static uint16_t start_next(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	if (call->returned && start->running) {
		uint16_t error = error_of(call);
		if (error)
			return fail(call, error);
		start->page += 256u * startup_of(start->sets[start->started])->pages;
		++start->started;
	}
	start->running = true;
	if (start->started == start->count) {
		if (!memchr(start->sets, QUICKDRAW_AUXILIARY, start->count))
			return all_started(call);
		iigs_tool_invoke(call, 0x0a00 | QUICKDRAW_AUXILIARY, NULL, 0, 0, all_started); /* WaitCursor (51-3) */
		return 0;
	}
	uint8_t set = start->sets[start->started];
	const struct startup *startup = startup_of(set);
	struct iigs_tool_argument arguments[7];
	for (unsigned i = 0; i < startup->count; ++i) {
		uint32_t value = startup->parameters[i];
		value = value == USER_ID ? start->owner : value == PAGE ? start->page : value == MODE ? start->mode :
			value == WIDTH ? (start->mode & 0x80 ? 640 : 320) : value;
		arguments[i] = (struct iigs_tool_argument){set == 0x19 && i == 1 ? 4 : 2, value};
	}
	iigs_tool_invoke(call, 0x0200u | set, arguments, startup->count, 0, set == NOTE_SEQUENCER ? sequencer_started : start_next);
	return 0;
}

/* Load each tool set of the record, which also says whether there is one that is new enough. Then start them. */
static uint16_t load_next(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	struct iigs_mm_block block;
	uint32_t pages = 0, address, size;
	uint8_t count[2], entry[ENTRY_SIZE];
	if (start->loaded && error_of(call))
		return fail(call, CANNOT_LOAD);
	if (!find_record(call, start, &address, &size) || !iigs_guest_read(call->memory, address + 10, count, sizeof(count)))
		return fail(call, BAD_RECORD);
	if (start->loaded < iigs_read(count, 2)) {
		uint32_t offset = RECORD + start->loaded++ * ENTRY_SIZE;
		if (offset > size - ENTRY_SIZE || !iigs_guest_read(call->memory, address + offset, entry, sizeof(entry)))
			return fail(call, BAD_RECORD);
		const struct iigs_tool_argument arguments[] = {{2, iigs_read(entry, 2)}, {2, iigs_read(entry + 2, 2)}};
		iigs_tool_invoke(call, 0x0f01, arguments, 2, 0, load_next); /* LoadOneTool */
		return 0;
	}
	start->pages = 0;
	for (unsigned i = 0; i < start->count; ++i)
		pages += startup_of(start->sets[i])->pages;
	if (pages) {
		uint16_t error = iigs_mm_allocate(call->dispatch->mm, pages * 256, start->owner,
			IIGS_MM_BANK | IIGS_MM_PAGE | IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, &start->pages);
		if (error)
			return fail(call, error);
		if (!iigs_mm_info(call->dispatch->mm, start->pages, &block))
			return fail(call, IIGS_MM_HANDLE);
		start->page = block.address;
	}
	return start_next(call);
}

static uint16_t record_detached(struct iigs_invocation *call)
{
	uint16_t error = error_of(call);
	state(call)->disposes = !error; /* else it stays the Resource Manager's */
	return error ? fail(call, error) : load_next(call);
}

static uint16_t record_loaded(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	uint16_t error = error_of(call);
	if (!error) {
		start->record = iigs_read(call->returned->bytes, 4);
		error = read_record(call, start, true);
	}
	if (error)
		return fail(call, error);
	const struct iigs_tool_argument arguments[] = {{2, STARTUP_TYPE}, {4, call->arguments[2]}};
	iigs_tool_invoke(call, 0x181e, arguments, 2, 0, record_detached); /* DetachResource (Technical Note 83) */
	return 0;
}

static uint16_t file_opened(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	uint16_t error = error_of(call);
	dispose(call, &start->path);
	if (error)
		return fail(call, error);
	start->file = (uint16_t)iigs_read(call->returned->bytes, 2);
	if (start->kind != RESOURCE)
		return load_next(call);
	const struct iigs_tool_argument arguments[] = {{2, STARTUP_TYPE}, {4, call->arguments[2]}};
	iigs_tool_invoke(call, 0x0e1e, arguments, 2, 4, record_loaded); /* LoadResource */
	return 0;
}

/* Open the resource fork of the program that GS/OS runs, for reading only (Technical Note 83). */
static uint16_t resources_started(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	const char *program = call->dispatch->os ? call->dispatch->os->program : NULL;
	struct iigs_mm_block block;
	uint8_t length[2];
	uint16_t error = error_of(call);
	if (error) {
		/* System 6.0.1 Programmer's Reference, p. 32 */
		call->value = 0;
		return error;
	}
	if (!program)
		return fail(call, OS_FILE);
	uint32_t size = (uint32_t)strlen(program);
	error = iigs_mm_allocate(call->dispatch->mm, size + 2, start->owner, IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, &start->path);
	if (error)
		return fail(call, error);
	iigs_write(length, 2, size);
	if (!iigs_mm_info(call->dispatch->mm, start->path, &block) || !iigs_guest_write(call->memory, block.address, length, 2) ||
		!iigs_guest_write(call->memory, block.address + 2, program, size)) {
		dispose(call, &start->path);
		return fail(call, IIGS_MM_HANDLE);
	}
	const struct iigs_tool_argument arguments[] = {{2, 1}, {4, 0}, {4, block.address}};
	iigs_tool_invoke(call, 0x0a1e, arguments, 3, 2, file_opened); /* OpenResourceFile */
	return 0;
}

uint16_t iigs_start_up_tools(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	uint32_t kind = call->arguments[1];
	*start = (struct iigs_tool_start){
		.owner = (uint16_t)call->arguments[0], .kind = (uint16_t)kind, .record = kind == RESOURCE ? 0 : call->arguments[2],
	};
	uint16_t error = kind > RESOURCE ? BAD_RECORD : kind == RESOURCE ? 0 : read_record(call, start, true);
	if (error)
		return error;
	const struct iigs_tool_argument owner = {2, start->owner};
	iigs_tool_invoke(call, 0x0200u | RESOURCE_MANAGER, &owner, 1, 0, resources_started);
	return 0;
}

uint16_t iigs_shut_down_tools(struct iigs_invocation *call)
{
	struct iigs_tool_start *start = state(call);
	uint32_t kind = call->arguments[0], record = call->arguments[1];
	if (!record) /* System 6.0.1 Programmer's Reference, p. 32 */
		return 0;
	*start = (struct iigs_tool_start){.kind = (uint16_t)kind, .record = record, .disposes = kind == HANDLE};
	/* GUESS: the manual has no error for a bad record here. */
	uint16_t error = kind > HANDLE ? BAD_RECORD : read_record(call, start, false);
	if (error)
		return error;
	start->started = start->count;
	return stop_next(call);
}
