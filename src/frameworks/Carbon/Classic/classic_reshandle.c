/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh volume I, "The Resource Manager" (GetResource, LoadResource, ReleaseResource, ChangedResource,
   WriteResource, DetachResource, AddResource, RemoveResource, the resource attributes); Inside Macintosh: More Macintosh Toolbox,
   "Resource Manager". See classic_reshandle.h. */
#include "classic_reshandle.h"

#include <stdlib.h>
#include <string.h>

#include "classic_mem.h"

#define RES_NOT_FOUND (-192)
#define RES_ATTR_PURGEABLE 0x20
#define RES_ATTR_LOCKED 0x10

static int pair_index_z(const struct classic_reshandles *r, uint32_t z)
{
	size_t i;

	for (i = 0; i < r->count; i++)
		if (r->pairs[i].z == z)
			return (int)i;
	return -1;
}

static int pair_index_h(const struct classic_reshandles *r, const void *h)
{
	size_t i;

	for (i = 0; i < r->count; i++)
		if (r->pairs[i].h == h)
			return (int)i;
	return -1;
}

static void pair_erase(struct classic_reshandles *r, int i)
{
	r->pairs[i] = r->pairs[--r->count];
}

void *classic_reshandles_carbon(const struct classic_reshandles *r, uint32_t z)
{
	int i = pair_index_z(r, z);

	return i < 0 ? NULL : r->pairs[i].h;
}

void classic_reshandles_forget(struct classic_reshandles *r, uint32_t z)
{
	int i = pair_index_z(r, z);

	if (i >= 0)
		pair_erase(r, i);
}

void classic_reshandles_free(struct classic_reshandles *r)
{
	free(r->pairs);
	memset(r, 0, sizeof *r);
}

/* ---- the zone handle that copies a Carbon handle ---- */

static struct classic_mem *heap24(void)
{
	return classic_mem_installed();
}

static const struct classic_res_ops *ops_of(struct classic_mem *m)
{
	return m->rh.ops;
}

static void res_error(struct classic_mem *m, int16_t e)
{
	m->carbon->set_res_error(m->carbon->ctx, e);
}

/* the bytes of a Carbon handle, NULL for an empty one */
static uint8_t *carbon_data(void *h)
{
	return h ? *(uint8_t **)h : NULL;
}

static void *host_of(struct classic_mem *m, uint32_t guest)
{
	return cg_host(m->env, guest);
}

static uint32_t guest_of(struct classic_mem *m, const void *host)
{
	return cg_guest(m->env, host);
}

/* Copies the bytes of Carbon handle h into the zone handle z (sized to fit). 0 with MemError set if the zone has no room. */
static int fill_from_carbon(struct classic_mem *m, uint32_t z, void *h)
{
	uint8_t *src = carbon_data(h);
	int32_t size;
	uint32_t at;

	/* An empty Carbon handle (ResLoad was off): the zone handle stays empty. Its size is not asked for, which would leave
	   nilHandleErr in MemError after a lookup that succeeded. */
	if (!src)
		return 1;
	size = m->carbon->handle_size(m->carbon->ctx, h);
	if (size < 0)
		return 1;
	if (classic_zone_handle_size(m->zone, z) != size || classic_zone_deref(m->zone, z) == 0) {
		classic_zone_reallocate_handle(m->zone, z, size);
		if (m->zone->err) {
			m->carbon->set_mem_error(m->carbon->ctx, m->zone->err);
			return 0;
		}
	}
	at = classic_zone_deref(m->zone, z);
	if (size > 0)
		memcpy(host_of(m, at), src, (size_t)size);
	return 1;
}

/* the resource attributes become the zone handle's lock and purge bits as the Memory Manager sets them for a loaded resource */
static void apply_attrs(struct classic_mem *m, uint32_t z, void *h)
{
	const struct classic_res_ops *o = ops_of(m);
	int16_t attrs = o->get_attrs ? o->get_attrs(o->ctx, h) : 0;
	uint8_t flags = CLASSIC_FLAG_RESOURCE;

	if (attrs & RES_ATTR_PURGEABLE)
		flags |= CLASSIC_FLAG_PURGEABLE;
	if (attrs & RES_ATTR_LOCKED)
		flags |= CLASSIC_FLAG_LOCKED;
	classic_zone_set_state(m->zone, z, flags);
}

