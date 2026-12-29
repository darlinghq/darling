/* SPDX-License-Identifier: GPL-3.0-only */
/* Sources: Inside Macintosh: Memory, Memory Manager (zones, TheZone, the Zone record, FreeMem, MaxMem, CompactMem, PurgeMem,
   SetApplLimit, MaxApplZone, MoreMasters, memFullErr); Inside Macintosh: Operating System Utilities (StripAddress). */
#include <limits.h>
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "classic_blocks.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "classic_mem.h"
#include "classic_zone.h"

static struct classic_mem *installed;

/* A window's storage is the program's own block. The trap glue names Darling's window by it in every pointer argument; the Memory
   Manager's calls are about the block. */
static void *own_block(void *p)
{
	void *storage = classic_alias_count ? classic_alias_storage(p) : NULL;

	return storage != NULL ? storage : p;
}

void classic_mem_install(struct classic_mem *m)
{
	installed = m;
}

static struct classic_mem *heap(void)
{
	if (!installed) {
		fputs("classic: a Memory Manager trap ran with no classic heap installed (classic_mem_install)\n", stderr);
		abort();
	}
	return installed;
}

static uint32_t guest(const struct classic_mem *m, const void *host)
{
	return cg_guest(m->env, host);
}

static int in_sys_zone(const struct classic_mem *m)
{
	return m->the_zone == guest(m, m->sys_zone);
}

/* The application zone record follows the cap and the room; the system record is fixed at init. */
static void sync_zone(struct classic_mem *m)
{
	uint32_t end;

	if (m->zone) {  /* the room is the zone's own */
		end = m->zone->base + m->zone->size;
		classic_put32(m->app_zone + CLASSIC_ZONE_BKLIM, end);
		classic_put32(m->app_zone + CLASSIC_ZONE_ZCBFREE, (uint32_t)classic_zone_free_mem(m->zone));
		classic_LMSetHeapEnd(m->lm, end);
		return;
	}
	end = guest(m, m->app_zone) + m->limit;

	classic_put32(m->app_zone + CLASSIC_ZONE_BKLIM, end);
	classic_put32(m->app_zone + CLASSIC_ZONE_ZCBFREE, m->limit - m->used);
	classic_LMSetHeapEnd(m->lm, end);
}

enum classic_status classic_mem_init(struct classic_mem *m, const struct classic_carbon *carbon, const struct classic_glue_env *env,
	struct classic_lm *lm, uint32_t partition, struct classic_error *err)
{
	uint8_t *app, *sys;

	if (classic_LMGetApplLimit(lm) == 0)
		return classic_fail(err, CLASSIC_ERR_ARG, "ApplLimit is 0: the low-memory globals are initialised first (classic_lowmem_init)");
	if (partition > (uint32_t)INT32_MAX)
		return classic_fail(err, CLASSIC_ERR_ARG, "a partition of %u bytes does not fit a signed 32-bit Size", partition);
	app = carbon->new_ptr(carbon->ctx, CLASSIC_ZONE_SIZE, 1);
	sys = app ? carbon->new_ptr(carbon->ctx, CLASSIC_ZONE_SIZE, 1) : NULL;
	if (!sys) {
		if (app)
			carbon->dispose_ptr(carbon->ctx, app);
		return classic_fail(err, CLASSIC_ERR_HOST, "could not allocate the zone records");
	}
	if ((uint64_t)cg_guest(env, app) + partition > UINT32_MAX || (uint64_t)cg_guest(env, sys) + CLASSIC_SYSHEAP_FREE > UINT32_MAX) {
		carbon->dispose_ptr(carbon->ctx, app);
		carbon->dispose_ptr(carbon->ctx, sys);
		return classic_fail(err, CLASSIC_ERR_ARG, "a partition of %u bytes at 0x%08x wraps the 32-bit guest", partition,
			cg_guest(env, app));
	}
	*m = (struct classic_mem){ .carbon = carbon, .env = env, .lm = lm, .partition = partition, .limit = partition,
		.appl_limit0 = classic_LMGetApplLimit(lm), .app_zone = app, .sys_zone = sys };
	m->the_zone = guest(m, app);
	classic_LMSetApplZone(lm, guest(m, app));
	classic_LMSetSysZone(lm, guest(m, sys));
	classic_LMSetTheZone(lm, m->the_zone);
	classic_put32(sys + CLASSIC_ZONE_BKLIM, guest(m, sys) + CLASSIC_SYSHEAP_FREE);
	classic_put32(sys + CLASSIC_ZONE_ZCBFREE, CLASSIC_SYSHEAP_FREE);
	sync_zone(m);
	return CLASSIC_OK;
}

/* a 24-bit application: the heap is a zone below 16 MiB, and so are the two zone records */
enum classic_status classic_mem_init_zone(struct classic_mem *m, const struct classic_carbon *carbon, const struct classic_glue_env *env,
	struct classic_lm *lm, uint32_t partition, uint32_t zone_at, uint32_t reserve, struct classic_error *err)
{
	uint32_t app, sys;

