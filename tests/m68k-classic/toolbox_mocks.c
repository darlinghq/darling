/* SPDX-License-Identifier: GPL-3.0-only */
/* See toolbox_mocks.h. */
#include "toolbox_mocks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_reshandle.h"

struct tb tb;

enum { MAX_RESOURCES = 16 };

static struct resource {
	uint32_t type;
	int16_t id;
	struct { uint8_t *data; } host;  /* the handle Darling's Resource Manager gives a 64-bit host: a record with a host pointer */
	uint8_t *bytes;
	int32_t size;
	uint32_t master;                 /* the 32-bit host's handle, in guest memory: a 4-byte big-endian master pointer */
	int code;                        /* the resource is code (a 4-byte handle at base 0 also with host_handles) */
	int locked;                      /* the mock HLock was given its handle */
} resources[MAX_RESOURCES];
static unsigned nresources;

static int16_t mem_err, res_err, cur_res;
static int res_load = 1;

static int16_t c_mem_error(void *ctx) { (void)ctx; return mem_err; }
static void c_set_mem_error(void *ctx, int16_t e) { (void)ctx; mem_err = e; }
static int16_t c_res_error(void *ctx) { (void)ctx; return res_err; }
static void c_set_res_error(void *ctx, int16_t e) { (void)ctx; res_err = e; }
static int16_t c_cur_res_file(void *ctx) { (void)ctx; return cur_res; }
static void c_use_res_file(void *ctx, int16_t r) { (void)ctx; cur_res = r; }
static int c_res_load(void *ctx) { (void)ctx; return res_load; }
static void c_set_res_load(void *ctx, int l) { (void)ctx; res_load = l; }
static void *c_new(void *ctx, int32_t n, int clear) { (void)ctx; (void)n; (void)clear; return NULL; }  /* the zone makes the program's blocks */
static void c_dispose(void *ctx, void *p) { (void)ctx; (void)p; }
static void c_set_handle_size(void *ctx, void *h, int32_t n) { (void)ctx; (void)h; (void)n; }
static int32_t c_handle_size(void *ctx, void *h)
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < nresources; i++)
		if ((void *)&resources[i].host == h)
			return resources[i].size;
	return -1;
}
static void c_release_resource(void *ctx, void *h) { (void)ctx; (void)h; }
static int8_t c_h_get_state(void *ctx, void *h) { (void)ctx; (void)h; return 0; }
static void c_h_set_state(void *ctx, void *h, int8_t f) { (void)ctx; (void)h; (void)f; }
static void c_reallocate_handle(void *ctx, void *h, int32_t n) { (void)ctx; (void)h; (void)n; }
static void c_empty_handle(void *ctx, void *h) { (void)ctx; (void)h; }

static const struct classic_carbon carbon = {
	NULL, c_mem_error, c_set_mem_error, c_res_error, c_set_res_error, c_cur_res_file, c_use_res_file, c_res_load, c_set_res_load,
	c_new, c_new, c_dispose, c_dispose, c_set_handle_size, c_handle_size, c_release_resource, c_h_get_state, c_h_set_state,
	c_reallocate_handle, c_empty_handle, NULL, NULL,
};

static struct resource *find(uint32_t type, int16_t id)
{
	unsigned i;

	for (i = 0; i < nresources; i++)
		if (resources[i].type == type && resources[i].id == id)
			return &resources[i];
	return NULL;
}

/* the resource manager of the heap: what classic24_GetResource asks */
static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	struct resource *r = which == CLASSIC_RES_GET ? find(type, (int16_t)arg) : NULL;

	(void)ctx;
	(void)name;
	res_err = r ? 0 : -192;
	return r ? (void *)&r->host : NULL;
}
static void r_nothing(void *ctx, void *h) { (void)ctx; (void)h; }
static int16_t r_attrs(void *ctx, void *h) { (void)ctx; (void)h; return 0x20; }  /* resPurgeable */
static const struct classic_res_ops res_ops = { .get = r_get, .changed = r_nothing, .write = r_nothing, .get_attrs = r_attrs };

const uint8_t *tb_resource_bytes(uint32_t type, int16_t id) { const struct resource *r = find(type, id); return r ? r->bytes : NULL; }
uint32_t tb_resource_handle(uint32_t type, int16_t id) { const struct resource *r = find(type, id); return r ? r->master : 0; }
int tb_resource_locked(uint32_t type, int16_t id) { const struct resource *r = find(type, id); return r ? r->locked : 0; }

void tb_churn(void)
{
	void *a = classic_NewHandle(0x1000), *b = classic_NewHandle(0x2000);

	classic_PurgeMem(0x7FFFFFFF);
	classic_CompactMem(0x7FFFFFFF);
	classic_DisposeHandle(a);
	classic_CompactMem(0x7FFFFFFF);
	classic_DisposeHandle(b);
}

