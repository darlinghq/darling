/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Component Manager trap (classic_components.c) through the generated glue: the 68k stack of FindNextComponent,
   OpenComponent and of calls of a component's functions, and the ComponentParameters block the component gets. The frames are
   those of the 68K inlines of Components.h and Movies.h and of Inside Macintosh: More Macintosh Toolbox, chapter 6. */
#undef NDEBUG  /* the checks are assertions */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "classic_callable.h"
#include "classic_callback.h"
#include "classic_glue.h"

enum { STACK = 0x20000, DESCRIPTION = 0x21000, EVENT = 0x22000, RETURN = 0x1234 };

static uint8_t memory[0x30000];
/* the 68k engine: it records the call, runs as a filter that changes a VAR action, and answers true */
static struct { uint32_t proc, proc_info, args[4]; unsigned calls, nbufs; uint8_t record[16]; } filtered;

static const char *call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	unsigned i;

	(void)ctx;
	filtered.calls++;
	filtered.proc = proc;
	filtered.proc_info = proc_info;
	memcpy(filtered.args, args, (proc_info == 0xFD0 ? 3 : 4) * sizeof *args);
	filtered.nbufs = nbufs;
	for (i = 0; i < nbufs; i++) {
		if (bufs[i].arg == 1)
			classic_put16(bufs[i].host, (uint16_t)(classic_get16(bufs[i].host) + 1));
		else
			memcpy(filtered.record, bufs[i].host, bufs[i].size);
	}
	*result = 1;
	return NULL;
}

static const struct classic_glue_env env = { .base = memory, .lowmem = 0x10000, .call68k = call68k };

/* the procedures the component is given */
typedef uint8_t (*action_filter)(void *mc, int16_t *action, void *params);
typedef uint8_t (*refcon_filter)(void *mc, int16_t action, void *params, long ref_con);

static uint32_t looking[5];
static void *searched_after, *opened;
static struct { uint8_t flags, param_size; int16_t what; uint32_t params[8]; } seen;
static unsigned calls;
static uint32_t component_type;

void *FindNextComponent(void *previous, void *d)
{
	searched_after = previous;
	memcpy(looking, d, sizeof looking);
	return (void *)(uintptr_t)0x1001;
}

int16_t OpenAComponent(void *component, void **instance)
{
	opened = component;
	*instance = (void *)(uintptr_t)0x2000;
	return 0;
}

int32_t CallComponentDispatch(void *params)
{
	memcpy(&seen, params, sizeof seen);
	calls++;
	return 0x01020304;
}

void *GetComponentIDFromComponentInstance(void *instance)
{
	(void)instance;
	return (void *)(uintptr_t)0x1001;
}

int16_t GetComponentInfo(void *component, void *cd, void *name, void *info, void *icon)
{
	(void)component, (void)name, (void)info, (void)icon;
	*(uint32_t *)cd = component_type;
	return 0;
}

/* Runs the trap with the parameter bytes above the return address; returns the bytes popped, the return address excluded */
static uint32_t trap(uint32_t d0, const uint8_t *args, unsigned n)
{
	uint32_t d[8] = {0}, a[8] = {0}, popped = 0, args_at = STACK + 4;
	const struct classic_glue *g;

	classic_put32(memory + STACK, RETURN);
	memcpy(memory + args_at, args, n);
	d[0] = d0;
	g = classic_glue_find_selector(&env, 0xA82A, d0, args_at, 0);
	assert(g != NULL);
	classic_glue_serve(g, &env, d, a, args_at, &popped);
	return popped;
}

/* Pushes a component call: request long, parameters (last first), instance; checks the pops and the result */
static void component_call(int16_t what, const uint8_t *params, uint8_t size, uint32_t expected_result)
{
	uint8_t frame[64] = {0};

	frame[1] = size;
	classic_put16(frame + 2, (uint16_t)what);
	memcpy(frame + 4, params, size);
	classic_put32(frame + 4 + size, 0x2000);
	assert(trap(0, frame, 4u + size + 4u + 4u) == 8u + size);
	assert(classic_get32(memory + STACK + 4 + 8 + size) == expected_result);
}

/* A component gets a 68k filter as a native function in a 32-bit parameter. In the 32-bit program, and in this test where it can be linked
   low, the thunk has such an address. */
#if defined(__APPLE__) || defined(CLASSIC_TEST_HIGH)
enum { THUNKS_FIT = 0 };
#else
enum { THUNKS_FIT = 1 };
#endif