	if (classic_LMGetApplLimit(lm) == 0)
		return classic_fail(err, CLASSIC_ERR_ARG, "ApplLimit is 0: the low-memory globals are initialised first (classic_lowmem_init)");
	if (partition > (uint32_t)INT32_MAX || partition > reserve)
		return classic_fail(err, CLASSIC_ERR_ARG, "a partition of %u bytes does not fit its %u bytes of address space", partition, reserve);
	*m = (struct classic_mem){ .carbon = carbon, .env = env, .lm = lm, .partition = partition, .limit = partition,
		.appl_limit0 = classic_LMGetApplLimit(lm), .zone_headroom = reserve - partition };
	if (!classic_zone_init(&m->zone_store, env, zone_at, reserve, partition)) {
		memset(m, 0, sizeof *m);
		return classic_fail(err, CLASSIC_ERR_HOST, "the application zone of %u bytes at 0x%08x is not usable", partition, zone_at);
	}
	m->zone = &m->zone_store;
	app = classic_zone_new_ptr(m->zone, CLASSIC_ZONE_SIZE, 1);
	sys = app ? classic_zone_new_ptr(m->zone, CLASSIC_ZONE_SIZE, 1) : 0;
	if (!sys) {
		classic_zone_free(m->zone);
		memset(m, 0, sizeof *m);
		return classic_fail(err, CLASSIC_ERR_HOST, "could not allocate the zone records");
	}
	classic_zone_set_record(m->zone, app);
	m->app_zone = cg_host(env, app);
	m->sys_zone = cg_host(env, sys);
	m->the_zone = app;
	classic_LMSetApplZone(lm, app);
	classic_LMSetSysZone(lm, sys);
	classic_LMSetTheZone(lm, app);
	classic_put32(m->sys_zone + CLASSIC_ZONE_BKLIM, sys + CLASSIC_SYSHEAP_FREE);
	classic_put32(m->sys_zone + CLASSIC_ZONE_ZCBFREE, CLASSIC_SYSHEAP_FREE);
	sync_zone(m);
	classic_zone_publish(m->zone);
	return CLASSIC_OK;
}

void classic_mem_free(struct classic_mem *m)
{
	if (m->zone) {
		classic_reshandles_free(&m->rh);
		while (m->records) {
			struct classic_records *r = m->records;

			m->records = r->next;
			classic_zone_free(&r->zone);
			free(r);
		}
		classic_zone_free(m->zone);
		free(m->purgeable);
		memset(m, 0, sizeof *m);
		return;
	}
	if (m->carbon) {
		m->carbon->dispose_ptr(m->carbon->ctx, m->app_zone);
		m->carbon->dispose_ptr(m->carbon->ctx, m->sys_zone);
	}
	classic_blocks_free(&m->blocks);
	free(m->purgeable);
	memset(m, 0, sizeof *m);
}

/* What a block holds against the cap: its size over base, nothing for the system zone. */
static uint32_t charge(const struct classic_mem_block *b)
{
	return b->sys || (uint32_t)b->size <= (uint32_t)b->base ? 0 : (uint32_t)b->size - (uint32_t)b->base;
}

static void set_err(const struct classic_mem *m, int16_t err)
{
	m->carbon->set_mem_error(m->carbon->ctx, err);
}

/* ---- allocation ---- */

static void unlink_block(struct classic_mem *m, struct classic_mem_block *b)
{
	m->used -= charge(b);
	classic_blocks_erase(&m->blocks, b);
}

/* sys: the Sys trap variants, always the system zone; otherwise the current zone decides. A negative size is a huge
   unsigned one, so it never fits the application zone. */
static void *make(int32_t size, int clear, int handle, int sys)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;
	struct classic_mem_block b = { .size = size, .sys = (uint8_t)(sys || in_sys_zone(m)) };

	if (m->zone) {
		uint32_t at = handle ? classic_zone_new_handle(m->zone, size, clear) : classic_zone_new_ptr(m->zone, size, clear);

		set_err(m, m->zone->err);
		sync_zone(m);
		return at ? cg_host(m->env, at) : NULL;
	}
	if (!b.sys && (uint32_t)size > m->limit - m->used) {
		set_err(m, CLASSIC_MEM_FULL);
		return NULL;
	}
	b.block = handle ? c->new_handle(c->ctx, size, clear) : c->new_ptr(c->ctx, size, clear);
	if (b.block) {
		struct classic_mem_block *stale = classic_blocks_find(&m->blocks, b.block);

		if (stale)  /* Carbon freed that block without telling us, and handed its address out again */
			unlink_block(m, stale);
		classic_blocks_insert(&m->blocks, b);
		m->used += charge(&b);
		sync_zone(m);
	}
	return b.block;
}

void *classic_NewHandle(int32_t size) { return make(size, 0, 1, 0); }
void *classic_NewHandleClear(int32_t size) { return make(size, 1, 1, 0); }
void *classic_NewHandleSys(int32_t size) { return make(size, 0, 1, 1); }
void *classic_NewHandleSysClear(int32_t size) { return make(size, 1, 1, 1); }
void *classic_NewPtr(int32_t size) { return make(size, 0, 0, 0); }
void *classic_NewPtrClear(int32_t size) { return make(size, 1, 0, 0); }
void *classic_NewPtrSys(int32_t size) { return make(size, 0, 0, 1); }
void *classic_NewPtrSysClear(int32_t size) { return make(size, 1, 0, 1); }

static void purge_set(struct classic_mem *m, void *h, int on);

static void release(struct classic_mem *m, void *block)
{
	purge_set(m, block, 0);
	struct classic_mem_block *b = classic_blocks_find(&m->blocks, block);

	if (b) {
		unlink_block(m, b);
		sync_zone(m);
	}
}

/* ---- the purgeable bit of a handle ---- */

#define HS_PURGEABLE 0x40
#define HS_CARBON_BITS 0xA0  /* locked and resource: the bits CarbonCore keeps */
#define NIL_HANDLE_ERR (-109)
#define CLASSIC_UNIMP_ERR (-4)  /* unimpErr */

static size_t purge_find(const struct classic_mem *m, const void *h)
{
	size_t i;

	for (i = 0; i < m->npurgeable; i++)
		if (m->purgeable[i] == h)
			return i;
	return (size_t)-1;
}