static int add_pair(struct classic_reshandles *r, uint32_t z, void *h)
{
	if (r->count == r->cap) {
		size_t cap = r->cap ? r->cap * 2 : 32;
		struct classic_res_pair *n = realloc(r->pairs, cap * sizeof *n);

		if (!n)
			return 0;
		r->pairs = n;
		r->cap = cap;
	}
	static uint32_t serials;  /* never the same for two pairs, and never 0 */

	if (++serials == 0)
		serials = 1;
	r->pairs[r->count++] = (struct classic_res_pair){ z, h, 0, serials };
	return 1;
}

/* The zone handle the 68K gets for Carbon handle h: the one it already has, else a new one with a copy. NULL with MemError set. */
static void *zone_handle_for(struct classic_mem *m, void *h)
{
	int i;
	uint32_t z;

	classic_reshandles_run_warnings(m);
	i = pair_index_h(&m->rh, h);
	if (i >= 0) {
		z = m->rh.pairs[i].z;
		if (classic_zone_deref(m->zone, z) == 0 && carbon_data(h))  /* purged since: loaded again */
			fill_from_carbon(m, z, h);
		return host_of(m, z);
	}
	z = classic_zone_new_empty_handle(m->zone);
	if (!z) {
		m->carbon->set_mem_error(m->carbon->ctx, m->zone->err);
		return NULL;
	}
	if (!fill_from_carbon(m, z, h) || !add_pair(&m->rh, z, h)) {
		classic_zone_dispose_handle(m->zone, z);
		return NULL;
	}
	apply_attrs(m, z, h);
	return host_of(m, z);
}

void *classic_reshandles_lend(void *h, int *made)
{
	struct classic_mem *m = heap24();

	*made = pair_index_h(&m->rh, h) < 0;
	return zone_handle_for(m, h);
}

void classic_reshandles_take_back(void *zh)
{
	struct classic_mem *m = heap24();
	uint32_t z = guest_of(m, zh);

	/* released or detached meanwhile: the pair is gone, and the zone handle is no longer this function's */
	if (!classic_reshandles_carbon(&m->rh, z))
		return;
	classic_reshandles_forget(&m->rh, z);
	classic_zone_dispose_handle(m->zone, z);
}

/* the zone handle of a resource handle the program passed, and its Carbon handle; NULL, with resNotFound, if it is no resource */
static void *carbon_for(struct classic_mem *m, void *zh, uint32_t *z)
{
	void *h;

	classic_reshandles_run_warnings(m);
	*z = guest_of(m, zh);
	h = classic_reshandles_carbon(&m->rh, *z);
	if (!h)
		res_error(m, RES_NOT_FOUND);
	return h;
}

/* the program's changes: the size and the bytes of the zone handle become the Carbon handle's */
static int copy_back(struct classic_mem *m, uint32_t z, void *h)
{
	int32_t size = classic_zone_handle_size(m->zone, z);
	uint32_t at = classic_zone_deref(m->zone, z);

	if (at == 0 || size < 0)
		return 1;  /* purged: nothing the program could have changed */
	m->carbon->set_handle_size(m->carbon->ctx, h, size);
	if (m->carbon->mem_error(m->carbon->ctx) != 0)
		return 0;
	if (size > 0 && carbon_data(h))
		memcpy(carbon_data(h), host_of(m, at), (size_t)size);
	return 1;
}

/* ---- getting ---- */

static void *get(enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	void *h;

	if (!o || !o->get || !m->zone) {
		res_error(m, RES_NOT_FOUND);
		return NULL;
	}
	h = o->get(o->ctx, which, type, arg, name);
	return h ? zone_handle_for(m, h) : NULL;
}

void *classic24_GetResource(int32_t type, int16_t id) { return get(CLASSIC_RES_GET, (uint32_t)type, id, NULL); }
void *classic24_Get1Resource(int32_t type, int16_t id) { return get(CLASSIC_RES_GET1, (uint32_t)type, id, NULL); }
void *classic24_GetNamedResource(int32_t type, void *name) { return get(CLASSIC_RES_GET_NAMED, (uint32_t)type, 0, name); }
void *classic24_Get1NamedResource(int32_t type, void *name) { return get(CLASSIC_RES_GET1_NAMED, (uint32_t)type, 0, name); }
void *classic24_GetIndResource(int32_t type, int16_t index) { return get(CLASSIC_RES_GET_IND, (uint32_t)type, index, NULL); }
void *classic24_Get1IndResource(int32_t type, int16_t index) { return get(CLASSIC_RES_GET1_IND, (uint32_t)type, index, NULL); }
void *classic24_GetString(int16_t id) { return get(CLASSIC_RES_GET_STRING, 0, id, NULL); }
/* The classic GetCursor trap is GetResource('CURS', id), including its resource handle and ResError semantics. */
void *classic24_GetCursor(int16_t id) { return get(CLASSIC_RES_GET, 0x43555253u, id, NULL); }
void *classic24_GetPicture(int16_t id) { return get(CLASSIC_RES_GET_PICTURE, 0, id, NULL); }
void *classic24_GetIcon(int16_t id) { return get(CLASSIC_RES_GET_ICON, 0, id, NULL); }
void *classic24_GetPattern(int16_t id) { return get(CLASSIC_RES_GET_PATTERN, 0, id, NULL); }