int main(void)
{
	uint8_t frame[16], params[16];

	/* FindNextComponent(aComponent, looking): looking was pushed last */
	classic_put32(memory + DESCRIPTION, 0x706C6179u);
	classic_put32(memory + DESCRIPTION + 4, 2);
	classic_put32(memory + DESCRIPTION + 16, 5);
	classic_put32(frame, DESCRIPTION);
	classic_put32(frame + 4, 0x1000);
	assert(trap(4, frame, 12) == 8);
	assert(searched_after == (void *)(uintptr_t)0x1000);
	assert(looking[0] == 0x706C6179u && looking[1] == 2 && looking[2] == 0 && looking[4] == 5);
	assert(classic_get32(memory + STACK + 4 + 8) == 0x1001);

	/* OpenComponent(aComponent) */
	classic_put32(frame, 0x1001);
	assert(trap(7, frame, 8) == 4);
	assert(opened == (void *)(uintptr_t)0x1001);
	assert(classic_get32(memory + STACK + 4 + 4) == 0x2000);

	/* two long parameters: (first = 11, second = 22) lie on the stack as 22, 11 and reach the component in that order */
	classic_put32(params, 22);
	classic_put32(params + 4, 11);
	component_call(5, params, 8, 0x01020304);
	assert(seen.what == 5 && seen.param_size == 8 && seen.params[0] == 22 && seen.params[1] == 11 && seen.params[2] == 0x2000);

	/* CallComponentCanDo(ci, -2): the value in the high half, as CarbonCore's own CallComponentCanDo */
	classic_put16(params, (uint16_t)-2);
	component_call(-3, params, 2, 0x01020304);
	assert(seen.what == -3 && seen.param_size == 4 && seen.params[0] == 0xFFFE0000u && seen.params[1] == 0x2000);

	/* 6 bytes that are not a known request cannot be divided into parameters */
	calls = 0;
	component_call(5, params, 6, 0x80008002u);
	assert(calls == 0);

	/* MCDoAction(mc, mcActionGoToTime, pointer) on a movie controller: the pointer and the short */
	component_type = 0x706C6179u;
	classic_put32(params, EVENT);
	classic_put16(params + 4, 12);
	component_call(9, params, 6, 0x01020304);
	assert(seen.param_size == 8 && seen.params[0] == EVENT && seen.params[1] == 12 && seen.params[2] == 0x2000);

	/* mcActionPlay takes a value: it is not taken for an address in low memory */
	classic_put32(params, 0x00008000);
	classic_put16(params + 4, 8);
	component_call(9, params, 6, 0x01020304);
	assert(seen.params[0] == 0x00008000 && seen.params[1] == 8);

	/* MCSetActionFilter(mc, filter): the component gets a native function that runs the 68k routine as the Pascal
	   function (mc, VAR action, params): Boolean */
	classic_callable_begin(&env);
	classic_put32(params, 0x4000);
	assert(((uintptr_t)main <= UINT32_MAX) == THUNKS_FIT);
	if (!THUNKS_FIT) {
		/* the request is refused: the component is not given a cut address */
		calls = 0;
		component_call(8, params, 4, 0x80008002u);
		classic_put32(params, 77);
		classic_put32(params + 4, 0x5000);
		component_call(45, params, 8, 0x80008002u);
		assert(calls == 0);
		puts("SKIP: no run of the filters, whose functions are above 4 GiB in this program");
	} else {
		component_call(8, params, 4, 0x01020304);
		assert(seen.what == 8 && seen.param_size == 4 && seen.params[0] != 0 && seen.params[0] != 0x4000);

		const action_filter filter = (action_filter)(uintptr_t)seen.params[0];
		int16_t action = 8;

		assert(filter((void *)(uintptr_t)0x2000, &action, (void *)(uintptr_t)0x10000) == 1);
		assert(filtered.proc == 0x4000 && filtered.proc_info == 0xFD0 && filtered.args[0] == 0x2000);
		/* mcActionPlay: the parameter is a value; the VAR action comes back as the routine left it */
		assert(filtered.args[2] == 0x10000 && filtered.nbufs == 1 && action == 9);
	}

	/* MCSetActionFilterWithRefCon(mc, filter, refCon): (mc, action, params, refCon); the record of mcActionGoToTime is passed
	   as a block */
	classic_put32(params, 77);
	classic_put32(params + 4, 0x5000);
	if (THUNKS_FIT) {
		component_call(45, params, 8, 0x01020304);
		assert(seen.what == 45 && seen.param_size == 8 && seen.params[0] == 77 && seen.params[1] != 0);

		const refcon_filter filter = (refcon_filter)(uintptr_t)seen.params[1];
		static uint8_t time_record[16] = { 1, 2, 3 };

		assert(filter((void *)(uintptr_t)0x2000, 12, time_record, 77) == 1);
		assert(filtered.proc == 0x5000 && filtered.proc_info == 0x3ED0);
		assert(filtered.args[0] == 0x2000 && filtered.args[1] == 12 && filtered.args[3] == 77);
		assert(filtered.nbufs == 1 && !memcmp(filtered.record, time_record, sizeof time_record));
	}

	/* a NIL filter removes it */
	classic_put32(params, 0);
	component_call(8, params, 4, 0x01020304);
	assert(seen.what == 8 && seen.params[0] == 0);
	classic_callable_end();

	/* MCIsPlayerEvent(mc, e): an address below 64 KiB goes to the low-memory block */
	classic_put32(params, 0x100);
	component_call(7, params, 4, 0x01020304);
	assert(seen.params[0] == 0x10100u);

	puts("check_components: OK");
	return 0;
}