static void purge_set(struct classic_mem *m, void *h, int on)
{
	size_t i = purge_find(m, h);

	if (on && i == (size_t)-1) {
		if (m->npurgeable == m->cappurgeable) {
			size_t n = m->cappurgeable ? m->cappurgeable * 2 : 32;
			void **grown = realloc(m->purgeable, n * sizeof *grown);

			if (grown == NULL)
				return;
			m->purgeable = grown;
			m->cappurgeable = n;
		}
		m->purgeable[m->npurgeable++] = h;
	} else if (!on && i != (size_t)-1) {
		m->purgeable[i] = m->purgeable[--m->npurgeable];
	}
}

/* a handle is the address of a master pointer, a 32-bit guest address in guest byte order */
static int nil_handle(const void *h)
{
	return h == NULL || classic_get32((const uint8_t *)h) == 0;
}

void classic_HPurge(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
		set_err(m, m->zone->err);
		return;
	}
	if (nil_handle(h)) {
		set_err(m, NIL_HANDLE_ERR);
		return;
	}
	purge_set(m, h, 1);
	set_err(m, 0);
}

void classic_HNoPurge(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_PURGEABLE, 0);
		set_err(m, m->zone->err);
		return;
	}
	if (nil_handle(h)) {
		set_err(m, NIL_HANDLE_ERR);
		return;
	}
	purge_set(m, h, 0);
	set_err(m, 0);
}

int8_t classic_HGetState(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;
	int8_t state = 0;

	if (m->zone) {  /* the flag byte of the master pointer */
		int flags = classic_zone_get_state(m->zone, guest(m, h));

		set_err(m, m->zone->err);
		return flags < 0 ? 0 : (int8_t)flags;
	}
	if (nil_handle(h)) {
		set_err(m, NIL_HANDLE_ERR);
		return 0;
	}
	if (c->h_get_state)
		state = (int8_t)((uint8_t)c->h_get_state(c->ctx, h) & HS_CARBON_BITS);
	set_err(m, 0);
	return (int8_t)((uint8_t)state | (purge_find(m, h) != (size_t)-1 ? HS_PURGEABLE : 0));
}

void classic_HSetState(void *h, int8_t state)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;

	if (m->zone) {
		classic_zone_set_state(m->zone, guest(m, h), (uint8_t)state);
		set_err(m, m->zone->err);
		return;
	}
	if (nil_handle(h)) {
		set_err(m, NIL_HANDLE_ERR);
		return;
	}
	if (c->h_set_state)
		c->h_set_state(c->ctx, h, (int8_t)((uint8_t)state & HS_CARBON_BITS));
	purge_set(m, h, ((uint8_t)state & HS_PURGEABLE) != 0);
	set_err(m, 0);
}

static void (*dispose_notify)(void *handle);

void classic_mem_set_dispose_notify(void (*notify)(void *handle))
{
	dispose_notify = notify;
}

void classic_DisposeHandle(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (dispose_notify != NULL && h != NULL)
		dispose_notify(h);

	if (m->zone) {
		classic_reshandles_forget(&m->rh, guest(m, h));
		classic_zone_dispose_handle(m->zone, guest(m, h));
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	m->carbon->dispose_handle(m->carbon->ctx, h);
	release(m, h);
}

void classic_DisposePtr(void *p)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	p = own_block(p);

	if (m->zone) {
		classic_zone_dispose_ptr(m->zone, guest(m, p));
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	m->carbon->dispose_ptr(m->carbon->ctx, p);
	release(m, p);
}

/* A resource handle the 68k grew is charged; releasing the resource frees it, so the charge goes with it. Carbon's
   ReleaseResource does not clear ResError, and says resNotFound for a handle that is not a resource (a NewHandle one, which the
   68k still owns and its charge stays), so the error is cleared first and read after. */
void classic_ReleaseResource(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;

	c->set_res_error(c->ctx, 0);
	c->release_resource(c->ctx, h);
	if (c->res_error(c->ctx) == 0)
		release(m, h);
}

void classic_SetHandleSize(void *h, int32_t size)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;
	struct classic_mem_block *b = classic_blocks_find(&m->blocks, h);
	struct classic_mem_block cur;
	struct classic_mem_block next;

	if (m->zone) {
		classic_zone_set_handle_size(m->zone, guest(m, h), size);
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	if (b) {
		cur = *b;
	} else {  /* a handle Carbon made for itself: charged for what it grows past its size now */
		int32_t old = c->handle_size(c->ctx, h);

		cur = (struct classic_mem_block){ .block = h, .size = old < 0 ? 0 : old, .base = old < 0 ? 0 : old };
	}
	next = cur;
	next.size = size;
	if (charge(&next) > charge(&cur) && charge(&next) - charge(&cur) > m->limit - m->used) {
		set_err(m, CLASSIC_MEM_FULL);
		return;
	}
	c->set_handle_size(c->ctx, h, size);
	if (c->mem_error(c->ctx) != 0)
		return;
	m->used = m->used - charge(&cur) + charge(&next);
	if (b)
		*b = next;
	else if (charge(&next))
		classic_blocks_insert(&m->blocks, next);
	sync_zone(m);
}

/* The charge accounting of SetHandleSize for the calls that change a handle's block as a whole: ReallocateHandle gives an empty handle
   a block of `size` bytes, EmptyHandle frees the block (size 0). change runs CarbonCore's routine; nothing is charged if it failed. */
static void change_block(void *h, int32_t size, void (*change)(const struct classic_carbon *, void *, int32_t))
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;
	struct classic_mem_block *b = classic_blocks_find(&m->blocks, h);
	struct classic_mem_block cur;
	struct classic_mem_block next;

	if (b) {
		cur = *b;
	} else {  /* a handle Carbon made for itself: charged for what it grows past its size now */
		int32_t old = c->handle_size(c->ctx, h);

		cur = (struct classic_mem_block){ .block = h, .size = old < 0 ? 0 : old, .base = old < 0 ? 0 : old };
	}
	next = cur;
	next.size = size;
	if (charge(&next) > charge(&cur) && charge(&next) - charge(&cur) > m->limit - m->used) {
		set_err(m, CLASSIC_MEM_FULL);
		return;
	}
	change(c, h, size);
	if (c->mem_error(c->ctx) != 0)
		return;
	m->used = m->used - charge(&cur) + charge(&next);
	if (b)
		*b = next;
	else if (charge(&next))
		classic_blocks_insert(&m->blocks, next);
	sync_zone(m);
}

