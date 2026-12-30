/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_callback.h"

#include <stdio.h>

#include "classic_callable.h"

void *classic_cb_bind(struct classic_cb_slot *slots, void *const *thunks, unsigned n, unsigned *cursor, const struct classic_glue_env *env, uint32_t proc)
{
	unsigned i;

	if (proc == 0xFFFFFFFFu)  /* a value, not an address: the mask would turn it into one */
		return (void *)(uintptr_t)proc;
	if (env->addr_mask)
		proc &= env->addr_mask;
	if (proc == 0)
		return NULL;
	if (!env->call68k)
		return NULL;
	for (i = 0; i < n; i++)
		if (slots[i].proc == proc)
			break;
	if (i == n)
		for (i = 0; i < n; i++)
			if (slots[i].proc == 0)
				break;
	if (i == n) {
		/* whoever still holds this thunk calls the new routine from now on */
		if (*cursor == 0)
			fprintf(stderr, "classic: more than %u 68k procedures of one kind in use; the oldest gives up its native entry\n", n);
		i = (*cursor)++ % n;
	}
	slots[i].proc = proc;
	slots[i].env = *env;
	return thunks[i];
}

uint32_t classic_cb_unbind(const struct classic_cb_slot *slots, void *const *thunks, unsigned n, const struct classic_glue_env *env, void *thunk)
{
	unsigned i;

	if (thunk == NULL)
		return 0;
	if ((uintptr_t)thunk == 0xFFFFFFFFu)
		return 0xFFFFFFFFu;
	for (i = 0; i < n; i++)
		if (thunks[i] == thunk && slots[i].proc != 0)
			return slots[i].proc;
	return cg_guest(env, thunk);
}

enum { MAX_ARGS = 13 };  /* the parameters that the size codes of a procInfo have room for */

/* A window or dialog that the program made in storage of its own is that storage to the program's routine (classic_windows.h): the parameters of
   four bytes (size code 3) that are Darling's window are replaced. The program is never given that pointer for anything else. The size codes of
   the parameters of a routine with Pascal or C stack conventions (0 and 1 in the low four bits of its procInfo) are two bits each from bit 6; the
   Toolbox passes no window to a routine with another convention (Inside Macintosh: PowerPC System Software, "Procedure Information"). */
static const uint32_t *record_args(const struct classic_cb_slot *slot, uint32_t proc_info, const uint32_t *args, uint32_t *mapped)
{
	unsigned convention = proc_info & 0xF, i, size;

	if (convention > 1)
		return args;
	for (i = 0; i < MAX_ARGS && (size = proc_info >> (6 + 2 * i) & 3) != 0; i++) {
		void *storage = size == 3 && args[i] != 0 ? classic_alias_storage(cg_host(&slot->env, args[i])) : NULL;

		mapped[i] = storage != NULL ? cg_guest(&slot->env, storage) : args[i];
	}
	return mapped;
}

/* The message of an update or activate event is the window (Inside Macintosh: Macintosh Toolbox Essentials, "The Event Record"), so a filter
   function gets it as the program's storage. The blocks of 16 bytes that a routine can change are the event records of the filter functions
   (ModalFilterProcPtr). Darling's own record names Darling's window again after the call. */
static void event_messages(const struct classic_cb_slot *slot, const struct classic_cb_buf *bufs, unsigned nbufs, void *(*map)(const void *))
{
	enum { EVENT_SIZE = 16, UPDATE_EVT = 6, ACTIVATE_EVT = 8 };
	unsigned i;

	for (i = 0; i < nbufs; i++) {
		uint8_t *event = bufs[i].host;
		uint32_t message;
		void *window;

		if (bufs[i].size != EVENT_SIZE || bufs[i].read_only || event == NULL
				|| (classic_get16(event) != UPDATE_EVT && classic_get16(event) != ACTIVATE_EVT) || (message = classic_get32(event + 2)) == 0)
			continue;
		window = map(cg_host(&slot->env, message));
		if (window != NULL)
			classic_put32(event + 2, cg_guest(&slot->env, window));
	}
}

static void *storage_of_window(const void *window) { return classic_alias_storage(window); }
static void *window_of_storage(const void *storage) { return classic_alias_window(storage); }

uint32_t classic_cb_invoke(const struct classic_cb_slot *slot, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs)
{
	uint32_t result = 0, mapped[MAX_ARGS];
	const char *why = "the run of the program has ended";

	if (classic_alias_count) {
		args = record_args(slot, proc_info, args, mapped);
		event_messages(slot, bufs, nbufs, storage_of_window);
	}

	/* a thread of Darling's (the Sound Manager's callback thread) comes here unannounced: the gate keeps the run's frame, which call_ctx names, alive */
	if (classic_callable_enter() != NULL) {
		why = slot->env.call68k(slot->env.call_ctx, slot->proc, proc_info, args, bufs, nbufs, &result);
		classic_callable_leave();
	}
	if (classic_alias_count)
		event_messages(slot, bufs, nbufs, window_of_storage);
	if (why != NULL) {
		fprintf(stderr, "classic: the 68k routine at 0x%08x called back from the Toolbox did not run: %s\n", (unsigned)slot->proc, why);
		return 0;
	}
	return result;
}
