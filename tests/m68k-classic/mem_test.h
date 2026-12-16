/* SPDX-License-Identifier: GPL-3.0-only */
/* What the Memory Manager and low-memory mirror tests share (plan task M3s): a mock of the Carbon calls under
   classic_mem.c and classic_mirror.c (struct classic_carbon), the Carbon functions the generated glue names but these
   tests do not exercise, and a fixture that binds the low-memory accessors and the heap to the glue_test.h arena. */
#ifndef MEM_TEST_H
#define MEM_TEST_H

#include "classic_events.h"
#include "classic_mem.h"
#include "events_mock.h"
#include "glue_test.h"

#define PARTITION 0x10000u
#define APPL_LIMIT0 0x6E000u  /* ApplLimit as the image builder leaves it, which the heap takes as the one the partition belongs to */
#define HEAP_AT 0x90000u  /* the mock Carbon heap, in the arena so that a block's host and guest addresses convert */

/* The state of the mock Carbon: what its Memory Manager and Resource Manager report, and what it was told. */
static struct {
	int16_t mem_err, res_err, cur_res;
	int res_load;          /* what SetResLoad last set */
	unsigned use_calls, set_load_calls, new_calls, dispose_calls, set_size_calls, realloc_calls, empty_calls, set_mem_err_calls, set_res_err_calls, release_calls;
	int16_t used_ref;      /* the last UseResFile argument */
	int fail_set_size;     /* Carbon's SetHandleSize fails with memFullErr and leaves the handle alone */
	int32_t foreign_size;  /* what GetHandleSize says of a handle the mock did not make */
	uint32_t reuse;        /* when nonzero, the next block the mock makes is at this guest address (Carbon freed it and reuses it) */
	int16_t release_err;   /* what Carbon's ReleaseResource leaves in ResError: resNotFound for a handle that is not a resource */
	void (*during)(void);  /* run inside the mock GetResource: a 68k callback that Carbon called */
	int fail_new;          /* Carbon's NewHandle and NewPtr fail with memFullErr, as when the machine is out of memory */
	int resources;         /* GetResource finds this ResType's resource when it equals this: 0 finds none */
	size_t heap_used;
} carbon_state;

static int16_t c_mem_error(void *ctx) { (void)ctx; return carbon_state.mem_err; }
static void c_set_mem_error(void *ctx, int16_t e) { (void)ctx; carbon_state.mem_err = e; carbon_state.set_mem_err_calls++; }
static int16_t c_res_error(void *ctx) { (void)ctx; return carbon_state.res_err; }
static void c_set_res_error(void *ctx, int16_t e) { (void)ctx; carbon_state.res_err = e; carbon_state.set_res_err_calls++; }
static int16_t c_cur_res_file(void *ctx) { (void)ctx; return carbon_state.cur_res; }
static void c_use_res_file(void *ctx, int16_t r) { (void)ctx; carbon_state.cur_res = carbon_state.used_ref = r; carbon_state.use_calls++; }
static void c_set_res_load(void *ctx, int l) { (void)ctx; carbon_state.res_load = l; carbon_state.set_load_calls++; }
static int c_res_load(void *ctx) { (void)ctx; return carbon_state.res_load; }
static void *c_alloc(size_t n)
{
	void *p = carbon_state.reuse ? gm(carbon_state.reuse) : gm(HEAP_AT + (uint32_t)carbon_state.heap_used);

	carbon_state.heap_used += (n + 15) & ~(size_t)15;
	carbon_state.new_calls++;
	return p;
}
static void *c_new(int32_t n)
{
	carbon_state.mem_err = carbon_state.fail_new ? -108 : 0;
	return carbon_state.fail_new ? NULL : c_alloc((size_t)n);
}
static void *c_new_handle(void *ctx, int32_t n, int clear) { (void)ctx; (void)clear; return c_new(n); }
static void *c_new_ptr(void *ctx, int32_t n, int clear) { (void)ctx; (void)clear; return c_new(n); }
static void c_dispose(void *ctx, void *p) { (void)ctx; (void)p; carbon_state.mem_err = 0; carbon_state.dispose_calls++; }
static void c_set_handle_size(void *ctx, void *h, int32_t n)
{
	(void)ctx; (void)h; (void)n;
	carbon_state.mem_err = carbon_state.fail_set_size ? -108 : 0;
	carbon_state.set_size_calls++;
}
static void c_reallocate_handle(void *ctx, void *h, int32_t n)
{
	(void)ctx; (void)h; (void)n;
	carbon_state.mem_err = carbon_state.fail_set_size ? -108 : 0;
	carbon_state.realloc_calls++;
}
static void c_empty_handle(void *ctx, void *h)
{
	(void)ctx; (void)h;
	carbon_state.mem_err = carbon_state.fail_set_size ? -112 : 0;  /* memPurErr: a locked block stays */
	carbon_state.empty_calls++;
}
static int32_t c_handle_size(void *ctx, void *h) { (void)ctx; (void)h; return carbon_state.foreign_size; }
static void c_release_resource(void *ctx, void *h)
{
	(void)ctx; (void)h;
	if (carbon_state.release_err)  /* Darling's ReleaseResource leaves ResError alone when it succeeds */
		carbon_state.res_err = carbon_state.release_err;
	carbon_state.release_calls++;
}