static void carbon_reallocate(const struct classic_carbon *c, void *h, int32_t size)
{
	c->reallocate_handle(c->ctx, h, size);
}

static void carbon_empty(const struct classic_carbon *c, void *h, int32_t size)
{
	(void)size;
	c->empty_handle(c->ctx, h);
}

/* ReallocateHandle and EmptyHandle (Inside Macintosh: Memory, Memory Manager, "Allocating and Releasing Relocatable Blocks"): an empty handle
   gets a block of the size, and a block is freed and its handle left empty. A resource handle of a 24-bit application keeps its Carbon
   handle behind it (classic_reshandle.h): the zone handle is the program's, so the Carbon one is not touched. */
void classic_ReallocateHandle(void *h, int32_t size)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_reallocate_handle(m->zone, guest(m, h), size);
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	if (!m->carbon->reallocate_handle) {
		set_err(m, CLASSIC_UNIMP_ERR);
		return;
	}
	change_block(h, size, carbon_reallocate);
}

void classic_EmptyHandle(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_empty_handle(m->zone, guest(m, h));
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	if (!m->carbon->empty_handle) {
		set_err(m, CLASSIC_UNIMP_ERR);
		return;
	}
	change_block(h, 0, carbon_empty);
}

/* ---- zones and reports ---- */

void *classic_GetZone(void)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	set_err(m, 0);
	return m->the_zone ? cg_host(m->env, m->the_zone) : NULL;
}

void classic_SetZone(void *zone)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	m->the_zone = guest(m, zone);
	set_err(m, 0);
}

/* The heap is Darling's: it grows on demand, up to the cap, so there is nothing to extend. */
void classic_MaxApplZone(void)
{
	set_err(heap(), 0);
}

/* Moves the cap by the distance ApplLimit moved: the heap runs up to ApplLimit, so a higher one is a bigger heap. One
   that would put the cap below what is in use is refused with memFullErr, as IM does for a limit below the heap end. */
void classic_SetApplLimit(void *limit)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	int64_t cap = (int64_t)m->partition + ((int64_t)guest(m, limit) - (int64_t)m->appl_limit0);

	if (m->zone) {  /* the zone grows or shrinks within the address space reserved for it */
		if (cap < 0 || cap > (int64_t)m->partition + (int64_t)m->zone_headroom || !classic_zone_resize(m->zone, (uint32_t)cap)) {
			set_err(m, CLASSIC_MEM_FULL);
			return;
		}
		m->limit = (uint32_t)cap;
		classic_LMSetApplLimit(m->lm, guest(m, limit));
		sync_zone(m);
		set_err(m, 0);
		return;
	}
	if (cap < (int64_t)m->used || cap > (int64_t)INT32_MAX || (uint64_t)guest(m, m->app_zone) + (uint64_t)cap > UINT32_MAX) {
		set_err(m, CLASSIC_MEM_FULL);
		return;
	}
	m->limit = (uint32_t)cap;
	classic_LMSetApplLimit(m->lm, guest(m, limit));
	sync_zone(m);
	set_err(m, 0);
}

void classic_MoreMasters(void)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_more_masters(m->zone);
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	set_err(m, 0);
}

void classic_InitApplZone(void)
{
	set_err(heap(), 0);
}

void classic_SetApplBase(void *start)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	set_err(m, guest(m, start) == guest(m, m->app_zone) ? 0 : CLASSIC_MEM_FULL);
}

/* What the zone has: the system figure for the system zone, else the room under the cap. */
static int32_t room(int sys)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	set_err(m, 0);
	if (m->zone)
		return classic_zone_free_mem(m->zone);
	return sys || in_sys_zone(m) ? CLASSIC_SYSHEAP_FREE : (int32_t)(m->limit - m->used);
}

int32_t classic_FreeMem(void) { return room(0); }
int32_t classic_FreeMemSys(void) { return room(1); }

/* The largest block after a compaction, and how far the zone could grow (it cannot: the cap is its limit). */
static int32_t zone_op(int32_t (*op)(struct classic_zone *, int32_t), int32_t arg)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	int32_t r = op(m->zone, arg);

	set_err(m, m->zone->err);
	sync_zone(m);
	return r;
}

static int32_t zone_max_mem(struct classic_zone *z, int32_t unused)
{
	(void)unused;
	return classic_zone_max_mem(z);
}

int32_t classic_MaxMem(void *grow)
{
	*(int32_t *)grow = 0;
	return heap()->zone ? zone_op(zone_max_mem, 0) : room(0);
}

int32_t classic_MaxMemSys(void *grow)
{
	*(int32_t *)grow = 0;
	return heap()->zone ? zone_op(zone_max_mem, 0) : room(1);
}

int32_t classic_CompactMem(int32_t needed)
{
	if (heap()->zone)
		return zone_op(classic_zone_compact, needed);
	(void)needed;
	return room(0);
}

