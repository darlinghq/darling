/* SPDX-License-Identifier: GPL-3.0-only */
/* The functions of the 68k engine (emu_m68k.h) that cfm_m68k.c calls, for the PowerPC process, which does not link the engine: its
   library, libdarling-m68k.dylib, is the host-library bridge of mldr (src/native), found when the engine is first created, so that a
   program that never runs 68K code does not load it. A host test links the engine itself and does not build this file. */
#include <dlfcn.h>
#include <stdio.h>

#include "emu_m68k.h"

#define ENGINE_LIBRARY "/usr/lib/native/libdarling-m68k.dylib"

static m68k_ctx *(*create_fn)(uint32_t, uint32_t, uint32_t, uint32_t);
static uint32_t (*run_fn)(m68k_ctx *, uint32_t, uint32_t);
static void (*destroy_fn)(m68k_ctx *);
static uint32_t (*instructions_fn)(const m68k_ctx *);
static uint32_t (*fault_address_fn)(const m68k_ctx *);
static uint32_t (*address_bits_fn)(m68k_ctx *, uint32_t);
static uint32_t (*set_stub_fn)(m68k_ctx *, uint32_t, uint32_t);
static uint32_t (*trace_enabled_fn)(const m68k_ctx *);
static void (*trace_lowmem_fn)(m68k_ctx *, uint32_t, uint32_t);
static void (*trace_traps_fn)(m68k_ctx *, uint32_t, uint32_t);

m68k_ctx *m68k_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs)
{
	void *h = dlopen(ENGINE_LIBRARY, RTLD_NOW);

	if (h == NULL) {
		fprintf(stderr, "LaunchCFMApp: cannot load the 68k engine %s\n", ENGINE_LIBRARY);
		return NULL;
	}
	create_fn = (m68k_ctx *(*)(uint32_t, uint32_t, uint32_t, uint32_t))dlsym(h, "m68k_create");
	run_fn = (uint32_t (*)(m68k_ctx *, uint32_t, uint32_t))dlsym(h, "m68k_run");
	destroy_fn = (void (*)(m68k_ctx *))dlsym(h, "m68k_destroy");
	fault_address_fn = (uint32_t (*)(const m68k_ctx *))dlsym(h, "m68k_fault_address");
	/* Optional only if libdarling-m68k.dylib predates the symbol (dlsym returns NULL): once the
	   wrapper dylib exports a stub, calling it resolves via mldr's dlsym_fatal and aborts if the
	   host libdarling-m68k.so lacks it. */
	address_bits_fn = (uint32_t (*)(m68k_ctx *, uint32_t))dlsym(h, "m68k_set_address_bits");  /* 24-bit applications */
	set_stub_fn = (uint32_t (*)(m68k_ctx *, uint32_t, uint32_t))dlsym(h, "m68k_set_stub");  /* SANE packages */
	instructions_fn = (uint32_t (*)(const m68k_ctx *))dlsym(h, "m68k_instructions");  /* without it, waits use CPU time only */
	/* runtime trap trace (DARLING_M68K_TRACE=traps) */
	trace_enabled_fn = (uint32_t (*)(const m68k_ctx *))dlsym(h, "m68k_trace_enabled");
	trace_lowmem_fn = (void (*)(m68k_ctx *, uint32_t, uint32_t))dlsym(h, "m68k_trace_set_lowmem_map");
	trace_traps_fn = (void (*)(m68k_ctx *, uint32_t, uint32_t))dlsym(h, "m68k_trace_set_traps");
	if (create_fn == NULL || run_fn == NULL || destroy_fn == NULL || fault_address_fn == NULL) {
		fprintf(stderr, "LaunchCFMApp: %s does not have the interface of the 68k engine\n", ENGINE_LIBRARY);
		return NULL;
	}
	return create_fn(model, lowmem, stubs, nstubs);
}

uint32_t m68k_run(m68k_ctx *ctx, uint32_t regs, uint32_t budget)
{
	return run_fn(ctx, regs, budget);
}

uint32_t m68k_instructions(const m68k_ctx *ctx)
{
	return instructions_fn != NULL ? instructions_fn(ctx) : 0;
}

void m68k_destroy(m68k_ctx *ctx)
{
	destroy_fn(ctx);
}

uint32_t m68k_fault_address(const m68k_ctx *ctx)
{
	return fault_address_fn(ctx);
}

uint32_t m68k_set_address_bits(m68k_ctx *ctx, uint32_t bits)
{
	return address_bits_fn != NULL ? address_bits_fn(ctx, bits) : 0;
}

uint32_t m68k_set_stub(m68k_ctx *ctx, uint32_t stub, uint32_t kind)
{
	return set_stub_fn != NULL ? set_stub_fn(ctx, stub, kind) : 0;
}

uint32_t m68k_trace_enabled(const m68k_ctx *ctx)
{
	return trace_enabled_fn != NULL ? trace_enabled_fn(ctx) : 0;
}

void m68k_trace_set_lowmem_map(m68k_ctx *ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes)
{
	if (trace_lowmem_fn != NULL)
		trace_lowmem_fn(ctx, bitmap_addr, bitmap_bytes);
}

void m68k_trace_set_traps(m68k_ctx *ctx, uint32_t entries_addr, uint32_t count)
{
	if (trace_traps_fn != NULL)
		trace_traps_fn(ctx, entries_addr, count);
}
