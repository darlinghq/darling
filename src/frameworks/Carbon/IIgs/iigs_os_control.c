// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The operating system calls that end a program, and the routines of the guest that want to know what happens

#include "iigs_os_internal.h"

#include <stdlib.h>
#include <string.h>

/* GS/OS Reference, table 6-1 */
#define EVENT_SHUTDOWN 0x20u
#define EVENT_VOLUME 0x40u
#define HEADER_SIZE 16u

static bool header(const struct iigs_memory *memory, uint32_t address, uint32_t *events)
{
	uint8_t bytes[HEADER_SIZE];
	uint32_t entry = address + HEADER_SIZE;
	if (!address || !iigs_guest_read(memory, address, bytes, sizeof(bytes)) || iigs_read(bytes + 6, 2) != 0xa55a ||
		!iigs_guest_range(memory, address + 12, 4, true) || !iigs_guest_range(memory, entry, 1, false) ||
		(memory->page[entry >> 8] & IIGS_PAGE_TRAP))
		return false;
	*events = iigs_read(bytes + 8, 4);
	return true;
}

/* AddNotifyProc and DelNotifyProc */
uint16_t os_notify(struct os_call *call)
{
	struct os_notify *notify = &call->os->notify;
	uint32_t address = os_pointer(os_arg(call, 1)), events;
	unsigned index = 0;
	while (index < notify->count && notify->queue[index] != address)
		++index;
	if (call->operation == 0x35) {
		if (index < notify->count) {
			--notify->count;
			memmove(notify->queue + index, notify->queue + index + 1, (notify->count - index) * sizeof(*notify->queue));
		}
		return 0;
	}
	if (!header(call->inv->memory, address, &events))
		return OS_PARAM;
	/* GUESS: a routine that is added again is still called once. */
	if (index < notify->count)
		return 0;
	if (notify->count == OS_NOTIFY)
		return OS_MEMORY;
	notify->queue[notify->count++] = address;
	return 0;
}

static uint16_t notify_next(struct iigs_invocation *inv)
{
	struct os_notify *notify = &inv->dispatch->os->notify;
	while (notify->next < notify->count) {
		uint32_t address = notify->queue[notify->next++], events;
		uint8_t code[4];
		iigs_write(code, sizeof(code), notify->event);
		/* The memory of a routine may be gone (GS/OS Technical Note 12). GUESS: without its signature it is not called. */
		if (!header(inv->memory, address, &events) || !(events & notify->event) ||
			!iigs_guest_write(inv->memory, address + 12, code, sizeof(code)))
			continue;
		inv->guest.target = address + HEADER_SIZE;
		inv->guest.native = true;
		inv->guest.resume = notify_next;
		inv->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
		if (notify->event == EVENT_VOLUME) {
			inv->guest.registers.a = inv->report->number;
			inv->guest.registers.x = notify->device;
		}
		return 0;
	}
	notify->running = false;
	inv->dispatch->result.stop = notify->stop;
	return notify->error;
}

uint16_t os_finish(struct os_call *call, uint16_t error)
{
	struct os_notify *notify = &call->os->notify;
	uint32_t event = call->stop == IIGS_DISPATCH_SHUTDOWN ? EVENT_SHUTDOWN : call->changed_volume ? EVENT_VOLUME : 0;
	notify->event = event;
	notify->device = call->changed_volume;
	notify->stop = call->stop;
	notify->error = error;
	notify->next = event ? 0 : notify->count;
	notify->running = true;
	return notify_next(call->inv);
}

void iigs_os_abandon(struct iigs_os *os)
{
	os->notify.running = false;
}

static uint16_t quit(struct os_call *call)
{
	struct iigs_os *os = call->os;
	uint32_t pointer = os_pointer(os_arg(call, 1)), flags = os_arg(call, 2);
	char input[OS_PATH] = "", expanded[OS_PATH];
	uint16_t error = pointer ? os_string(call, pointer, input) : 0;
	if (error && error != OS_SYNTAX)
		return error;
	/* GS/OS Reference, chapter 2, Quitting and launching applications */
	struct iigs_os_quit next = {.flags = (uint16_t)flags, .error = error};
	char *path = NULL, *waiting = (flags & 0x8000) && os->program ? strdup(os->program) : NULL;
	char **stack = realloc(os->quit_stack, (os->quit_depth + 1) * sizeof(*stack));
	if (stack)
		os->quit_stack = stack;
	if (!stack || ((flags & 0x8000) && os->program && !waiting)) {
		free(waiting);
		return OS_MEMORY;
	}
	if (!error && input[0]) {
		next.error = os_expand(os, input, 0, true, expanded);
		if (!next.error && !(path = strdup(expanded))) {
			free(waiting);
			return OS_MEMORY;
		}
	}
	if (waiting)
		stack[os->quit_depth++] = waiting;
	if (!path && !next.error && os->quit_depth) {
		path = stack[--os->quit_depth];
	} else if (!path && !next.error) {
		path = os->first_program ? strdup(os->first_program) : NULL;
		next.first = true;
	}
	os_close_all(os);
	os->level = 0;
	os->internal_level = false;
	for (unsigned i = 10; i <= 12 && !(flags & 0x2000); ++i)
		(void)iigs_os_set_prefix(os, i, ".CONSOLE");
	free(os->quit_path);
	next.path = os->quit_path = path;
	os->quit = next;
	call->stop = IIGS_DISPATCH_QUIT;
	return 0;
}

/* Quit and OSShutdown */
uint16_t os_end(struct os_call *call)
{
	if (call->operation == 0x29)
		return quit(call);
	os_close_all(call->os);
	call->os->shutdown_flags = (uint16_t)os_arg(call, 1);
	call->stop = IIGS_DISPATCH_SHUTDOWN;
	return 0;
}

const struct iigs_os_quit *iigs_os_quit_result(const struct iigs_os *os)
{
	return &os->quit;
}

uint16_t iigs_os_shutdown_flags(const struct iigs_os *os)
{
	return os->shutdown_flags;
}