int32_t classic_CompactMemSys(int32_t needed)
{
	if (heap()->zone)
		return zone_op(classic_zone_compact, needed);
	(void)needed;
	return room(1);
}


/* ---- the rest of the Memory Manager's reports and blocks ---- */

#define HS_LOCKED 0x80

static int32_t max_block(int sys)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		int32_t r = classic_zone_max_block(m->zone);

		set_err(m, m->zone->err);
		return r;
	}
	return room(sys);
}

int32_t classic_MaxBlock(void) { return max_block(0); }
int32_t classic_MaxBlockSys(void) { return max_block(1); }

static void purge_space(int sys, int32_t *total, int32_t *contig)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone) {
		classic_zone_purge_space(m->zone, total, contig);
		set_err(m, m->zone->err);
		return;
	}
	/* nothing is purgeable here, so a purge frees nothing more than what is free: the room under the cap, in one block */
	*total = *contig = room(sys);
}

void classic_PurgeSpace(int32_t *total, int32_t *contig) { purge_space(0, total, contig); }
void classic_PurgeSpaceSys(int32_t *total, int32_t *contig) { purge_space(1, total, contig); }

/* The zone of a block: the system zone for a block made as the system's (32-bit addressing keeps that), else the application zone. A NIL or
   invalid block gives NIL and the Memory Manager error. */
static void *zone_of(void *block, int handle)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_mem_block *b;

	if (m->zone) {
		int ok = handle ? classic_zone_get_state(m->zone, guest(m, block)) >= 0 : classic_zone_ptr_size(m->zone, guest(m, block)) >= 0;

		set_err(m, m->zone->err);
		return ok ? m->app_zone : NULL;
	}
	if (block == NULL) {
		set_err(m, NIL_HANDLE_ERR);
		return NULL;
	}
	b = classic_blocks_find(&m->blocks, block);
	set_err(m, 0);
	return b && b->sys ? m->sys_zone : m->app_zone;
}

void *classic_HandleZone(void *h) { return zone_of(h, 1); }
void *classic_PtrZone(void *p) { return zone_of(p, 0); }

void classic_SetPtrSize(void *p, int32_t size)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;
	struct classic_mem_block *b;
	struct classic_mem_block next;

	p = own_block(p);
	if (m->zone) {
		classic_zone_set_ptr_size(m->zone, guest(m, p), size);
		set_err(m, m->zone->err);
		sync_zone(m);
		return;
	}
	if (!c->set_ptr_size) {
		set_err(m, CLASSIC_UNIMP_ERR);
		return;
	}
	b = classic_blocks_find(&m->blocks, p);
	if (b) {
		next = *b;
		next.size = size;
		if (charge(&next) > charge(b) && charge(&next) - charge(b) > m->limit - m->used) {
			set_err(m, CLASSIC_MEM_FULL);
			return;
		}
	}
	c->set_ptr_size(c->ctx, p, size);
	if (c->mem_error(c->ctx) != 0 || !b)
		return;
	m->used = m->used - charge(b) + charge(&next);
	*b = next;
	sync_zone(m);
}

void *classic_NewEmptyHandle(void)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_carbon *c = m->carbon;

	if (m->zone) {
		uint32_t at = classic_zone_new_empty_handle(m->zone);

		set_err(m, m->zone->err);
		sync_zone(m);
		return at ? cg_host(m->env, at) : NULL;
	}
	if (!c->new_empty_handle) {
		set_err(m, CLASSIC_UNIMP_ERR);
		return NULL;
	}
	return c->new_empty_handle(c->ctx);
}

/* Temporary memory: the system heap's blocks, so that the partition is not charged for them */
void *classic_TempNewHandle(int32_t size, int16_t *err)
{
	void *h = make(size, 0, 1, 1);

	*err = heap()->carbon->mem_error(heap()->carbon->ctx);
	return h;
}

void classic_TempDisposeHandle(void *h, int16_t *err)
{
	classic_DisposeHandle(h);
	*err = heap()->carbon->mem_error(heap()->carbon->ctx);
}

void classic_TempHLock(void *h, int16_t *err)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	int8_t state = classic_HGetState(h);

	if ((*err = m->carbon->mem_error(m->carbon->ctx)) == 0) {
		classic_HSetState(h, (int8_t)((uint8_t)state | HS_LOCKED));
		*err = m->carbon->mem_error(m->carbon->ctx);
	}
}

void classic_TempHUnlock(void *h, int16_t *err)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	int8_t state = classic_HGetState(h);

	if ((*err = m->carbon->mem_error(m->carbon->ctx)) == 0) {
		classic_HSetState(h, (int8_t)((uint8_t)state & ~HS_LOCKED));
		*err = m->carbon->mem_error(m->carbon->ctx);
	}
}

int32_t classic_TempFreeMem(void) { return room(1); }

int32_t classic_TempMaxMem(int32_t *grow)
{
	*grow = 0;
	return max_block(1);
}

void *classic_TempTopMem(void)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	set_err(m, 0);
	return cg_host(m->env, classic_LMGetApplLimit(m->lm));
}

/* 32-bit addressing: nothing is purged, as blocks are never purgeable here and the heap does not fill before the cap. In a zone,
   PurgeMem purges purgeable unlocked blocks until a block of the size is free. */
void classic_PurgeMem(int32_t needed)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	if (m->zone)
		zone_op(classic_zone_purge, needed);
	else
		set_err(m, 0);
}

void classic_PurgeMemSys(int32_t needed)
{
	classic_PurgeMem(needed);
}

/* 32-bit addressing: no flag bits to clear. 24-bit addressing: the high byte is cleared (Inside Macintosh: Operating System
   Utilities, StripAddress). */
