/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_native_m68k.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_mixedmode.h"
#include "cfm_mm68k.h"
#include "cfm_records.h"
#include "classic_menus.h"
#include "classic_callable.h"
#include "classic_be.h"
#include "classic_controls.h"
#include "classic_lists.h"
#include "classic_windows.h"
#include "classic_files.h"
#include "classic_glue.h"
#include "classic_toolbox.h"
#include "classic_trapcall.h"

#define MODEL_ENV "DARLING_M68K_MODEL"

_Static_assert(CFM_NATIVE_TRAP_STUBS_AT == 2 * CFM_M68K_FIRST_NATIVE, "the trap stubs are the engine's native routines");
_Static_assert(CFM_NATIVE_TRAP_STUBS_AT + CLASSIC_TB_STUB_AREA_BYTES + 2 <= CFM_PAGE_SIZE, "the stubs fit the page");

static struct cfm_mm68k mm;
static struct cfm_mm68k_ops ops;
static struct cfm_native *attached;  /* the environment cfm_native_attach_m68k was given */
static int own_engine;               /* it made ops: there is a 68K engine of the launcher's own */
static struct classic_glue_env definitions_env;
static char model_message[200];

static uint8_t *trap_guest(void *ctx, uint32_t address, uint32_t length)
{
	const struct cfm_native *n = ctx;

	return n->env.guest(n->env.ctx, address, length);
}

static int trap_named(void *ctx, const char *name, const uint32_t args[8], uint32_t *r3)
{
	const struct cfm_native *n = ctx;
	const char *m;

	return cfm_bridge_call_named(&n->env, name, args, r3, &m) == 1;
}

/* A routine that returns a structure of four bytes (classic_trapcall.h, call_struct). A routine of the Mixed Mode interface returns it in
   r3, as the PEF calling convention does for a PEF caller; any other routine of the process follows the Darwin ABI and takes the place
   for the structure as its first parameter. */
static int trap_named_struct(void *ctx, const char *name, const uint32_t args[8])
{
	const struct cfm_native *n = ctx;
	uint32_t shifted[8] = { 0 }, r3 = 0;
	uint8_t *place;
	const char *m;

	if (cfm_bridge_find("InterfaceLib", name) == NULL)
		return trap_named(ctx, name, args, &r3);
	memcpy(shifted, args + 1, 7 * sizeof shifted[0]);
	if (cfm_bridge_call_named(&n->env, name, shifted, &r3, &m) != 1 || (place = n->env.guest(n->env.ctx, args[0], 4)) == NULL)
		return 0;
	place[0] = (uint8_t)(r3 >> 24);
	place[1] = (uint8_t)(r3 >> 16);
	place[2] = (uint8_t)(r3 >> 8);
	place[3] = (uint8_t)r3;
	return 1;
}

/* The Darling functions the generated trap glue (Classic/classic_glue.h) calls are found by name in the Toolbox images, the first time a trap needs
   one: this program links no framework. A name that is not there gives a routine that returns 0, after saying so. */
static const struct cfm_host *import_host;

static void unresolved_import(void)
{
}

void (*classic_glue_import(const char *name))(void)
{
	cfm_native_fn found = import_host != NULL ? cfm_native_find_in_toolbox((void *)(uintptr_t)import_host, name) : NULL;

	if (found == NULL && import_host != NULL && strncmp(name, "PM", 2) == 0)
		found = cfm_native_find_in_printing((void *)(uintptr_t)import_host, name);
	if (found == NULL && import_host != NULL)
		found = cfm_native_find_in_quicktime((void *)(uintptr_t)import_host, name);

	if (found != NULL)
		return found;
	fprintf(stderr, "LaunchCFMApp: the Darling function %s, which a 68K trap calls, is not in the Toolbox images; the trap does nothing\n", name);
	return unresolved_import;
}

void *classic_glue_import_data(const char *name)
{
	return (void *)(uintptr_t)(import_host != NULL ? cfm_native_find_in_toolbox((void *)(uintptr_t)import_host, name) : NULL);
}

/* A 68K routine that a Toolbox function calls through a procedure pointer the 68K code gave (classic_callback.h) runs on the engine of
   Mixed Mode, nested in the 68K call that is being served */