void classic24_LoadResource(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	if (classic_zone_deref(m->zone, z) != 0)
		return;  /* in memory: nothing to load */
	if (o->load)
		o->load(o->ctx, h);
	if (m->carbon->res_error(m->carbon->ctx) == 0 && carbon_data(h))
		fill_from_carbon(m, z, h);
}

/* ---- releasing, changing, writing ---- */

void classic24_ReleaseResource(void *zh)
{
	struct classic_mem *m = heap24();
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	m->carbon->release_resource(m->carbon->ctx, h);
	classic_reshandles_forget(&m->rh, z);
	classic_zone_dispose_handle(m->zone, z);
}

void classic24_ChangedResource(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	if (!copy_back(m, z, h))
		return;
	if (o->changed)
		o->changed(o->ctx, h);
	if (m->carbon->res_error(m->carbon->ctx) == 0)
		m->rh.pairs[pair_index_z(&m->rh, z)].changed = 1;
}

void classic24_WriteResource(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	if (!copy_back(m, z, h))
		return;
	if (o->write)
		o->write(o->ctx, h);
	if (m->carbon->res_error(m->carbon->ctx) == 0)
		m->rh.pairs[pair_index_z(&m->rh, z)].changed = 0;
}

/* The purge warning procedure: the Memory Manager has purged a changed resource, so the bytes it had go to Carbon and into its file.
   It follows an allocation, so it takes the bytes as given and leaves ResError as it was. */
static void purge_warning(struct classic_mem *m, const struct classic_zone_warning *w)
{
	const struct classic_res_ops *o = ops_of(m);
	int i = pair_index_z(&m->rh, w->master);
	int16_t saved;
	void *h;

	/* the pair may be gone, or its place taken by another resource */
	if (i < 0 || m->rh.pairs[i].serial != w->token || !o)
		return;
	h = m->rh.pairs[i].h;
	saved = m->carbon->res_error(m->carbon->ctx);
	m->carbon->set_handle_size(m->carbon->ctx, h, (int32_t)w->size);
	if (m->carbon->mem_error(m->carbon->ctx) == 0) {
		if (w->size > 0 && carbon_data(h))
			memcpy(carbon_data(h), w->bytes, w->size);
		if (o->changed)
			o->changed(o->ctx, h);
		if (o->write)
			o->write(o->ctx, h);
		m->rh.pairs[i].changed = 0;
	}
	m->carbon->set_res_error(m->carbon->ctx, saved);
}

/* Whoever takes a warning off the queue holds the Resource Manager's lock until it is written: a thread that looks at the resources
   afterwards finds either the warning still queued, and gives it itself, or the resource written. */
void classic_reshandles_run_warnings(struct classic_mem *m)
{
	const struct classic_res_ops *o = ops_of(m);
	struct classic_zone_warning *w;

	CLASSIC_ZONE_NOT_HELD();
	if (o == NULL)
		return;
	if (o->lock)
		o->lock(o->ctx);
	while ((w = classic_zone_take_warning()) != NULL) {
		purge_warning(m, w);
		free(w);
	}
	if (o->unlock)
		o->unlock(o->ctx);
}

/* A changed resource is written from the bytes its handle holds now (Inside Macintosh volume I, "The Resource Manager": ChangedResource,
   AddResource), so a file about to be closed or updated gets the bytes the program's handle has, not those it had when it was marked. */
void classic_reshandles_write_back(void)
{
	struct classic_mem *m = heap24();
	size_t i;

	if (m == NULL || m->zone == NULL)
		return;
	for (i = 0; i < m->rh.count; i++)
		if (m->rh.pairs[i].changed)
			copy_back(m, m->rh.pairs[i].z, m->rh.pairs[i].h);
}

static uint32_t purge_due(void *ctx, uint32_t z)
{
	const struct classic_mem *m = ctx;
	const int i = pair_index_z(&m->rh, z);

	return i >= 0 && m->rh.pairs[i].changed ? m->rh.pairs[i].serial : 0;
}