uint32_t classic_StripAddress(uint32_t address)
{
	struct classic_mem *m = installed;

	return m && m->env->addr_mask ? address & m->env->addr_mask : address;
}

/* The mask of the address bits of the installed application's CPU: 0x00FFFFFF with 24-bit addressing, 0 with 32-bit addressing or when no
   application is installed */
uint32_t classic_mem_addr_mask(void)
{
	struct classic_mem *m = installed;

	return m ? m->env->addr_mask : 0;
}

/* ---- what the other layers allocate through, and the 24-bit application's own handle traps ---- */

struct classic_mem *classic_mem_installed(void)
{
	return heap();
}

struct classic_mem *classic_mem_peek(void)
{
	return installed;
}

int classic_mem_in_zone(const struct classic_mem *m, uint32_t address)
{
	return m->zone && classic_zone_owns(m->zone, address);
}

static void *zs_new_handle(void *ctx, int32_t size, int clear)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;
	uint32_t h = classic_zone_new_handle(m->zone, size, clear);

	set_err(m, m->zone->err);
	sync_zone(m);
	return h ? cg_host(m->env, h) : NULL;
}

static void *zs_new_ptr(void *ctx, int32_t size, int clear)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;
	uint32_t p = classic_zone_new_ptr(m->zone, size, clear);

	set_err(m, m->zone->err);
	sync_zone(m);
	return p ? cg_host(m->env, p) : NULL;
}

static void zs_dispose_handle(void *ctx, void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;

	classic_reshandles_forget(&m->rh, guest(m, h));
	classic_zone_dispose_handle(m->zone, guest(m, h));
	set_err(m, m->zone->err);
	sync_zone(m);
}

static void zs_dispose_ptr(void *ctx, void *p)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;

	classic_zone_dispose_ptr(m->zone, guest(m, p));
	set_err(m, m->zone->err);
	sync_zone(m);
}

static void zs_set_handle_size(void *ctx, void *h, int32_t size)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;

	classic_zone_set_handle_size(m->zone, guest(m, h), size);
	set_err(m, m->zone->err);
	sync_zone(m);
}

static int32_t zs_handle_size(void *ctx, void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;
	int32_t size = classic_zone_handle_size(m->zone, guest(m, h));

	set_err(m, m->zone->err);
	return size;
}

static int8_t zs_h_get_state(void *ctx, void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;
	int flags = classic_zone_get_state(m->zone, guest(m, h));

	return flags < 0 ? 0 : (int8_t)flags;
}

static void zs_h_set_state(void *ctx, void *h, int8_t flags)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	(void)ctx;

	classic_zone_set_state(m->zone, guest(m, h), (uint8_t)flags);
}

void classic_mem_seam(struct classic_mem *m, struct classic_carbon *out)
{
	*out = *m->carbon;
	if (!m->zone)
		return;
	out->new_handle = zs_new_handle;
	out->new_ptr = zs_new_ptr;
	out->dispose_handle = zs_dispose_handle;
	out->dispose_ptr = zs_dispose_ptr;
	out->set_handle_size = zs_set_handle_size;
	out->handle_size = zs_handle_size;
	out->h_get_state = zs_h_get_state;
	out->h_set_state = zs_h_set_state;
}

/* ---- the record heap (classic_mem.h): the zone, for the records that Darling's frameworks make ---- */

static pthread_mutex_t record_lock = PTHREAD_MUTEX_INITIALIZER;

/* the region of the record heap that holds the address, or NULL */
static struct classic_zone *record_zone(const struct classic_mem *m, uint32_t address)
{
	struct classic_records *r;

	for (r = m->records; r; r = r->next)
		if (classic_zone_owns(&r->zone, address))
			return &r->zone;
	return NULL;
}

/* A block of the regions, with another region if they are full; 0 if there is no region, or no more */
static uint32_t record_block(struct classic_mem *m, int32_t size)
{
	struct classic_records *r;
	uint32_t raw, at, got, want;

	if (!m->records)
		return 0;
	for (r = m->records; r; r = r->next)
		if ((raw = classic_zone_new_ptr(&r->zone, size, 1)))
			return raw;
	want = (uint32_t)size > CLASSIC_RECORD_REGION_MIN / 2 ? (uint32_t)size + CLASSIC_RECORD_REGION_MIN / 2 : CLASSIC_RECORD_REGION_MIN;
	if (!m->more_records || !m->more_records(m->more_records_ctx, want, &at, &got) || !classic_mem_record_region(m, at, got))
		return 0;
	return classic_zone_new_ptr(&m->records->zone, size, 1);
}

/* A record is 8-byte aligned (a window's record has an aligned member), the zone's blocks are 4-byte aligned: the record starts at the first
   multiple of 8 that leaves 4 bytes before it, which hold the address of the zone's block. */
static void *rh_new_ptr(void *ctx, long size)
{
	struct classic_mem *m = ctx;
	uint32_t raw, p = 0;

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	raw = size >= 0 && size <= INT32_MAX - 12 ? record_block(m, (int32_t)size + 12) : 0;
	if (!raw)  /* from the top of the zone, out of the way of the program's own nonrelocatable blocks */
		raw = size >= 0 && size <= INT32_MAX - 12 ? classic_zone_new_ptr_high(m->zone, (int32_t)size + 12) : 0;
	if (raw) {
		p = (raw + 4u + 7u) & ~7u;
		*(uint32_t *)cg_host(m->env, p - 4u) = raw;
	}
	sync_zone(m);
	pthread_mutex_unlock(&record_lock);
	return p ? cg_host(m->env, p) : NULL;
}