static const char *call_back_68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	struct cfm_procinfo info;
	uint32_t words[CFM_MM_MAX_PARAMS] = { 0 };
	unsigned i;

	/* With 32-bit addressing the native routine's blocks are reachable as they are, so no copy is made: the argument of each block is its own
	   address, which the caller leaves for call68k to fill in (classic_glue.h) */
	if (nbufs == 0)
		return cfm_mm68k_call_code(ctx, proc, proc_info, args, result);
	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return "the procedure information of the routine is not one that is served";
	for (i = 0; i < info.count && i < CFM_MM_MAX_PARAMS; i++)
		words[i] = args[i];
	for (i = 0; i < nbufs; i++) {
		if (bufs[i].arg >= CFM_MM_MAX_PARAMS)
			return "a block is passed in a parameter that the procedure information does not have";
		words[bufs[i].arg] = (uint32_t)(uintptr_t)bufs[i].host;
	}
	return cfm_mm68k_call_code(ctx, proc, proc_info, words, result);
}

/* The stubs of the System's 'LDEF' 0, 'CDEF' 0 and 'MDEF' 0 (ClassicSystem.rsrc, Lists.r, Controls.r and Windows.r), for the 68K definitions of a PowerPC
   application that call them: _Pack0 with a selector that is not one of the package's, then the return address of the caller of the
   definition and the definition's parameters in Pascal order (classic_run.c, serve_standard_ldef, serve_standard_cdef and serve_standard_mdef). A guest address
   is a host address in this process. 1 when the selector on the stack is one of the three. */
static int serve_standard_definition(uint32_t args_at)
{
	const uint8_t *sp = (const uint8_t *)(uintptr_t)args_at;

	switch (classic_get16(sp)) {
	case 0x7FFF:  /* message, selected, the cell's rectangle, the cell, dataOffset, dataLen, the list */
		classic_standard_ldef((int16_t)classic_get16(sp + 24), sp[22], (void *)(uintptr_t)classic_get32(sp + 18), classic_get32(sp + 14),
			(int16_t)classic_get16(sp + 12), (int16_t)classic_get16(sp + 10), (void *)(uintptr_t)classic_get32(sp + 6));
		return 1;
	case 0x7FFE:  /* the parameter, the message, the control, the variation code, then the result */
		classic_put32((uint8_t *)(uintptr_t)args_at + 18,
			(uint32_t)classic_standard_cdef((int16_t)classic_get16(sp + 16), (void *)(uintptr_t)classic_get32(sp + 12),
				(int16_t)classic_get16(sp + 10), (void *)(uintptr_t)classic_get32(sp + 6)));
		return 1;
	case 0x7FFD:  /* message, the menu, the rectangle, the point, which item */
		classic_standard_mdef((int16_t)classic_get16(sp + 22), (void *)(uintptr_t)classic_get32(sp + 18),
			(void *)(uintptr_t)classic_get32(sp + 14), (int16_t)classic_get16(sp + 10), (int16_t)classic_get16(sp + 12),
			(void *)(uintptr_t)classic_get32(sp + 6));
		return 1;
	default:
		return 0;
	}
}

/* ResLoad of the process, for the low memory of the 68K side (cfm_mm68k.h) */
static uint8_t process_res_load(void)
{
	static uint8_t (*get)(void);

	if (get == NULL)
		get = (uint8_t (*)(void))classic_glue_import("LMGetResLoad");
	return get();
}

/* The fragment of a routine descriptor that 68K code calls: a PowerPC definition procedure that is a resource with a descriptor at its start */
static const char *prepare_fragment(void *ctx, uint32_t container, uint32_t *vector)
{
	return cfm_bridge_prepare_fragment(&((struct cfm_native *)ctx)->env, container, vector);
}

static void process_set_res_load(uint8_t load)
{
	static void (*set)(uint8_t);

	if (set == NULL)
		set = (void (*)(uint8_t))classic_glue_import("SetResLoad");
	set(load);
}

/* A trap that the generated glue serves is served by the Darling function the glue calls; the glue of a trap that the classic layer serves
   with its own functions (a 68k launch's Memory Manager and shadow ports, `own`) is not used here, where memory and ports are Carbon's.
   Any other trap is served by the routine of its name (classic_trapcall). */