uint8_t *tb_scratch(uint32_t n)
{
	uint8_t *p;

	n = (n + 15u) & ~15u;
	if (tb.scratch_used + n > TB_SCRATCH_SIZE)
		return NULL;
	p = tb.mem + TB_SCRATCH + tb.scratch_used;
	tb.scratch_used += n;
	memset(p, 0, n);
	return p;
}

void tb_add_resource(uint32_t type, int16_t id, const uint8_t *bytes, int32_t size)
{
	struct resource *r;
	uint8_t *copy, *master;

	if (nresources == MAX_RESOURCES || (copy = tb_scratch((uint32_t)size)) == NULL || (master = tb_scratch(4)) == NULL) {
		fprintf(stderr, "toolbox_mocks: too many resources\n");
		exit(1);
	}
	r = &resources[nresources++];
	memcpy(copy, bytes, (size_t)size);
	r->type = type;
	r->id = id;
	r->code = type == CLASSIC_FOURCC('M', 'D', 'E', 'F') || type == CLASSIC_FOURCC('W', 'D', 'E', 'F') || type == CLASSIC_FOURCC('C', 'D', 'E', 'F')
		|| type == CLASSIC_FOURCC('L', 'D', 'E', 'F');
	r->host.data = copy;
	r->bytes = copy;
	r->size = size;
	classic_put32(master, tb_guest(copy));
	r->master = tb_guest(master);
}

int tb_open(void)
{
	struct classic_error err;
	uint8_t *low;
	int refused;

	const int host_handles = tb.host_handles, addr24 = tb.addr24;  /* a test sets them before tb_open */

	memset(&tb, 0, sizeof tb);
	tb.host_handles = host_handles;
	tb.addr24 = addr24;
	nresources = 0;
	tb.at = tb.addr24 ? TB_AT24 : TB_AT;
	refused = cfm_test_guest_memory(&tb.posix, &tb.host, tb.at, TB_SIZE, &tb.mem, &tb.env.base);
	if (refused)
		return refused;
	tb.env.lowmem = tb.at + TB_LOWMEM;
	tb.env.addr_mask = tb.addr24 ? 0x00FFFFFFu : 0;
	low = tb.mem + TB_LOWMEM;
	if (classic_lm_bind(&tb.lm, low, &err) != CLASSIC_OK) {
		printf("FAIL: the low-memory block does not bind: %s\n", err.message);
		return 1;
	}
	classic_LMSetApplLimit(&tb.lm, tb.at + TB_ZONE + TB_ZONE_SIZE);  /* the end of the program's memory */
	if (classic_mem_init_zone(&tb.heap, &carbon, &tb.env, &tb.lm, TB_PARTITION, tb.at + TB_ZONE, TB_ZONE_SIZE, &err) != CLASSIC_OK) {
		printf("FAIL: the zone heap does not start: %s\n", err.message);
		return 1;
	}
	tb.heap.rh.ops = &res_ops;
	classic_mem_install(&tb.heap);
	return 0;
}

void tb_close(void)
{
	classic_mem_free(&tb.heap);
}

/* Darling's GetResource: the handle of a host of the size of the pointer (see the header) */
static void *mock_GetResource(uint32_t type, int16_t id)
{
	struct resource *r = find(type, id);

	tb.carbon_gets++;
	if (r == NULL)
		return NULL;
	return tb.env.base != NULL || (tb.host_handles && !r->code) ? (void *)&r->host : (void *)tb_host(r->master);
}
static int32_t mock_GetHandleSize(void *h)
{
	unsigned i;

	for (i = 0; i < nresources; i++)
		if ((void *)&resources[i].host == h)
			return resources[i].size;
	return -1;
}
static void mock_ReleaseResource(void *h) { (void)h; }
static void mock_HLock(void *h)
{
	unsigned i;

	tb.hlocks++;
	for (i = 0; i < nresources; i++)
		if (h == (void *)&resources[i].host || h == (void *)tb_host(resources[i].master))
			resources[i].locked = 1;
}
static void mock_HNoPurge(void *h) { (void)h; tb.hnopurges++; }

void (*tb_import(const char *name))(void)
{
	if (!strcmp(name, "GetResource"))
		return (void (*)(void))mock_GetResource;
	if (!strcmp(name, "GetHandleSize"))
		return (void (*)(void))mock_GetHandleSize;
	if (!strcmp(name, "ReleaseResource"))
		return (void (*)(void))mock_ReleaseResource;
	if (!strcmp(name, "HLock"))
		return (void (*)(void))mock_HLock;
	if (!strcmp(name, "HNoPurge"))
		return (void (*)(void))mock_HNoPurge;
	return NULL;
}