void classic_SetResPurge(uint8_t install)
{
	struct classic_mem *m = heap24();

	if (m->zone) {
		m->zone->purge_ctx = m;
		m->zone->purge_due = install ? purge_due : NULL;
	}
	res_error(m, 0);
}

int16_t classic_InitResources(void)
{
	struct classic_mem *m = heap24();

	res_error(m, 0);
	return classic_LMGetSysMap(m->lm);
}

void classic_RsrcZoneInit(void)
{
	res_error(heap24(), 0);
}

/* the program owns the handle from here on: it is an ordinary zone handle, and the Carbon handle that stood behind it goes */
static void unpair(struct classic_mem *m, uint32_t z, void *h)
{
	classic_reshandles_forget(&m->rh, z);
	classic_zone_set_flags(m->zone, z, CLASSIC_FLAG_RESOURCE, 0);
	m->carbon->dispose_handle(m->carbon->ctx, h);
}

void classic24_DetachResource(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	if (!copy_back(m, z, h))
		return;
	if (o->detach)
		o->detach(o->ctx, h);
	if (m->carbon->res_error(m->carbon->ctx) == 0)
		unpair(m, z, h);
}

void classic24_RemoveResource(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	m->carbon->set_res_error(m->carbon->ctx, 0);
	if (o->remove)
		o->remove(o->ctx, h);
	if (m->carbon->res_error(m->carbon->ctx) == 0)
		unpair(m, z, h);
}

void classic24_AddResource(void *zh, int32_t type, int16_t id, void *name)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z = guest_of(m, zh);
	int32_t size = classic_zone_handle_size(m->zone, z);
	void *h;

	if (size < 0) {  /* not a handle of the zone */
		res_error(m, -192);
		return;
	}
	m->carbon->set_res_error(m->carbon->ctx, 0);
	/* This is the Carbon handle kept behind the 24-bit program's zone handle, not a handle the program can address. */
	h = o->new_handle ? o->new_handle(o->ctx, size) : m->carbon->new_handle(m->carbon->ctx, size, 0);
	if (!h)
		return;
	if (size > 0 && carbon_data(h))
		memcpy(carbon_data(h), host_of(m, classic_zone_deref(m->zone, z)), (size_t)size);
	if (o->add)
		o->add(o->ctx, h, (uint32_t)type, id, name);
	if (m->carbon->res_error(m->carbon->ctx) != 0 || !add_pair(&m->rh, z, h)) {
		m->carbon->dispose_handle(m->carbon->ctx, h);
		return;
	}
	m->rh.pairs[pair_index_z(&m->rh, z)].changed = 1;  /* AddResource sets resChanged */
	classic_zone_set_flags(m->zone, z, CLASSIC_FLAG_RESOURCE, CLASSIC_FLAG_RESOURCE);
}

/* ---- the information calls ---- */

int16_t classic24_GetResAttrs(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	return h && o->get_attrs ? o->get_attrs(o->ctx, h) : 0;
}

void classic24_SetResAttrs(void *zh, int16_t attrs)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (!h)
		return;
	if (o->set_attrs)
		o->set_attrs(o->ctx, h, attrs);
	classic_zone_set_flags(m->zone, z, CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_LOCKED,
		(uint8_t)((attrs & RES_ATTR_PURGEABLE ? CLASSIC_FLAG_PURGEABLE : 0) | (attrs & RES_ATTR_LOCKED ? CLASSIC_FLAG_LOCKED : 0)));
}

void classic24_GetResInfo(void *zh, void *id, void *type, void *name)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (h && o->get_info)
		o->get_info(o->ctx, h, id, type, name);
}

void classic24_SetResInfo(void *zh, int16_t id, void *name)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	if (h && o->set_info)
		o->set_info(o->ctx, h, id, name);
}

int16_t classic24_HomeResFile(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	return h && o->home_file ? o->home_file(o->ctx, h) : -1;
}

int32_t classic24_GetResourceSizeOnDisk(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	return h && o->size_on_disk ? o->size_on_disk(o->ctx, h) : -1;
}

int32_t classic24_RsrcMapEntry(void *zh)
{
	struct classic_mem *m = heap24();
	const struct classic_res_ops *o = ops_of(m);
	uint32_t z;
	void *h = carbon_for(m, zh, &z);

	return h && o->map_entry ? o->map_entry(o->ctx, h) : 0;
}