static int serve_trap(void *ctx, uint16_t word, uint32_t d[8], uint32_t a[8], uint32_t args_at, uint32_t *popped, char *why, size_t cap)
{
	const struct classic_trapcall_env env = { .ctx = ctx, .guest = trap_guest, .call = trap_named, .call_struct = trap_named_struct };
	/* a guest address is a host address in this process */
	const struct classic_glue_env genv = { .base = NULL, .lowmem = cfm_mm68k_lowmem(&mm), .call68k = call_back_68k, .call_ctx = &mm };
	const struct classic_glue *g;

	if (word == 0xA9E7u && serve_standard_definition(args_at)) {
		*popped = 2;
		return 1;
	}
	g = classic_glue_find(word);
	if (g == NULL)
		g = classic_glue_find_selector(&genv, word, d[0], args_at, 0);
	if (g != NULL && !g->own) {
		cfm_records_trap_before();
		classic_glue_serve(g, &genv, d, a, args_at, popped);
		cfm_records_trap_after();
		return 1;
	}
	return classic_trapcall(&env, word, d, a, args_at, popped, why, cap);
}

static int model_of(const char *text, uint32_t *model)
{
	if (strcmp(text, "68020") == 0)
		*model = M68K_MODEL_68020;
	else if (strcmp(text, "68030") == 0)
		*model = M68K_MODEL_68030;
	else if (strcmp(text, "68040") == 0)
		*model = M68K_MODEL_68040;
	else
		return 0;
	return 1;
}

const char *cfm_native_attach_m68k(struct cfm_native *n)
{
	const char *v = getenv(MODEL_ENV);
	struct cfm_mm68k_config c;
	uint32_t model = M68K_MODEL_68030;

	import_host = n->env.host;
	attached = n;
	/* A 68000 or 68010 is a model for a classic 68k application, which the launcher runs on its own engine (Classic/classic_run.c); the
	   68K routines of a PowerPC application need a 68020 or later (cfm_m68k.h), so such a model leaves Mixed Mode without a 68K side:
	   a PowerPC program that calls 68K code is then told so by the bridge, and a classic application is not refused here. */
	if (v != NULL && (strcmp(v, "68000") == 0 || strcmp(v, "68010") == 0))
		return NULL;
	if (v != NULL && !model_of(v, &model)) {
		snprintf(model_message, sizeof model_message, "%s=\"%.40s\" is not a CPU model that 68K routines of a PowerPC application can run on: use 68020, 68030 or 68040",
			MODEL_ENV, v);
		return model_message;
	}
	memset(&c, 0, sizeof c);
	c.host = n->env.host;
	c.upp = n->env.upp;
	c.call = n->env.call;
	c.call_ctx = n->env.ctx;
	c.guest = n->env.guest;
	c.guest_ctx = n->env.ctx;
	c.model = model;
	c.stubs = n->trap_at;
	c.stubs_host = n->trap_block;
	c.nstubs = CFM_M68K_FIRST_NATIVE + CLASSIC_TB_STUB_AREA_BYTES / 2;
	c.tb = n->env.classic;
	c.trap = serve_trap;
	c.trap_ctx = n;
	c.res_load = process_res_load;
	c.set_res_load = process_set_res_load;
	c.prepare = prepare_fragment;
	c.prepare_ctx = n;
	if (!cfm_mm68k_init(&mm, &c))
		return "no memory for the 68K side of Mixed Mode (the host cannot flush code, or has no guest memory accessor)";
	cfm_mm68k_ops(&mm, &ops);
	n->env.m68k = &ops;
	own_engine = 1;
	/* the 68K code resources of the program that the Toolbox calls (control, window and list definition functions) run on this engine, nested in
	   the Toolbox call that reaches them (a guest address is a host address in this process) */
	definitions_env = (struct classic_glue_env){ .base = NULL, .lowmem = cfm_mm68k_lowmem(&mm), .call68k = call_back_68k, .call_ctx = &mm };
	classic_controls_bind(&definitions_env);
	classic_windows_bind(&definitions_env, NULL);
	classic_lists_bind(&definitions_env);
	classic_menus_bind_cfm(&definitions_env);
	classic_files_publish_tables(&definitions_env);
	/* 68K routines that Darling calls back pass this gate (classic_cb_invoke), on the program's threads and on Darling's (the Sound Manager's).
	   It stays open: this engine lasts as long as the process. A classic application's engine opens it again for its own run. */
	classic_callable_begin(&definitions_env);
	return NULL;
}

void cfm_native_route_m68k(const struct cfm_mm68k_ops *to)
{
	if (attached != NULL)
		attached->env.m68k = to != NULL ? to : own_engine ? &ops : NULL;
}