static void rh_dispose_ptr(void *ctx, void *p)
{
	struct classic_mem *m = ctx;
	uint32_t raw = *(uint32_t *)((uint8_t *)p - 4);
	struct classic_zone *region;

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	if ((region = record_zone(m, raw))) {
		classic_zone_dispose_ptr(region, raw);
	} else {
		classic_zone_dispose_ptr(m->zone, raw);
		sync_zone(m);
	}
	pthread_mutex_unlock(&record_lock);
}

/* A handle of the records is pinned, not locked: Carbon's code holds a pointer to its block while it works, and the zone may not slide it,
   but the program may resize it (a TERec and its text are unlocked handles to it). Its block comes from the top of the free space, so that
   it does not stand right above a nonrelocatable block of the program that the program may want to grow. */
static void **rh_new_handle(void *ctx, long size)
{
	struct classic_mem *m = ctx;
	uint32_t h;

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	h = classic_zone_new_pinned_handle(m->zone, (int32_t)size);
	sync_zone(m);
	pthread_mutex_unlock(&record_lock);
	return h ? (void **)cg_host(m->env, h) : NULL;
}

static long rh_set_handle_size(void *ctx, void **h, long size)
{
	struct classic_mem *m = ctx;
	uint32_t z = guest(m, h);
	int32_t old;
	long err;
	int state;

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	old = classic_zone_handle_size(m->zone, z);
	state = classic_zone_get_state(m->zone, z);
	/* A lock only keeps compaction from sliding the block under Carbon's pointer; a resize is Carbon's own call, which
	   dereferences the handle again afterwards, so the block may move to where it fits (a locked block could not). */
	classic_zone_set_flags(m->zone, z, CLASSIC_FLAG_LOCKED, 0);
	classic_zone_set_handle_size(m->zone, z, (int32_t)size);
	err = m->zone->err;
	classic_zone_set_flags(m->zone, z, CLASSIC_FLAG_LOCKED, state < 0 ? 0 : (uint8_t)state);
	if (!err && old >= 0 && size > old && classic_zone_deref(m->zone, z))
		memset((uint8_t *)cg_host(m->env, classic_zone_deref(m->zone, z)) + old, 0, (size_t)(size - old));
	sync_zone(m);
	pthread_mutex_unlock(&record_lock);
	return err;
}

static void rh_dispose_handle(void *ctx, void **h)
{
	struct classic_mem *m = ctx;
	uint32_t z = guest(m, h);

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	classic_reshandles_forget(&m->rh, z);
	classic_zone_dispose_handle(m->zone, z);
	sync_zone(m);
	pthread_mutex_unlock(&record_lock);
}

static int rh_owns(void *ctx, const void *p)
{
	struct classic_mem *m = ctx;

	return classic_zone_owns(m->zone, guest(m, p)) || record_zone(m, guest(m, p)) != NULL;
}

static int rh_owns_handle(void *ctx, void **h)
{
	return rh_owns(ctx, h);
}

static long rh_handle_size(void *ctx, void **h)
{
	struct classic_mem *m = ctx;
	int32_t size;

	CLASSIC_ZONE_LOCKED(m->zone);  /* before record_lock: a thread that holds the zone's may make a record */
	pthread_mutex_lock(&record_lock);
	size = classic_zone_handle_size(m->zone, guest(m, h));
	pthread_mutex_unlock(&record_lock);
	return size < 0 ? 0 : size;
}

int classic_mem_record_region(struct classic_mem *m, uint32_t at, uint32_t length)
{
	struct classic_records *r = m->zone ? malloc(sizeof *r) : NULL;

	if (!r || !classic_zone_init(&r->zone, m->env, at, length, length)) {
		free(r);
		return 0;
	}
	r->next = m->records;
	m->records = r;
	return 1;
}

void classic_mem_record_source(struct classic_mem *m, int (*more)(void *ctx, uint32_t length, uint32_t *address, uint32_t *got), void *ctx)
{
	m->more_records = more;
	m->more_records_ctx = ctx;
}

int classic_mem_record_heap(struct classic_mem *m, struct classic_record_heap *out)
{
	if (!m->zone)
		return 0;
	*out = (struct classic_record_heap){ .ctx = m, .new_ptr = rh_new_ptr, .dispose_ptr = rh_dispose_ptr, .new_handle = rh_new_handle,
		.set_handle_size = rh_set_handle_size, .dispose_handle = rh_dispose_handle, .owns_ptr = rh_owns, .owns_handle = rh_owns_handle, .handle_size = rh_handle_size };
	return 1;
}

void classic24_HLock(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
	set_err(m, m->zone->err);
}

void classic24_HUnlock(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_LOCKED, 0);
	set_err(m, m->zone->err);
}

int32_t classic24_GetHandleSize(void *h)
{
	int32_t size = zs_handle_size(NULL, h);

	/* the function result is 0 when there is an error (MemError says which), as for GetPtrSize */
	return size < 0 ? 0 : size;
}

int32_t classic24_GetPtrSize(void *p)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	int32_t size = classic_zone_ptr_size(m->zone, guest(m, own_block(p)));

	set_err(m, m->zone->err);
	return size < 0 ? 0 : size;
}

void classic24_HSetRBit(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_RESOURCE, CLASSIC_FLAG_RESOURCE);
	set_err(m, m->zone->err);
}

void classic24_HClrRBit(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_set_flags(m->zone, guest(m, h), CLASSIC_FLAG_RESOURCE, 0);
	set_err(m, m->zone->err);
}

void *classic24_RecoverHandle(void *p)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	uint32_t h = classic_zone_recover_handle(m->zone, guest(m, p));

	set_err(m, m->zone->err);
	return h ? cg_host(m->env, h) : NULL;
}

