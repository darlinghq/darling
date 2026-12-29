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

uint32_t classic_cb_invoke(const struct classic_cb_slot *slot, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs)
{
	uint32_t result = 0;
	const char *why = "the run of the program has ended";

	/* a thread of Darling's (the Sound Manager's callback thread) comes here unannounced: the gate keeps the run's frame, which call_ctx names, alive */
	if (classic_callable_enter() != NULL) {
		why = slot->env.call68k(slot->env.call_ctx, slot->proc, proc_info, args, bufs, nbufs, &result);
		classic_callable_leave();
	}
	if (why != NULL) {
		fprintf(stderr, "classic: the 68k routine at 0x%08x called back from the Toolbox did not run: %s\n", (unsigned)slot->proc, why);
		return 0;
	}
	return result;
}