/* CarbonCore's HGetState and HSetState: the lock and resource bits of one handle, which is all these tests set (the purgeable bit is not kept) */
static int8_t c_h_state_value;
static void *c_h_state_handle;
static int8_t c_h_get_state(void *ctx, void *h) { (void)ctx; return h == c_h_state_handle ? c_h_state_value : 0; }
static void c_h_set_state(void *ctx, void *h, int8_t f) { (void)ctx; c_h_state_handle = h; c_h_state_value = (int8_t)(f & 0xA0); }

static const struct classic_carbon mock_carbon = {
	NULL, c_mem_error, c_set_mem_error, c_res_error, c_set_res_error, c_cur_res_file, c_use_res_file, c_res_load, c_set_res_load,
	c_new_handle, c_new_ptr, c_dispose, c_dispose, c_set_handle_size, c_handle_size, c_release_resource, c_h_get_state, c_h_set_state,
	c_reallocate_handle, c_empty_handle,
};

/* A Carbon without a ResLoad getter. */
static const struct classic_carbon mock_carbon_no_getter __attribute__((unused)) = {
	NULL, c_mem_error, c_set_mem_error, c_res_error, c_set_res_error, c_cur_res_file, c_use_res_file, NULL, c_set_res_load,
	c_new_handle, c_new_ptr, c_dispose, c_dispose, c_set_handle_size, c_handle_size, c_release_resource, c_h_get_state, c_h_set_state,
	c_reallocate_handle, c_empty_handle,
};

/* The Carbon functions the generated glue calls and these tests do not look at. */
int16_t MemError(void) { return carbon_state.mem_err; }
int16_t ResError(void) { return carbon_state.res_err; }
void *GetResource(int32_t type, int16_t id)
{
	(void)id;
	if (carbon_state.during)
		carbon_state.during();
	carbon_state.res_err = type == carbon_state.resources ? 0 : -192;
	if (type != carbon_state.resources)
		return NULL;
	return carbon_state.res_load ? gm(0x50000) : gm(0x50010);  /* the second is the empty handle of SetResLoad(false) */
}
void *Get1Resource(int32_t t, int16_t i) { return GetResource(t, i); }
int32_t GetHandleSize(void *h) { (void)h; return 0; }
void HLock(void *h) { (void)h; }
void HUnlock(void *h) { (void)h; }
void BlockMove(void *s, void *d, int32_t n) { memmove(d, s, (size_t)n); }
void BlockMoveData(void *s, void *d, int32_t n) { memmove(d, s, (size_t)n); }
void SysBeep(int16_t n) { (void)n; }
void DrawString(void *s) { (void)s; }
void PortSize(int16_t w, int16_t h) { (void)w; (void)h; }
void MovePortTo(int16_t lg, int16_t tg) { (void)lg; (void)tg; }
void SetOrigin(int16_t h, int16_t v) { (void)h; (void)v; }
int16_t Gestalt(int32_t sel, void *out) { (void)sel; (void)out; return 0; }
int16_t PBHOpenSync(void *pb) { (void)pb; return 0; }
int16_t PBHCreateSync(void *pb) { (void)pb; return 0; }
int16_t PBWriteSync(void *pb) { (void)pb; return 0; }
int16_t PBCloseSync(void *pb) { (void)pb; return 0; }

static struct classic_lm lm;
static struct classic_mem mem;

/* A fresh low-memory block, mock Carbon and heap of PARTITION bytes, installed for the glue. */
static void fixture(void)
{
	struct classic_error err;

	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(arena + LOWMEM_AT, 0, 0x10000);
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the heap initialises", classic_mem_init(&mem, &mock_carbon, &env, &lm, PARTITION, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	carbon_state.heap_used = 0;
	carbon_state.new_calls = 0;
}

#endif