/* MoveHHi moves the block toward the top of the zone, so that a block locked for a while does not split the free space under it
   (classic_zone_move_hhi; Inside Macintosh: Memory). */
void classic24_MoveHHi(void *h)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_move_hhi(m->zone, guest(m, h));
	set_err(m, m->zone->err);
	sync_zone(m);
}

void classic24_ReserveMem(int32_t bytes)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);

	classic_zone_reserve(m->zone, bytes);
	set_err(m, m->zone->err);
	sync_zone(m);
}

/* ---- the Memory Manager Utilities ---- */

/* The size of a handle, or -1 when it is nil or has no master pointer. */
static int32_t util_handle_size(struct classic_mem *m, void *h)
{
	int32_t size;

	if (nil_handle(h))
		return -1;
	size = m->zone ? classic_zone_handle_size(m->zone, guest(m, h)) : m->carbon->handle_size(m->carbon->ctx, h);
	return size < 0 ? 0 : size;
}

/* The block of a handle that the 68k may read and write: the master pointer's address (without the flags of its high byte, for a zone) */
static uint8_t *util_block(struct classic_mem *m, void *h)
{
	uint32_t at = classic_get32((const uint8_t *)h);

	if (m->zone)
		at &= m->env->addr_mask ? m->env->addr_mask : 0xFFFFFFFFu;
	return at ? cg_host(m->env, at) : NULL;
}

/* Appends `size` bytes of `from` (NULL: zero bytes of nothing to copy, a size of 0) to the end of the handle, which grows by them */
static int16_t util_append(struct classic_mem *m, void *h, const uint8_t *from, int32_t size)
{
	int32_t old = util_handle_size(m, h);

	if (old < 0)
		return NIL_HANDLE_ERR;
	if (size <= 0)
		return 0;
	if ((uint32_t)old + (uint32_t)size > 0x7FFFFFFFu)
		return CLASSIC_MEM_FULL;
	classic_SetHandleSize(h, old + size);
	if (m->carbon->mem_error(m->carbon->ctx) != 0)
		return m->carbon->mem_error(m->carbon->ctx);
	if (from)
		memmove(util_block(m, h) + old, from, (size_t)size);
	return 0;
}

int classic_memutil(const char *name, struct classic_regs *regs)
{
	struct classic_mem *m = heap();
	CLASSIC_ZONE_LOCKED(m->zone);
	const struct classic_glue_env *env = m->env;
	int16_t err = 0;
	void *h;

	if (!strcmp(name, "HandToHand")) {
		/* A0: the handle; on return the A0 is a new handle with a copy of its block */
		void *src = cg_ptr(env, cg_a(regs, 0));
		int32_t size = util_handle_size(m, src);
		void *copy = NULL;

		if (size < 0) {
			err = NIL_HANDLE_ERR;
		} else {
			copy = classic_NewHandle(size);
			err = copy ? 0 : (int16_t)m->carbon->mem_error(m->carbon->ctx);
			if (copy && size > 0)
				memmove(util_block(m, copy), util_block(m, src), (size_t)size);
		}
		cg_set_a(regs, 0, cg_guest(env, copy));
	} else if (!strcmp(name, "PtrToHand")) {
		/* A0: the pointer, D0: the size; a new handle with the bytes */
		const uint8_t *src = cg_ptr(env, cg_a(regs, 0));
		int32_t size = (int32_t)cg_d(regs, 0);

		h = size >= 0 ? classic_NewHandle(size) : NULL;
		err = h ? 0 : (int16_t)(size < 0 ? CLASSIC_MEM_FULL : m->carbon->mem_error(m->carbon->ctx));
		if (h && size > 0 && src)
			memmove(util_block(m, h), src, (size_t)size);
		cg_set_a(regs, 0, cg_guest(env, h));
	} else if (!strcmp(name, "PtrToXHand")) {
		/* A0: the pointer, A1: an existing handle, D0: the size; the handle is resized to it and receives the bytes */
		const uint8_t *src = cg_ptr(env, cg_a(regs, 0));
		int32_t size = (int32_t)cg_d(regs, 0);

		h = cg_ptr(env, cg_a(regs, 1));
		if (nil_handle(h)) {
			err = NIL_HANDLE_ERR;
		} else if (size < 0) {
			err = CLASSIC_MEM_FULL;
		} else {
			classic_SetHandleSize(h, size);
			err = (int16_t)m->carbon->mem_error(m->carbon->ctx);
			if (err == 0 && size > 0 && src)
				memmove(util_block(m, h), src, (size_t)size);
		}
		cg_set_a(regs, 0, cg_a(regs, 1));
	} else if (!strcmp(name, "HandAndHand")) {
		/* A0: the handle whose bytes are appended to the end of the handle in A1 */
		void *src = cg_ptr(env, cg_a(regs, 0));
		int32_t size = util_handle_size(m, src);

		h = cg_ptr(env, cg_a(regs, 1));
		err = size < 0 ? NIL_HANDLE_ERR : util_append(m, h, util_block(m, src), size);
		cg_set_a(regs, 0, cg_a(regs, 1));
	} else if (!strcmp(name, "PtrAndHand")) {
		/* A0: the pointer, A1: the handle the bytes are appended to, D0: the size */
		h = cg_ptr(env, cg_a(regs, 1));
		err = util_append(m, h, cg_ptr(env, cg_a(regs, 0)), (int32_t)cg_d(regs, 0));
		cg_set_a(regs, 0, cg_a(regs, 1));
	} else {
		return 0;
	}
	set_err(m, err);
	cg_set_d(regs, 0, (uint32_t)(int32_t)err);
	return 1;
}
