/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_callback.h"

#include <stdio.h>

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
	if (i == n)
		i = (*cursor)++ % n;
	slots[i].proc = proc;
	slots[i].env = *env;
	return thunks[i];
}

uint32_t classic_cb_invoke(const struct classic_cb_slot *slot, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs)
{
	uint32_t result = 0;
	const char *why = slot->env.call68k(slot->env.call_ctx, slot->proc, proc_info, args, bufs, nbufs, &result);

	if (why != NULL) {
		fprintf(stderr, "classic: the 68k routine at 0x%08x called back from the Toolbox did not run: %s\n", (unsigned)slot->proc, why);
		return 0;
	}
	return result;
}
