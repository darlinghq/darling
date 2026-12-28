/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See cfm_callable.h. */
#define _GNU_SOURCE  /* dladdr */
#include "cfm_callable.h"

#include <dlfcn.h>

static int native_function(const struct cfm_callable *c, const void *address)
{
	Dl_info info;

	if (c->is_native != NULL)
		return c->is_native(address);
	return dladdr(address, &info) != 0;
}

void *cfm_callable_proc(void *ctx, void *proc)
{
	const struct cfm_callable *c = ctx;
	uint32_t vector, thunk;
	uint64_t address = (uint64_t)(uintptr_t)proc;

	if (proc == NULL || address > UINT32_MAX || native_function(c, proc) || cfm_upp_is_thunk(c->upp, (uint32_t)address))
		return proc;
	vector = (uint32_t)address;
	/* a descriptor built as static data holds the vector of the PowerPC routine */
	{
		const uint8_t *descriptor = c->guest(c->guest_ctx, vector, 24);
		uint32_t inner = descriptor != NULL ? cfm_upp_static_descriptor_vector(descriptor) : 0;

		if (inner != 0)
			vector = inner;
	}
	return cfm_upp_thunk(c->upp, vector, &thunk) ? (void *)(uintptr_t)thunk : proc;
}
