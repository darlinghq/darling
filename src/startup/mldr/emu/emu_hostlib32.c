/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_hostobj32.h"
#include "emu_lowheap32.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <unistd.h>

#define I386 EMU_HL_ABI_I386
#define HOST EMU_HL_ABI_X86_64

// A twin: data in one layout and its copy in the other (emu_hostlib32.h)
enum twin_owner { TWIN_GUEST, TWIN_HOST };

struct twin {
	uint32_t guest;            // the guest bytes: the guest's own, or our copy of host data (arena block)
	uint32_t gsize;
	uint8_t* host;             // the host bytes: the host's own, or our copy of guest data (malloc)
	size_t hsize;
	const struct emu_hl_library* lib;
	uint16_t type;             // of one element
	uint32_t count;
	uint8_t owner;
	bool kept;                 // the library keeps it: lives until released
	bool temp;                 // for one call: freed at its end
	bool readonly;             // passed as a pointer to const: the side it was passed to does not write it back
	bool raw;                  // plain bytes, the same on both sides (host memory above 4 GiB lent to a callback)
	bool handle;               // an address only: a host object of an opaque type above 4 GiB (no bytes are copied)
	bool dead;                 // its host memory was freed: out of the tables, freed once no call can still use it
	struct twin* next_dead;
	uint64_t epoch;            // the last update it had
	struct twin* anchor;       // a kept twin made in a call on a kept one goes when that one is released
	uint8_t* snap;             // the guest bytes as of the last update, gsize of them
	uint32_t inner_count;      // a twin of a pointer an out argument received: the length of the array it points to
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static __thread bool t_locked;
static unsigned g_inflight;        // calls and callbacks between their conversion in and out
static pthread_once_t g_hook_once = PTHREAD_ONCE_INIT;

static void lock(void)
{
	pthread_mutex_lock(&g_lock);
	t_locked = true;
}

static void unlock(void)
{
	t_locked = false;
	pthread_mutex_unlock(&g_lock);
}
static struct twin** g_by_guest; // sorted by guest address
static struct twin** g_by_host;  // sorted by host address
static size_t g_ntwins, g_captwins;
static uint64_t g_epoch;

// What one call (or callback) converted: its temporary twins, and the twins to bring back up to date after it
struct conv {
	const struct emu_hl_library* lib;
	const char* name;
	struct twin** list;
	size_t n, cap;
	int err;
	bool keep;                 // twins made now are kept (they hang off a kept one)
	bool host_temp;            // host data the guest gets a copy of is only lent for this callback
	struct twin* anchor;       // the kept twin of the call's first argument, if it has one
};

static void conv_fail(struct conv* c, const char* what, const char* detail)
{
	if (c->err == 0)
		dprintf(2, "[mldr/emu32] %s: %s%s%s\n", c->name ? c->name : "?", what, detail ? ": " : "", detail ? detail : "");
	c->err = -ENOTSUP;
}

static void conv_note(struct conv* c, struct twin* t)
{
	for (size_t i = 0; i < c->n; i++)
		if (c->list[i] == t)
			return;
	if (c->n == c->cap) {
		const size_t ncap = c->cap ? 2 * c->cap : 16;
		struct twin** nl = realloc(c->list, ncap * sizeof(*nl));
		if (nl == NULL) {
			conv_fail(c, "out of memory", NULL);
			return;
		}
		c->list = nl;
		c->cap = ncap;
	}
	c->list[c->n++] = t;
}

static const struct emu_hl_type* ty(const struct emu_hl_library* lib, uint16_t i)
{
	return &lib->types[i];
}

// A pointer to this type needs no conversion: the same bytes on both sides, or a handle the guest does not look into
static bool passes_as_is(const struct emu_hl_library* lib, uint16_t i)
{
	const struct emu_hl_type* t = ty(lib, i);
	return (t->flags & EMU_HL_F_SAME) || t->kind == EMU_HL_VOID || t->kind == EMU_HL_OPAQUE;
}

static int64_t load_int(const void* p, uint32_t size, bool is_signed)
{
	switch (size) {
	case 1: return is_signed ? (int64_t)*(const int8_t*)p : (int64_t)*(const uint8_t*)p;
	case 2: { int16_t v; memcpy(&v, p, 2); return is_signed ? (int64_t)v : (int64_t)(uint16_t)v; }
	case 4: { int32_t v; memcpy(&v, p, 4); return is_signed ? (int64_t)v : (int64_t)(uint32_t)v; }
	case 8: { int64_t v; memcpy(&v, p, 8); return v; }
	default: return 0;
	}
}

static void store_int(void* p, uint32_t size, int64_t v)
{
	switch (size) {
	case 1: *(int8_t*)p = (int8_t)v; break;
	case 2: { int16_t x = (int16_t)v; memcpy(p, &x, 2); break; }
	case 4: { int32_t x = (int32_t)v; memcpy(p, &x, 4); break; }
	case 8: memcpy(p, &v, 8); break;
	}
}

// --- the twin table ---

static bool table_grow(void)
{
	if (g_ntwins < g_captwins)
		return true;
	const size_t ncap = g_captwins ? 2 * g_captwins : 64;
	struct twin** a = realloc(g_by_guest, ncap * sizeof(*a));
	if (a == NULL)
		return false;
	g_by_guest = a;
	struct twin** b = realloc(g_by_host, ncap * sizeof(*b));
	if (b == NULL)
		return false;
	g_by_host = b;
	g_captwins = ncap;
	return true;
}

static size_t lower_bound(struct twin** arr, uintptr_t key, bool by_host)
{
	size_t lo = 0, hi = g_ntwins;
	while (lo < hi) {
		const size_t mid = (lo + hi) / 2;
		const uintptr_t k = by_host ? (uintptr_t)arr[mid]->host : arr[mid]->guest;
		if (k < key)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo;
}

// The pages below 4 GiB where copies of host objects start: a freed block on none of them needs no look at the tables.
// Bits are set, never cleared: a stale one only costs a look.
static uint64_t g_twin_pages[(1u << 20) / 64];

static void table_insert(struct twin* t)
{
	if (t->owner == TWIN_HOST && (uintptr_t)t->host < EMU_GUEST32_TOP) {
		const uint32_t page = (uint32_t)((uintptr_t)t->host >> 12);
		__atomic_fetch_or(&g_twin_pages[page / 64], 1ull << (page % 64), __ATOMIC_RELAXED);
	}
	size_t i = lower_bound(g_by_guest, t->guest, false);
	memmove(&g_by_guest[i + 1], &g_by_guest[i], (g_ntwins - i) * sizeof(*g_by_guest));
	g_by_guest[i] = t;
	i = lower_bound(g_by_host, (uintptr_t)t->host, true);
	memmove(&g_by_host[i + 1], &g_by_host[i], (g_ntwins - i) * sizeof(*g_by_host));
	g_by_host[i] = t;
	g_ntwins++;
}

static void table_remove(struct twin* t)
{
	for (int pass = 0; pass < 2; pass++) {
		struct twin** arr = pass ? g_by_host : g_by_guest;
		for (size_t i = lower_bound(arr, pass ? (uintptr_t)t->host : t->guest, pass); i < g_ntwins; i++) {
			if (arr[i] == t) {
				memmove(&arr[i], &arr[i + 1], (g_ntwins - i - 1) * sizeof(*arr));
				break;
			}
		}
	}
	g_ntwins--;
}

// The twin whose guest (or host) bytes contain addr; the innermost-starting one if several do
static struct twin* find_containing(uintptr_t addr, bool by_host)
{
	struct twin** arr = by_host ? g_by_host : g_by_guest;
	size_t i = lower_bound(arr, addr + 1, by_host);
	while (i-- > 0) {
		struct twin* t = arr[i];
		const uintptr_t start = by_host ? (uintptr_t)t->host : t->guest;
		const size_t size = by_host ? t->hsize : t->gsize;
		if (addr - start < size || (size == 0 && addr == start))
			return t;
		if (addr - start > (1u << 24)) // nothing that large: stop looking
			break;
	}
	return NULL;
}

// Twins are taken out of the tables at once but freed only when no call or callback is in progress: one in progress
// may still hold them in its list (where a dead one is skipped).
static struct twin* g_dead;

static void twin_free(struct twin* t)
{
	if (t->dead)
		return;
	table_remove(t);
	t->dead = true;
	t->next_dead = g_dead;
	g_dead = t;
}

static void dead_free(void)
{
	while (g_dead != NULL) {
		struct twin* t = g_dead;
		g_dead = t->next_dead;
		t->dead = false;
		if (t->owner == TWIN_GUEST)
			free(t->host);
		else
			(void)emu_arena32_free(t->guest, true);
		free(t->snap);
		free(t);
	}
}

// A low-heap block is freed: copies of host objects in it go.
static void on_host_free(void* p, size_t size)
{
	if (t_locked) // the bridge's own bookkeeping
		return;
	if (__atomic_load_n(&g_ntwins, __ATOMIC_RELAXED) == 0 || (uintptr_t)p >= EMU_GUEST32_TOP)
		return;
	bool any = false;
	for (uint64_t page = (uintptr_t)p >> 12; !any && page <= ((uintptr_t)p + size - 1) >> 12 && page < (1u << 20); page++)
		any = (__atomic_load_n(&g_twin_pages[page / 64], __ATOMIC_RELAXED) >> (page % 64)) & 1;
	if (!any)
		return;
	lock();
	for (size_t i = lower_bound(g_by_host, (uintptr_t)p, true); i < g_ntwins;) {
		struct twin* t = g_by_host[i];
		if ((uintptr_t)t->host >= (uintptr_t)p + size)
			break;
		if (t->owner == TWIN_HOST && !t->raw) {
			twin_free(t);
		} else {
			i++;
		}
	}
	if (g_inflight == 0)
		dead_free();
	unlock();
}

static void register_hook(void)
{
	emu_lowheap32_set_free_hook(on_host_free);
}

// Offset `off` into a `ti` in the `from` ABI, as an offset in the `to` ABI; -1 when it falls in padding or inside a
// value whose size changes.
static int64_t map_offset(const struct emu_hl_library* lib, uint16_t ti, uint64_t off, int from, int to)
{
	const struct emu_hl_type* t = ty(lib, ti);
	if (off == 0)
		return 0;
	switch (t->kind) {
	case EMU_HL_STRUCT:
	case EMU_HL_UNION:
		for (uint32_t i = 0; i < t->count; i++) {
			const struct emu_hl_field* f = &lib->fields[t->first + i];
			const uint64_t fo = f->offset_bits[from] / 8;
			const uint32_t fs = ty(lib, f->type)->size[from];
			if (f->bits == 0 && off >= fo && off < fo + fs) {
				const int64_t inner = map_offset(lib, f->type, off - fo, from, to);
				return inner < 0 ? -1 : (int64_t)(f->offset_bits[to] / 8) + inner;
			}
		}
		return -1;
	case EMU_HL_ARRAY: {
		const struct emu_hl_type* e = ty(lib, t->ref);
		if (e->size[from] == 0)
			return -1;
		const int64_t inner = map_offset(lib, t->ref, off % e->size[from], from, to);
		return inner < 0 ? -1 : (int64_t)(off / e->size[from]) * e->size[to] + inner;
	}
	default:
		return t->size[from] == t->size[to] ? (int64_t)off : -1;
	}
}

static int64_t twin_map(const struct twin* t, uint64_t off, int from, int to)
{
	if (t->raw)
		return (int64_t)off;
	const struct emu_hl_type* e = ty(t->lib, t->type);
	if (e->size[from] == 0)
		return off == 0 ? 0 : -1;
	const int64_t inner = map_offset(t->lib, t->type, off % e->size[from], from, to);
	return inner < 0 ? -1 : (int64_t)(off / e->size[from]) * e->size[to] + inner;
}

// --- selectors: the type a union holds, or a pointer points to, chosen by looking at the data (emu_hostlib.h) ---

struct sel_cache {
	const struct emu_hl_library* lib;
	int16_t* self;     // per type: the selector of the type itself, -1 for none
	int16_t* field;    // per field (index into lib->fields): the selector of the field, -1 for none
};
static struct sel_cache g_sel[32];
static size_t g_nsel;
static const struct emu_hl_selector* g_sel_rows[256];
static size_t g_nsel_rows;

static const struct sel_cache* sel_cache_of(const struct emu_hl_library* lib)
{
	for (size_t i = 0; i < g_nsel; i++)
		if (g_sel[i].lib == lib)
			return &g_sel[i];
	if (g_nsel_rows == 0) {
		for (size_t l = 0; l < emu_hl_selector_list_count; l++)
			for (const struct emu_hl_selector* s = emu_hl_selectors[l]; s->type != NULL; s++)
				if (g_nsel_rows < sizeof(g_sel_rows) / sizeof(g_sel_rows[0]))
					g_sel_rows[g_nsel_rows++] = s;
	}
	if (g_nsel == sizeof(g_sel) / sizeof(g_sel[0]))
		return NULL;
	uint32_t nfields = 0;
	for (size_t i = 0; i < lib->ntypes; i++)
		if ((lib->types[i].kind == EMU_HL_STRUCT || lib->types[i].kind == EMU_HL_UNION) &&
		    lib->types[i].first + lib->types[i].count > nfields)
			nfields = lib->types[i].first + lib->types[i].count;
	struct sel_cache* sc = &g_sel[g_nsel];
	sc->lib = lib;
	sc->self = malloc(lib->ntypes * sizeof(*sc->self));
	sc->field = malloc((nfields ? nfields : 1) * sizeof(*sc->field));
	if (sc->self == NULL || sc->field == NULL) {
		free(sc->self);
		free(sc->field);
		return NULL;
	}
	memset(sc->self, 0xff, lib->ntypes * sizeof(*sc->self));
	memset(sc->field, 0xff, (nfields ? nfields : 1) * sizeof(*sc->field));
	for (size_t r = 0; r < g_nsel_rows; r++) {
		const int ti = emu_hl_type_named(lib, g_sel_rows[r]->type);
		if (ti < 0)
			continue;
		if (g_sel_rows[r]->field == NULL) {
			sc->self[ti] = (int16_t)r;
			continue;
		}
		const struct emu_hl_type* t = &lib->types[ti];
		if (t->kind != EMU_HL_STRUCT && t->kind != EMU_HL_UNION)
			continue;
		for (uint32_t f = 0; f < t->count; f++)
			if (strcmp(lib->fields[t->first + f].name, g_sel_rows[r]->field) == 0)
				sc->field[t->first + f] = (int16_t)r;
	}
	g_nsel++;
	return sc;
}

static const struct emu_hl_selector* sel_self(const struct emu_hl_library* lib, uint16_t ti)
{
	const struct sel_cache* sc = sel_cache_of(lib);
	return sc != NULL && sc->self[ti] >= 0 ? g_sel_rows[sc->self[ti]] : NULL;
}

static const struct emu_hl_selector* sel_field(const struct emu_hl_library* lib, uint32_t field_index)
{
	const struct sel_cache* sc = sel_cache_of(lib);
	return sc != NULL && sc->field[field_index] >= 0 ? g_sel_rows[sc->field[field_index]] : NULL;
}

static void* sel_host_ptr(const struct emu_hl_sel_ctx* ctx, uint64_t value)
{
	if (value == 0)
		return NULL;
	if (ctx->abi != I386)
		return (void*)(uintptr_t)value;
	struct twin* t = find_containing((uintptr_t)value, false);
	if (t == NULL)
		return (void*)(uintptr_t)value;
	const int64_t off = twin_map(t, value - t->guest, I386, HOST);
	return off < 0 ? NULL : t->host + off;
}

// The type selector s names for the data of `container` at base (in abi); `chosen` is the union the choice is among:
// a member of that name, else a type of that name. -1: no choice.
static int sel_choose(const struct emu_hl_library* lib, const struct emu_hl_selector* s, uint16_t container,
	int chosen, const uint8_t* base, int abi)
{
	const struct emu_hl_sel_ctx ctx = { .lib = lib, .type = container, .base = base, .abi = abi,
		.host_ptr = sel_host_ptr };
	const char* name = s->select(&ctx);
	if (name == NULL)
		return -1;
	int ti = chosen >= 0 ? emu_hl_field_type(lib, (uint16_t)chosen, name) : -1;
	if (ti < 0)
		ti = emu_hl_type_named(lib, name);
	return ti;
}

// --- conversion of values ---

static void sync_g2h(struct conv* c, struct twin* t);
static void sync_h2g(struct conv* c, struct twin* t);
static void* g2h_ptr(struct conv* c, uint16_t ptr_type, uint32_t gv, uint32_t count, bool keep);
static uint32_t h2g_ptr(struct conv* c, uint16_t ptr_type, void* hv, uint32_t count, bool is_string);

// A bitfield's bits, from `from` at bit `from_bit` to `to` at bit `to_bit` (both ABIs are little-endian: bit n of a
// struct is bit n % 8 of its byte n / 8)
static void copy_bits(const uint8_t* from, uint32_t from_bit, uint8_t* to, uint32_t to_bit, uint32_t width)
{
	for (uint32_t i = 0; i < width; i++) {
		const uint32_t fb = from_bit + i, tb = to_bit + i;
		const uint8_t mask = (uint8_t)(1u << (tb % 8));
		if (from[fb / 8] & (1u << (fb % 8)))
			to[tb / 8] |= mask;
		else
			to[tb / 8] &= (uint8_t)~mask;
	}
}
static void* g2h_ptr_to(struct conv* c, uint16_t pointee, bool readonly, uint32_t gv, uint32_t count, bool keep);
static uint32_t h2g_ptr_to(struct conv* c, uint16_t pointee, bool readonly, void* hv, uint32_t count, bool is_string);

static uint32_t field_count(const struct emu_hl_library* lib, const struct emu_hl_type* st, const struct emu_hl_field* f,
	const uint8_t* base, int abi)
{
	if (f->ann == EMU_HL_FA_COUNT_CONST)
		return f->count;
	if (f->ann != EMU_HL_FA_COUNT_FIELD || f->count >= st->count)
		return 1;
	const struct emu_hl_field* nf = &lib->fields[st->first + f->count];
	const struct emu_hl_type* nt = ty(lib, nf->type);
	if (nt->kind != EMU_HL_SINT && nt->kind != EMU_HL_UINT)
		return 1;
	const int64_t n = load_int(base + nf->offset_bits[abi] / 8, nt->size[abi], nt->kind == EMU_HL_SINT);
	return n < 0 ? 0 : (n > (1 << 24) ? (1 << 24) : (uint32_t)n);
}

// The guest value at g (and the snapshot of it, when there is one: values the guest did not change are left alone)
// into the host value at h
static void g2h_value(struct conv* c, uint16_t ti, const uint8_t* g, uint8_t* h, const uint8_t* snap, uint32_t count,
	bool is_string)
{
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* t = ty(lib, ti);
	const uint32_t gs = t->size[I386], hs = t->size[HOST];
	if (snap != NULL && memcmp(g, snap, gs) == 0)
		return;
	if (t->flags & EMU_HL_F_SAME) {
		memcpy(h, g, gs);
		return;
	}
	switch (t->kind) {
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		store_int(h, hs, load_int(g, gs, t->kind == EMU_HL_SINT));
		break;
	case EMU_HL_FLOAT:
		memcpy(h, g, gs < hs ? gs : hs);
		break;
	case EMU_HL_POINTER: {
		uint32_t gv;
		memcpy(&gv, g, 4);
		void* hv = g2h_ptr(c, ti, gv, count, c->keep);
		(void)is_string;
		memcpy(h, &hv, sizeof(hv));
		break;
	}
	case EMU_HL_ARRAY: {
		const struct emu_hl_type* e = ty(lib, t->ref);
		for (uint32_t i = 0; i < t->count; i++)
			g2h_value(c, t->ref, g + i * e->size[I386], h + i * e->size[HOST],
				snap ? snap + i * e->size[I386] : NULL, 1, false);
		break;
	}
	case EMU_HL_STRUCT:
		for (uint32_t i = 0; i < t->count; i++) {
			const struct emu_hl_field* f = &lib->fields[t->first + i];
			if (f->bits != 0) {
				copy_bits(g, f->offset_bits[I386], h, f->offset_bits[HOST], f->bits);
				continue;
			}
			const uint32_t go = f->offset_bits[I386] / 8;
			const struct emu_hl_selector* s = sel_field(lib, t->first + i);
			if (s != NULL) {
				const struct emu_hl_type* ft = ty(lib, f->type);
				if (snap != NULL && memcmp(g + go, snap + go, ft->size[I386]) == 0)
					continue;
				uint8_t* hf = h + f->offset_bits[HOST] / 8;
				if (ft->kind == EMU_HL_UNION) {
					const int ct = sel_choose(lib, s, ti, f->type, g, I386);
					if (ct >= 0 && ty(lib, ct)->size[I386] <= ft->size[I386] &&
					    ty(lib, ct)->size[HOST] <= ft->size[HOST]) {
						memset(hf, 0, ft->size[HOST]);
						g2h_value(c, (uint16_t)ct, g + go, hf, NULL, 1, false);
						continue;
					}
				} else if (ft->kind == EMU_HL_POINTER) {
					const int ct = sel_choose(lib, s, ti, -1, g, I386);
					if (ct >= 0) {
						uint32_t gv;
						memcpy(&gv, g + go, 4);
						void* hv = g2h_ptr_to(c, (uint16_t)ct, false, gv, field_count(lib, t, f, g, I386), c->keep);
						memcpy(hf, &hv, sizeof(hv));
						continue;
					}
				}
			}
			g2h_value(c, f->type, g + go, h + f->offset_bits[HOST] / 8, snap ? snap + go : NULL,
				field_count(lib, t, f, g, I386), f->ann == EMU_HL_FA_STRING);
		}
		break;
	case EMU_HL_UNION: {
		const struct emu_hl_selector* s = sel_self(lib, ti);
		const int ct = s != NULL ? sel_choose(lib, s, ti, ti, g, I386) : -1;
		memset(h, 0, hs);
		if (ct >= 0 && ty(lib, ct)->size[I386] <= gs && ty(lib, ct)->size[HOST] <= hs) {
			g2h_value(c, (uint16_t)ct, g, h, NULL, 1, false);
			break;
		}
		// the members are not told apart: the bytes are copied, and a pointer member keeps its value (host
		// pointers the guest can hold are below 4 GiB)
		memcpy(h, g, gs < hs ? gs : hs);
		break;
	}
	default:
		conv_fail(c, "cannot convert", t->name);
	}
}

static void h2g_value(struct conv* c, uint16_t ti, const uint8_t* h, uint8_t* g, uint32_t count, bool is_string)
{
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* t = ty(lib, ti);
	const uint32_t gs = t->size[I386], hs = t->size[HOST];
	if (t->flags & EMU_HL_F_SAME) {
		memcpy(g, h, gs);
		return;
	}
	switch (t->kind) {
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		store_int(g, gs, load_int(h, hs, t->kind == EMU_HL_SINT));
		break;
	case EMU_HL_FLOAT:
		memcpy(g, h, gs < hs ? gs : hs);
		break;
	case EMU_HL_POINTER: {
		void* hv;
		memcpy(&hv, h, sizeof(hv));
		uint32_t gv;
		const struct emu_hl_type* pt = ty(lib, t->ref);
		if ((uintptr_t)hv >= EMU_GUEST32_TOP && passes_as_is(lib, t->ref) && pt->kind != EMU_HL_OPAQUE && !is_string &&
		    !(pt->flags & EMU_HL_F_CHAR) && !c->host_temp) {
			// a field pointing into a library's own data above 4 GiB (a constant table): the guest sees NULL, and
			// the host keeps its pointer as long as the guest does not change the field
			gv = 0;
		} else {
			gv = h2g_ptr(c, ti, hv, count, is_string);
		}
		memcpy(g, &gv, 4);
		break;
	}
	case EMU_HL_ARRAY: {
		const struct emu_hl_type* e = ty(lib, t->ref);
		for (uint32_t i = 0; i < t->count; i++)
			h2g_value(c, t->ref, h + i * e->size[HOST], g + i * e->size[I386], 1, false);
		break;
	}
	case EMU_HL_STRUCT:
		for (uint32_t i = 0; i < t->count; i++) {
			const struct emu_hl_field* f = &lib->fields[t->first + i];
			if (f->bits != 0) {
				copy_bits(h, f->offset_bits[HOST], g, f->offset_bits[I386], f->bits);
				continue;
			}
			const struct emu_hl_selector* s = sel_field(lib, t->first + i);
			if (s != NULL) {
				const struct emu_hl_type* ft = ty(lib, f->type);
				const uint8_t* hf = h + f->offset_bits[HOST] / 8;
				uint8_t* gf = g + f->offset_bits[I386] / 8;
				if (ft->kind == EMU_HL_UNION) {
					const int ct = sel_choose(lib, s, ti, f->type, h, HOST);
					if (ct >= 0 && ty(lib, ct)->size[I386] <= ft->size[I386] &&
					    ty(lib, ct)->size[HOST] <= ft->size[HOST]) {
						memset(gf, 0, ft->size[I386]);
						h2g_value(c, (uint16_t)ct, hf, gf, 1, false);
						continue;
					}
				} else if (ft->kind == EMU_HL_POINTER) {
					const int ct = sel_choose(lib, s, ti, -1, h, HOST);
					if (ct >= 0) {
						void* hv;
						memcpy(&hv, hf, sizeof(hv));
						const uint32_t gv = h2g_ptr_to(c, (uint16_t)ct, false, hv, field_count(lib, t, f, h, HOST),
							false);
						memcpy(gf, &gv, 4);
						continue;
					}
				}
			}
			h2g_value(c, f->type, h + f->offset_bits[HOST] / 8, g + f->offset_bits[I386] / 8,
				field_count(lib, t, f, h, HOST), f->ann == EMU_HL_FA_STRING);
		}
		break;
	case EMU_HL_UNION: {
		const struct emu_hl_selector* s = sel_self(lib, ti);
		const int ct = s != NULL ? sel_choose(lib, s, ti, ti, h, HOST) : -1;
		if (ct >= 0 && ty(lib, ct)->size[I386] <= gs && ty(lib, ct)->size[HOST] <= hs) {
			memset(g, 0, gs);
			h2g_value(c, (uint16_t)ct, h, g, 1, false);
			break;
		}
		memcpy(g, h, gs < hs ? gs : hs);
		break;
	}
	default:
		conv_fail(c, "cannot convert", t->name);
	}
}

// --- twins ---

static struct twin* twin_new(struct conv* c, uint16_t elem, uint32_t count, enum twin_owner owner, uint32_t guest,
	void* host)
{
	const struct emu_hl_type* e = ty(c->lib, elem);
	if (e->kind == EMU_HL_FOREIGN || e->kind == EMU_HL_FUNCTION || (e->size[I386] == 0 && count != 0)) {
		conv_fail(c, "no layout for", e->name);
		return NULL;
	}
	struct twin* t = calloc(1, sizeof(*t));
	if (t == NULL || !table_grow()) {
		free(t);
		conv_fail(c, "out of memory", NULL);
		return NULL;
	}
	t->lib = c->lib;
	t->anchor = c->anchor;
	t->type = elem;
	t->count = count;
	t->owner = owner;
	t->gsize = e->size[I386] * count;
	t->hsize = (size_t)e->size[HOST] * count;
	t->snap = malloc(t->gsize ? t->gsize : 1);
	if (owner == TWIN_GUEST) {
		t->guest = guest;
		t->host = calloc(1, t->hsize ? t->hsize : 1);
	} else {
		t->host = host;
		t->guest = emu_arena32_alloc(t->gsize ? t->gsize : 1, 0);
	}
	if (t->snap == NULL || (owner == TWIN_GUEST ? t->host == NULL : t->guest == 0)) {
		if (owner == TWIN_GUEST)
			free(t->host);
		else if (t->guest)
			(void)emu_arena32_free(t->guest, true);
		free(t->snap);
		free(t);
		conv_fail(c, "out of memory for a twin of", e->name);
		return NULL;
	}
	table_insert(t);
	return t;
}

// The whole of a twin from the guest side to the host side (only what changed since the last update), then on through
// the pointers in it
static void sync_g2h(struct conv* c, struct twin* t)
{
	if (t->epoch == g_epoch || t->dead)
		return;
	t->epoch = g_epoch;
	conv_note(c, t);
	if (t->owner == TWIN_HOST && t->readonly)
		return;
	if (t->raw) {
		const uint8_t* g = (const uint8_t*)(uintptr_t)t->guest;
		for (uint32_t i = 0; i < t->gsize; i++)
			if (g[i] != t->snap[i])
				t->host[i] = g[i];
		return;
	}
	const struct emu_hl_type* e = ty(t->lib, t->type);
	const bool keep = c->keep;
	struct twin* const anchor = c->anchor;
	const struct emu_hl_library* const lib = c->lib;
	c->lib = t->lib; // a twin another library made: its types are in that library's description
	c->keep = t->kept;
	if (t->kept)
		c->anchor = t->anchor ? t->anchor : t;
	for (uint32_t i = 0; i < t->count && c->err == 0; i++)
		g2h_value(c, t->type, (const uint8_t*)(uintptr_t)t->guest + i * e->size[I386], t->host + i * e->size[HOST],
			t->snap + i * e->size[I386], 1, false);
	c->keep = keep;
	c->anchor = anchor;
	c->lib = lib;
}

static void sync_h2g(struct conv* c, struct twin* t)
{
	if (t->epoch == g_epoch || t->dead)
		return;
	t->epoch = g_epoch;
	if (t->owner == TWIN_GUEST && t->readonly)
		return;
	if (t->raw) {
		memcpy((void*)(uintptr_t)t->guest, t->host, t->gsize);
		memcpy(t->snap, t->host, t->gsize);
		return;
	}
	const struct emu_hl_type* e = ty(t->lib, t->type);
	const bool keep = c->keep;
	struct twin* const anchor = c->anchor;
	const struct emu_hl_library* const lib = c->lib;
	c->lib = t->lib;
	c->keep = t->kept;
	if (t->kept)
		c->anchor = t->anchor ? t->anchor : t;
	// into a copy first: guest memory is written only where it changes
	uint8_t* out = t->owner == TWIN_GUEST ? malloc(t->gsize ? t->gsize : 1) : (uint8_t*)(uintptr_t)t->guest;
	if (out == NULL) {
		conv_fail(c, "out of memory", NULL);
		c->keep = keep;
		c->anchor = anchor;
		c->lib = lib;
		return;
	}
	if (out != (uint8_t*)(uintptr_t)t->guest)
		memcpy(out, (const void*)(uintptr_t)t->guest, t->gsize);
	const uint32_t inner = e->kind == EMU_HL_POINTER && t->inner_count ? t->inner_count : 1;
	for (uint32_t i = 0; i < t->count && c->err == 0; i++)
		h2g_value(c, t->type, t->host + i * e->size[HOST], out + i * e->size[I386], inner, false);
	c->keep = keep;
	c->anchor = anchor;
	c->lib = lib;
	if (out != (uint8_t*)(uintptr_t)t->guest) {
		if (memcmp(out, (const void*)(uintptr_t)t->guest, t->gsize) != 0)
			memcpy((void*)(uintptr_t)t->guest, out, t->gsize);
		free(out);
	}
	memcpy(t->snap, (const void*)(uintptr_t)t->guest, t->gsize);
}

// Walks the twins reachable through the pointers of t (host side), bringing them up to date guest to host: the guest
// may have written into data hanging off a twin it passed.
static void walk_g2h(struct conv* c, uint16_t ti, uint8_t* h, uint32_t count);

static void walk_twin_g2h(struct conv* c, struct twin* t)
{
	if (t->epoch == g_epoch)
		return;
	sync_g2h(c, t);
	if (!t->raw) {
		const struct emu_hl_library* const lib = c->lib;
		c->lib = t->lib;
		walk_g2h(c, t->type, t->host, t->count);
		c->lib = lib;
	}
}

static void walk_g2h(struct conv* c, uint16_t ti, uint8_t* h, uint32_t count)
{
	const struct emu_hl_type* t = ty(c->lib, ti);
	if ((t->flags & EMU_HL_F_SAME) || c->err)
		return;
	for (uint32_t n = 0; n < count; n++, h += t->size[HOST]) {
		switch (t->kind) {
		case EMU_HL_POINTER: {
			void* hv;
			memcpy(&hv, h, sizeof(hv));
			if (hv != NULL && !passes_as_is(c->lib, t->ref)) {
				struct twin* child = find_containing((uintptr_t)hv, true);
				if (child != NULL)
					walk_twin_g2h(c, child);
			}
			break;
		}
		case EMU_HL_ARRAY:
			walk_g2h(c, t->ref, h, t->count);
			break;
		case EMU_HL_STRUCT:
			for (uint32_t i = 0; i < t->count; i++) {
				const struct emu_hl_field* f = &c->lib->fields[t->first + i];
				walk_g2h(c, f->type, h + f->offset_bits[HOST] / 8, 1);
			}
			break;
		default:
			break;
		}
	}
}

// --- pointers ---

struct callback {
	uint32_t guest_fn;
	const struct emu_hl_library* lib;
	uint16_t type;
};
static void* callback_for(struct conv* c, uint32_t guest_fn, uint16_t fn_type);
static const struct callback* callback_of(const void* host_fn);

static void* g2h_ptr(struct conv* c, uint16_t ptr_type, uint32_t gv, uint32_t count, bool keep)
{
	return g2h_ptr_to(c, ty(c->lib, ptr_type)->ref, (ty(c->lib, ptr_type)->flags & EMU_HL_F_CONST) != 0, gv, count,
		keep);
}

static void* g2h_ptr_to(struct conv* c, uint16_t pointee, bool readonly, uint32_t gv, uint32_t count, bool keep)
{
	if (gv == 0 || c->err)
		return NULL;
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* pt = ty(lib, pointee);
	if (pt->kind == EMU_HL_FUNCTION) {
		void* host = emu_dlsym32_stub_target(gv);
		return host ? host : callback_for(c, gv, pointee);
	}
	if (pt->kind == EMU_HL_VOID) {
		// a pointer to anything: the guest's copy of host data stands for that data
		struct twin* t = find_containing(gv, false);
		if (t != NULL) {
			const int64_t off = twin_map(t, gv - t->guest, I386, HOST);
			if (off >= 0)
				return t->host + off;
		}
		return (void*)(uintptr_t)gv;
	}
	if (pt->kind == EMU_HL_OPAQUE) {
		const struct twin* t = find_containing(gv, false);
		if (t != NULL && t->handle && t->guest == gv)
			return t->host;
	}
	if (passes_as_is(lib, pointee))
		return (void*)(uintptr_t)gv;
	const struct emu_hl_selector* sel = pt->kind == EMU_HL_STRUCT ? sel_self(lib, pointee) : NULL;
	if (sel != NULL) {
		const int ct = sel_choose(lib, sel, pointee, -1, (const uint8_t*)(uintptr_t)gv, I386);
		if (ct >= 0) {
			pointee = (uint16_t)ct;
			pt = ty(lib, pointee);
		}
	}
	struct twin* t = find_containing(gv, false);
	if (t != NULL) {
		if (!readonly)
			t->readonly = false;
		const int64_t off = twin_map(t, gv - t->guest, I386, HOST);
		if (off < 0) {
			conv_fail(c, "a pointer into the middle of a converted value", pt->name);
			return NULL;
		}
		walk_twin_g2h(c, t);
		return t->host + off;
	}
	t = twin_new(c, pointee, count ? count : 1, TWIN_GUEST, gv, NULL);
	if (t == NULL)
		return NULL;
	t->kept = keep;
	t->temp = !keep;
	t->readonly = readonly;
	memset(t->snap, 0, t->gsize);
	// the whole of it is new to the host side: convert without a snapshot
	t->epoch = ++g_epoch;
	conv_note(c, t);
	const bool k = c->keep;
	struct twin* const anchor = c->anchor;
	c->keep = keep;
	if (keep)
		c->anchor = t->anchor ? t->anchor : t;
	for (uint32_t i = 0; i < t->count && c->err == 0; i++)
		g2h_value(c, pointee, (const uint8_t*)(uintptr_t)gv + i * pt->size[I386], t->host + i * pt->size[HOST], NULL,
			1, false);
	c->keep = k;
	c->anchor = anchor;
	memcpy(t->snap, (const void*)(uintptr_t)gv, t->gsize);
	return t->host;
}

// How many bytes from host address p are readable, up to max
static size_t host_readable(const void* p, size_t max)
{
	size_t ok = 0;
	char probe;
	while (ok < max) {
		const uintptr_t at = (uintptr_t)p + ok;
		struct iovec local = { &probe, 1 }, remote = { (void*)at, 1 };
		if (process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != 1)
			break;
		ok = (at | 4095u) + 1 - (uintptr_t)p;
	}
	return ok < max ? ok : max;
}

#define LEND_MAX (64u * 1024u)

// Host memory above 4 GiB passed to a guest callback (a buffer on the host stack, say): the guest gets a copy of what
// can be read of it, up to LEND_MAX bytes, and what it changes there goes back after the callback.
// The guest's address for a host object of an opaque type above 4 GiB (such as a pattern in a cache file the library
// maps): a guest block that stands for it, the same one every time, which g2h_ptr_to turns back into the object. The
// guest does not look into the object, so nothing is copied; the block stays for as long as the program runs.
static uint32_t handle_of(struct conv* c, uint16_t pointee, void* hv)
{
	struct twin* t = find_containing((uintptr_t)hv, true);
	if (t != NULL && t->handle && t->host == hv)
		return t->guest;
	t = twin_new(c, pointee, 0, TWIN_HOST, 0, hv);
	if (t == NULL)
		return 0;
	t->handle = true;
	t->kept = true;
	t->anchor = NULL; // not released with what it came with
	return t->guest;
}

static uint32_t lend_raw(struct conv* c, void* hv, bool readonly)
{
	struct twin* t = find_containing((uintptr_t)hv, true);
	if (t != NULL && t->raw)
		return t->guest + (uint32_t)((uintptr_t)hv - (uintptr_t)t->host);
	const size_t n = host_readable(hv, LEND_MAX);
	t = n && table_grow() ? calloc(1, sizeof(*t)) : NULL;
	if (t != NULL) {
		t->lib = c->lib;
		t->raw = true;
		t->owner = TWIN_HOST;
		t->temp = true;
		t->readonly = readonly;
		t->count = 1;
		t->host = hv;
		t->hsize = t->gsize = (uint32_t)n;
		t->snap = malloc(n);
		t->guest = emu_arena32_alloc(n, 0);
		if (t->snap == NULL || t->guest == 0) {
			if (t->guest)
				(void)emu_arena32_free(t->guest, true);
			free(t->snap);
			free(t);
			t = NULL;
		}
	}
	if (t == NULL) {
		conv_fail(c, "cannot lend host memory above 4 GiB to the guest", NULL);
		return 0;
	}
	table_insert(t);
	conv_note(c, t);
	sync_h2g(c, t);
	return t->guest;
}

// Constant data in a library's image above 4 GiB (a table a function returns a pointer to const into), copied once
// for the guest: the same host address and size give the same copy. Called with the lock held.
struct const_copy {
	struct const_copy* next;
	const void* host;
	size_t size;
	uint32_t guest;
};
static struct const_copy* g_const_copies;

static uint32_t copy_of_const(const void* hv, size_t size)
{
	for (struct const_copy* k = g_const_copies; k != NULL; k = k->next)
		if (k->host == hv && k->size == size)
			return k->guest;
	Dl_info info;
	if (size == 0 || dladdr(hv, &info) == 0 || info.dli_fbase == NULL || host_readable((void*)hv, size) < size)
		return 0;
	struct const_copy* k = malloc(sizeof(*k));
	if (k == NULL)
		return 0;
	k->guest = emu_arena32_alloc(size, EMU_ARENA32_SHADOW);
	if (k->guest == 0 || emu_copy_to_guest((void*)(uintptr_t)k->guest, hv, size) != 0) {
		if (k->guest)
			(void)emu_arena32_free(k->guest, true);
		free(k);
		return 0;
	}
	k->host = hv;
	k->size = size;
	k->next = g_const_copies;
	g_const_copies = k;
	return k->guest;
}

static uint32_t h2g_ptr(struct conv* c, uint16_t ptr_type, void* hv, uint32_t count, bool is_string)
{
	return h2g_ptr_to(c, ty(c->lib, ptr_type)->ref, (ty(c->lib, ptr_type)->flags & EMU_HL_F_CONST) != 0, hv, count,
		is_string);
}

static uint32_t h2g_ptr_to(struct conv* c, uint16_t pointee, bool readonly, void* hv, uint32_t count, bool is_string)
{
	if (hv == NULL || c->err)
		return 0;
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* pt = ty(lib, pointee);
	if (pt->kind == EMU_HL_VOID) {
		// a pointer to anything: host data the guest has a copy of is seen there
		struct twin* t = find_containing((uintptr_t)hv, true);
		if (t != NULL) {
			const int64_t off = twin_map(t, (uintptr_t)hv - (uintptr_t)t->host, HOST, I386);
			if (off >= 0)
				return t->guest + (uint32_t)off;
		}
	}
	const struct emu_hl_selector* sel = pt->kind == EMU_HL_STRUCT ? sel_self(lib, pointee) : NULL;
	if (sel != NULL) {
		const int ct = sel_choose(lib, sel, pointee, -1, hv, HOST);
		if (ct >= 0) {
			pointee = (uint16_t)ct;
			pt = ty(lib, pointee);
		}
	}
	if (pt->kind == EMU_HL_FUNCTION) {
		const struct callback* cb = callback_of(hv);
		if (cb != NULL)
			return cb->guest_fn;
		char label[64];
		snprintf(label, sizeof(label), "%s function pointer", lib->name);
		const uint32_t stub = emu_dlsym32_wrap_typed(hv, label, lib, pointee, NULL, 0);
		if (stub == 0)
			conv_fail(c, "cannot make an i386 stub for a host function pointer", NULL);
		return stub;
	}
	if (passes_as_is(lib, pointee)) {
		if ((uintptr_t)hv < EMU_GUEST32_TOP)
			return (uint32_t)(uintptr_t)hv;
		if (pt->kind == EMU_HL_OPAQUE)
			return handle_of(c, pointee, hv);
		if (c->host_temp)
			return lend_raw(c, hv, readonly);
		// most likely a string in a library's read-only data
		uint32_t addr = 0;
		if ((is_string || (pt->flags & EMU_HL_F_CHAR)) && emu_dlsym32_intern_string(hv, &addr) == 0)
			return addr;
		// or a constant table in it
		if (readonly && pt->kind != EMU_HL_VOID && pt->kind != EMU_HL_OPAQUE &&
		    (addr = copy_of_const(hv, (size_t)pt->size[HOST] * (count ? count : 1))) != 0)
			return addr;
		conv_fail(c, "a host pointer above 4 GiB", pt->name);
		return 0;
	}
	struct twin* t = find_containing((uintptr_t)hv, true);
	if (t != NULL && t->owner == TWIN_HOST && (uintptr_t)hv == (uintptr_t)t->host &&
	    (t->lib != lib || t->type != pointee) && ty(t->lib, t->type)->size[HOST] < pt->size[HOST]) {
		// host memory used again for something larger: the old copy is stale
		twin_free(t);
		t = NULL;
	}
	if (t != NULL) {
		if (!readonly)
			t->readonly = false;
		const int64_t off = twin_map(t, (uintptr_t)hv - (uintptr_t)t->host, HOST, I386);
		if (off < 0) {
			conv_fail(c, "a host pointer into the middle of a converted value", pt->name);
			return 0;
		}
		if (count > t->count && t->owner == TWIN_HOST && off == 0) {
			// the array grew: a new copy
			twin_free(t);
		} else {
			if (t->epoch != g_epoch)
				conv_note(c, t);
			sync_h2g(c, t);
			return t->guest + (uint32_t)off;
		}
	}
	t = twin_new(c, pointee, count ? count : 1, TWIN_HOST, 0, hv);
	if (t == NULL)
		return 0;
	// stays until released, as the guest may keep it, unless it is only lent to a callback
	t->kept = !c->host_temp;
	t->temp = c->host_temp;
	t->readonly = readonly;
	conv_note(c, t);
	sync_h2g(c, t);
	return t->guest;
}

// --- callbacks: host function pointers that call guest functions ---

#if defined(__x86_64__)
struct cb_ret { uint64_t rax, xmm0; };
struct cb_ret emu_hostlib32_callback(uint32_t index, const uint64_t* gp, const uint64_t* fp, const uint64_t* stack)
	__attribute__((visibility("hidden")));
extern const char emu_hostlib32_callback_entry[] __attribute__((visibility("hidden")));

#define CB_STUB_SIZE 32u
#define CB_PER_PAGE (4096u / CB_STUB_SIZE)
#define CB_MAX 4096u

static struct callback g_callbacks[CB_MAX];
static uint8_t* g_cb_pages[CB_MAX / CB_PER_PAGE];
static uint32_t g_ncallbacks;

static uint8_t* cb_stub(uint32_t index)
{
	return g_cb_pages[index / CB_PER_PAGE] + (index % CB_PER_PAGE) * CB_STUB_SIZE;
}

static void* callback_for(struct conv* c, uint32_t guest_fn, uint16_t fn_type)
{
	for (uint32_t i = 0; i < g_ncallbacks; i++)
		if (g_callbacks[i].guest_fn == guest_fn && g_callbacks[i].lib == c->lib && g_callbacks[i].type == fn_type)
			return cb_stub(i);
	const char* why = emu_hostlib32_unsupported(c->lib, fn_type);
	if (why != NULL) {
		conv_fail(c, "a guest callback of a type that cannot be called", why);
		return NULL;
	}
	if (g_ncallbacks == CB_MAX) {
		conv_fail(c, "too many guest callbacks", NULL);
		return NULL;
	}
	const uint32_t index = g_ncallbacks;
	if (index % CB_PER_PAGE == 0) {
		uint8_t* page = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (page == MAP_FAILED) {
			conv_fail(c, "cannot map callback stubs", NULL);
			return NULL;
		}
		const uint64_t entry = (uint64_t)(uintptr_t)emu_hostlib32_callback_entry;
		for (uint32_t i = 0; i < CB_PER_PAGE; i++) {
			uint8_t* p = page + i * CB_STUB_SIZE;
			const uint32_t idx = index + i;
			p[0] = 0x41; p[1] = 0xba; memcpy(&p[2], &idx, 4);      // mov $idx, %r10d
			p[6] = 0x49; p[7] = 0xbb; memcpy(&p[8], &entry, 8);    // movabs $entry, %r11
			p[16] = 0x41; p[17] = 0xff; p[18] = 0xe3;              // jmp *%r11
			memset(&p[19], 0xcc, CB_STUB_SIZE - 19);
		}
		if (mprotect(page, 4096, PROT_READ | PROT_EXEC) != 0) {
			munmap(page, 4096);
			conv_fail(c, "cannot map callback stubs", NULL);
			return NULL;
		}
		g_cb_pages[index / CB_PER_PAGE] = page;
	}
	g_callbacks[index] = (struct callback){ .guest_fn = guest_fn, .lib = c->lib, .type = fn_type };
	__atomic_store_n(&g_ncallbacks, index + 1, __ATOMIC_RELEASE);
	return cb_stub(index);
}

static const struct callback* callback_of(const void* host_fn)
{
	const uint32_t n = __atomic_load_n(&g_ncallbacks, __ATOMIC_ACQUIRE);
	for (uint32_t p = 0; p * CB_PER_PAGE < n; p++) {
		const uintptr_t off = (uintptr_t)host_fn - (uintptr_t)g_cb_pages[p];
		if (off < 4096 && off % CB_STUB_SIZE == 0 && p * CB_PER_PAGE + off / CB_STUB_SIZE < n)
			return &g_callbacks[p * CB_PER_PAGE + off / CB_STUB_SIZE];
	}
	return NULL;
}
#else
static void* callback_for(struct conv* c, uint32_t guest_fn, uint16_t fn_type)
{
	(void)guest_fn; (void)fn_type;
	conv_fail(c, "guest callbacks are not supported on this host", NULL);
	return NULL;
}

static const struct callback* callback_of(const void* host_fn)
{
	(void)host_fn;
	return NULL;
}
#endif

// --- calls ---

static bool has_float(const struct emu_hl_library* lib, uint16_t type)
{
	const struct emu_hl_type* t = ty(lib, type);
	switch (t->kind) {
	case EMU_HL_FLOAT:
		return true;
	case EMU_HL_ARRAY:
		return has_float(lib, t->ref);
	case EMU_HL_STRUCT:
	case EMU_HL_UNION:
		for (uint32_t i = 0; i < t->count; i++)
			if (has_float(lib, lib->fields[t->first + i].type))
				return true;
		return false;
	default:
		return false;
	}
}

// A struct or union passed or returned by value as an integer would be: one of 1, 2, 4 or 8 bytes with the same
// layout on both sides and no floating-point member. The i386 caller passes its bytes on the stack and Darwin i386
// returns them in %eax and %edx; the x86_64 and AAPCS64 hosts pass and return them in one integer register.
static bool aggregate_as_integer(const struct emu_hl_library* lib, uint16_t type)
{
	const struct emu_hl_type* t = ty(lib, type);
	const uint32_t size = t->size[HOST];
	return (t->kind == EMU_HL_STRUCT || t->kind == EMU_HL_UNION) && (t->flags & EMU_HL_F_SAME) &&
		t->size[I386] == size && (size == 1 || size == 2 || size == 4 || size == 8) && !has_float(lib, type);
}

const char* emu_hostlib32_unsupported(const struct emu_hl_library* lib, uint16_t fn_type)
{
	const struct emu_hl_type* f = ty(lib, fn_type);
	if (f->kind != EMU_HL_FUNCTION)
		return "not a function";
	if (f->flags & EMU_HL_F_VARIADIC)
		return "variadic";
	if (f->count > EMU_DLSYM32_MAX_ARGS)
		return "too many arguments";
	for (uint32_t i = 0; i <= f->count; i++) {
		const uint16_t ti = i < f->count ? lib->params[f->first + i] : f->ref;
		const struct emu_hl_type* t = ty(lib, ti);
		switch (t->kind) {
		case EMU_HL_VOID:
			if (i < f->count)
				return "a void argument";
			break;
		case EMU_HL_SINT:
		case EMU_HL_UINT:
		case EMU_HL_POINTER:
			if (t->size[I386] > 8)
				return "a 128-bit integer";
			break;
		case EMU_HL_FLOAT:
			if (t->size[I386] > 8)
				return "a long double";
			break;
		default:
			if (aggregate_as_integer(lib, ti))
				break;
			return i < f->count ? "a struct or union passed by value" : "a struct or union returned by value";
		}
	}
	return NULL;
}

// The annotation of kind `kind` for argument `arg` (1-based)
static const struct emu_hl_ann* ann_find(const struct emu_hl_ann* anns, size_t n, unsigned arg, unsigned kind)
{
	for (size_t i = 0; i < n; i++)
		if (anns[i].arg == arg && anns[i].kind == kind)
			return &anns[i];
	return NULL;
}

static void release_twin(struct conv* c, struct twin* t)
{
	if (t->dead)
		return;
	for (size_t i = 0; i < c->n; i++) {
		if (c->list[i] == t) {
			memmove(&c->list[i], &c->list[i + 1], (c->n - i - 1) * sizeof(c->list[0]));
			c->n--;
			break;
		}
	}
	// what hangs off it goes with it
	for (size_t i = 0; i < g_ntwins;) {
		struct twin* u = g_by_guest[i];
		if (u->anchor == t && u != t) {
			u->anchor = NULL;
			release_twin(c, u);
			i = 0;
		} else {
			i++;
		}
	}
	twin_free(t);
}

static void release_twins_at(struct conv* c, uint32_t guest)
{
	for (struct twin* t; (t = find_containing(guest, false)) != NULL && t->guest == guest;)
		release_twin(c, t);
}

// After a call or callback: the twins it touched back to the guest side; temporary ones freed
static void finish(struct conv* c)
{
	++g_epoch;
	for (size_t i = 0; i < c->n && c->err == 0; i++)
		sync_h2g(c, c->list[i]); // may append to the list: those are new, and up to date
	for (size_t i = 0; i < c->n; i++)
		if (c->list[i]->temp)
			twin_free(c->list[i]);
	free(c->list);
	c->list = NULL;
	c->n = c->cap = 0;
	if (--g_inflight == 0)
		dead_free();
}

// Twins the guest owns that the library keeps: the library may read or write them on any call
static void note_kept(struct conv* c)
{
	for (size_t i = 0; i < g_ntwins; i++) {
		struct twin* t = g_by_guest[i];
		if (t->lib == c->lib && t->owner == TWIN_GUEST && t->kept)
			sync_g2h(c, t);
	}
}

// How many elements of `size` bytes from guest address `addr` are readable, up to `max`: for an array whose length
// only the library knows (it reads no more of it than it needs)
static uint32_t readable_count(uint32_t addr, uint32_t size, uint32_t max)
{
	if (addr == 0 || size == 0)
		return 1;
	const uint64_t end = (uint64_t)addr + (uint64_t)size * max;
	uint64_t ok = addr;
	char probe;
	while (ok < end && ok < EMU_GUEST32_TOP && emu_copy_from_guest(&probe, (const void*)(uintptr_t)ok, 1) == 0)
		ok = (ok | 4095u) + 1;
	if (ok > end)
		ok = end;
	const uint32_t n = (uint32_t)((ok - addr) / size);
	return n ? n : 1;
}

// What the integer argument `argno` (1-based) of f points to, as the host has it now
static uint32_t deref_count(const struct emu_hl_library* lib, const struct emu_hl_type* f, const uint32_t* words,
	const uint32_t* at, uint32_t argno)
{
	if (argno < 1 || argno > f->count)
		return 1;
	const struct emu_hl_type* p = ty(lib, lib->params[f->first + argno - 1]);
	const uint32_t gv = words[at[argno - 1]];
	if (p->kind != EMU_HL_POINTER || gv == 0)
		return 0;
	const struct emu_hl_type* it = ty(lib, p->ref);
	if (it->kind != EMU_HL_SINT && it->kind != EMU_HL_UINT)
		return 1;
	int64_t n;
	struct twin* t = find_containing(gv, false);
	const int64_t off = t != NULL ? twin_map(t, gv - t->guest, I386, HOST) : -1;
	if (off >= 0)
		n = load_int(t->host + off, it->size[HOST], it->kind == EMU_HL_SINT);
	else
		n = load_int((const void*)(uintptr_t)gv, it->size[I386], it->kind == EMU_HL_SINT);
	return n < 0 ? 0 : (n > (1 << 24) ? (1 << 24) : (uint32_t)n);
}

int emu_hostlib32_call(const struct emu_hl_library* lib, uint16_t fn_type, const struct emu_hl_ann* anns,
	size_t nanns, const char* name, const void* fn, struct emu_i386_state* st)
{
	const struct emu_hl_type* f = ty(lib, fn_type);
	st->ret_flags = 0;
	st->fpu_ret_bits = 0;

	// the guest's arguments
	uint32_t words[2 * EMU_DLSYM32_MAX_ARGS];
	uint32_t at[EMU_DLSYM32_MAX_ARGS];
	size_t nwords = 0;
	for (uint32_t i = 0; i < f->count; i++) {
		at[i] = (uint32_t)nwords;
		nwords += ty(lib, lib->params[f->first + i])->size[I386] > 4 ? 2 : 1;
	}
	const uint64_t arg_base = (uint64_t)st->esp + 4u;
	if (nwords && (arg_base + nwords * 4 > EMU_GUEST32_TOP ||
	    emu_copy_from_guest(words, (const void*)(uintptr_t)arg_base, nwords * 4) != 0))
		return -EFAULT;

	uint64_t gp[8] = { 0 }, fp[8] = { 0 }, stack[EMU_DLSYM32_MAX_ARGS];
	size_t ngp = 0, nfp = 0, nstack = 0;
	struct conv c = { .lib = lib, .name = name };

	pthread_once(&g_hook_once, register_hook);
	lock();
	g_inflight++;
	++g_epoch;
	note_kept(&c);
	for (uint32_t i = 0; i < f->count && c.err == 0; i++) {
		const uint16_t ti = lib->params[f->first + i];
		const struct emu_hl_type* t = ty(lib, ti);
		const uint32_t* w = &words[at[i]];
		uint64_t v;
		bool is_fp = false;
		switch (t->kind) {
		case EMU_HL_SINT:
		case EMU_HL_UINT: {
			v = t->size[I386] > 4 ? (w[0] | (uint64_t)w[1] << 32) :
				(uint64_t)load_int(w, t->size[I386], t->kind == EMU_HL_SINT);
			if (t->size[HOST] < 8 && t->kind == EMU_HL_UINT)
				v &= (1ull << (8 * t->size[HOST])) - 1;
			const struct emu_hl_ann* a = ann_find(anns, nanns, i + 1, EMU_HL_A_SIZEOF);
			if (a != NULL && a->value >= 1 && a->value <= f->count) {
				const struct emu_hl_type* pt = ty(lib, lib->params[f->first + a->value - 1]);
				if (pt->kind == EMU_HL_POINTER && v == ty(lib, pt->ref)->size[I386])
					v = ty(lib, pt->ref)->size[HOST];
			}
			break;
		}
		case EMU_HL_FLOAT:
			v = t->size[I386] > 4 ? (w[0] | (uint64_t)w[1] << 32) : w[0];
			is_fp = true;
			break;
		case EMU_HL_STRUCT:
		case EMU_HL_UNION:
			if (!aggregate_as_integer(lib, ti)) {
				v = 0;
				conv_fail(&c, "cannot pass", t->name);
				break;
			}
			v = 0;
			memcpy(&v, w, t->size[HOST]);
			break;
		case EMU_HL_POINTER: {
			uint32_t count = 1;
			const struct emu_hl_ann* a;
			if ((a = ann_find(anns, nanns, i + 1, EMU_HL_A_COUNT_CONST)) != NULL)
				count = a->value;
			else if ((a = ann_find(anns, nanns, i + 1, EMU_HL_A_COUNT_ARG)) != NULL && a->value >= 1 &&
			         a->value <= f->count)
				count = words[at[a->value - 1]];
			else if ((a = ann_find(anns, nanns, i + 1, EMU_HL_A_COUNT_UPTO)) != NULL)
				count = readable_count(w[0], ty(lib, t->ref)->size[I386], a->value);
			const bool keep = ann_find(anns, nanns, i + 1, EMU_HL_A_KEEP) != NULL;
			const bool out_only = ann_find(anns, nanns, i + 1, EMU_HL_A_OUT) != NULL;
			if (ann_find(anns, nanns, i + 1, EMU_HL_A_ASIS) != NULL) {
				v = w[0];
			} else if (out_only && w[0] != 0 && !passes_as_is(lib, t->ref) && ty(lib, t->ref)->kind != EMU_HL_FUNCTION &&
			    find_containing(w[0], false) == NULL) {
				// written only: a blank host copy
				struct twin* tw = twin_new(&c, t->ref, count, TWIN_GUEST, w[0], NULL);
				if (tw != NULL) {
					tw->kept = keep;
					tw->temp = !keep;
					tw->epoch = g_epoch;
					conv_note(&c, tw);
					memcpy(tw->snap, (const void*)(uintptr_t)w[0], tw->gsize);
					v = (uint64_t)(uintptr_t)tw->host;
				} else {
					v = 0;
				}
			} else if (ann_find(anns, nanns, i + 1, EMU_HL_A_IN) != NULL) {
				// read only: converted on the way in and never written back, like a pointer to const (the
				// argument may point to a smaller object than its type, as an XEvent* to one of the events)
				v = (uint64_t)(uintptr_t)g2h_ptr_to(&c, t->ref, true, w[0], count, keep);
			} else {
				v = (uint64_t)(uintptr_t)g2h_ptr(&c, ti, w[0], count, keep);
			}
			if (i == 0 && w[0] != 0) {
				struct twin* t0 = find_containing(w[0], false);
				if (t0 != NULL && t0->kept && t0->owner == TWIN_GUEST)
					c.anchor = t0;
			}
			break;
		}
		default:
			v = 0;
			conv_fail(&c, "cannot pass", t->name);
		}
		if (is_fp)
			*(nfp < EMU_HOST_FP_ARG_REGS ? &fp[nfp++] : &stack[nstack++]) = v;
		else
			*(ngp < EMU_HOST_GP_ARG_REGS ? &gp[ngp++] : &stack[nstack++]) = v;
	}
	if (c.err) {
		finish(&c);
		unlock();
		return c.err;
	}
	unlock();

	const struct emu_aapcs64_ret ret = emu_host_invoke(fn, gp, fp, stack, nstack);

	lock();
	// out arguments that received a pointer to an array: its length
	for (size_t i = 0; i < nanns; i++) {
		if (anns[i].kind != EMU_HL_A_COUNT_DEREF || anns[i].arg == 0 || anns[i].arg > f->count)
			continue;
		struct twin* tw = find_containing(words[at[anns[i].arg - 1]], false);
		if (tw != NULL && tw->guest == words[at[anns[i].arg - 1]])
			tw->inner_count = deref_count(lib, f, words, at, anns[i].value);
	}
	const struct emu_hl_type* rt = ty(lib, f->ref);
	switch (rt->kind) {
	case EMU_HL_VOID:
		st->eax = 0;
		break;
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		if (rt->size[I386] > 4) {
			st->eax = (uint32_t)ret.x0;
			st->edx = (uint32_t)(ret.x0 >> 32);
			st->ret_flags |= EMU_I386_RET_EDX;
		} else {
			st->eax = (uint32_t)load_int(&ret.x0, rt->size[HOST], rt->kind == EMU_HL_SINT);
			if (rt->size[I386] < 4)
				st->eax = (uint32_t)load_int(&st->eax, rt->size[I386], rt->kind == EMU_HL_SINT);
		}
		break;
	case EMU_HL_STRUCT:
	case EMU_HL_UNION: {
		uint64_t bits = 0;
		memcpy(&bits, &ret.x0, rt->size[HOST]);
		st->eax = (uint32_t)bits;
		if (rt->size[HOST] > 4) {
			st->edx = (uint32_t)(bits >> 32);
			st->ret_flags |= EMU_I386_RET_EDX;
		}
		break;
	}
	case EMU_HL_FLOAT: {
		double dv;
		if (rt->size[HOST] == 4) {
			float fv;
			memcpy(&fv, &ret.d0_bits, sizeof(fv));
			dv = fv;
		} else {
			memcpy(&dv, &ret.d0_bits, sizeof(dv));
		}
		memcpy(&st->fpu_ret_bits, &dv, sizeof(dv));
		st->ret_flags |= EMU_I386_RET_X87_F64;
		st->eax = 0;
		break;
	}
	case EMU_HL_POINTER: {
		uint32_t count = 1;
		const struct emu_hl_ann* a = ann_find(anns, nanns, 0, EMU_HL_A_COUNT_CONST);
		if (a != NULL)
			count = a->value;
		else if ((a = ann_find(anns, nanns, 0, EMU_HL_A_COUNT_DEREF)) != NULL)
			count = deref_count(lib, f, words, at, a->value);
		++g_epoch;
		if (ann_find(anns, nanns, 0, EMU_HL_A_ASIS) != NULL) {
			if (ret.x0 >= EMU_GUEST32_TOP)
				conv_fail(&c, "a host pointer above 4 GiB", NULL);
			st->eax = (uint32_t)ret.x0;
		} else {
			st->eax = h2g_ptr(&c, f->ref, (void*)(uintptr_t)ret.x0, count,
				ann_find(anns, nanns, 0, EMU_HL_A_STRING) != NULL);
		}
		break;
	}
	default:
		st->eax = 0;
	}
	// arguments the function frees: their twins go
	for (size_t i = 0; i < nanns; i++) {
		if (anns[i].kind != EMU_HL_A_RELEASE || anns[i].arg == 0 || anns[i].arg > f->count)
			continue;
		release_twins_at(&c, words[at[anns[i].arg - 1]]);
	}
	finish(&c);
	unlock();
	return c.err;
}

#if defined(__x86_64__)
struct cb_ret emu_hostlib32_callback(uint32_t index, const uint64_t* gp, const uint64_t* fp, const uint64_t* stack)
{
	const struct callback cb = g_callbacks[index];
	const struct emu_hl_library* lib = cb.lib;
	const struct emu_hl_type* f = ty(lib, cb.type);
	uint32_t words[2 * EMU_DLSYM32_MAX_ARGS];
	size_t nwords = 0, ngp = 0, nfp = 0, nstack = 0;
	struct conv c = { .lib = lib, .name = "guest callback", .host_temp = true };
	struct cb_ret r = { 0, 0 };

	lock();
	g_inflight++;
	++g_epoch;
	for (uint32_t i = 0; i < f->count && c.err == 0; i++) {
		const struct emu_hl_type* t = ty(lib, lib->params[f->first + i]);
		const bool is_fp = t->kind == EMU_HL_FLOAT;
		const uint64_t v = is_fp ? (nfp < EMU_HOST_FP_ARG_REGS ? fp[nfp++] : stack[nstack++]) :
			(ngp < EMU_HOST_GP_ARG_REGS ? gp[ngp++] : stack[nstack++]);
		if (t->kind == EMU_HL_POINTER) {
			words[nwords++] = h2g_ptr(&c, lib->params[f->first + i], (void*)(uintptr_t)v, 1, false);
		} else if (t->size[I386] > 4) {
			words[nwords++] = (uint32_t)v;
			words[nwords++] = (uint32_t)(v >> 32);
		} else {
			words[nwords++] = (uint32_t)v; // narrowed: the guest reads its own size of it
		}
	}
	if (c.err) {
		dprintf(2, "[mldr/emu32] cannot convert the arguments of a callback into i386 code: aborting\n");
		abort();
	}
	unlock();

	const uint32_t eax = emu_invoke_guest_callback32(cb.guest_fn, words, nwords);

	lock();
	// what the guest changed in what it was passed goes back to the host
	++g_epoch;
	for (size_t i = 0; i < c.n; i++)
		sync_g2h(&c, c.list[i]);
	const struct emu_hl_type* rt = ty(lib, f->ref);
	if (rt->kind == EMU_HL_SINT || rt->kind == EMU_HL_UINT)
		r.rax = (uint64_t)load_int(&eax, rt->size[I386] > 4 ? 4 : rt->size[I386], rt->kind == EMU_HL_SINT);
	else if (rt->kind == EMU_HL_POINTER)
		r.rax = (uint64_t)(uintptr_t)g2h_ptr(&c, f->ref, eax, 1, false);
	else if (rt->kind == EMU_HL_FLOAT)
		dprintf(2, "[mldr/emu32] a guest callback returning a floating-point value: returning 0\n");
	for (size_t i = 0; i < c.n; i++)
		if (c.list[i]->temp)
			twin_free(c.list[i]);
	free(c.list);
	if (--g_inflight == 0)
		dead_free();
	unlock();
	return r;
}
#endif

uint32_t emu_hostlib32_host_object(const struct emu_hl_library* lib, const char* type_name, void* host)
{
	const int found = emu_hl_type_named(lib, type_name);
	if (found < 0 || host == NULL)
		return 0;
	const uint16_t ti = (uint16_t)found;
	struct conv c = { .lib = lib, .name = type_name };
	pthread_once(&g_hook_once, register_hook);
	lock();
	g_inflight++;
	++g_epoch;
	uint32_t addr = 0;
	struct twin* t = find_containing((uintptr_t)host, true);
	if (t != NULL && t->host == host && t->type == ti) {
		conv_note(&c, t);
		addr = t->guest;
	} else {
		t = twin_new(&c, ti, 1, TWIN_HOST, 0, host);
		if (t != NULL) {
			t->kept = true;
			conv_note(&c, t);
			addr = t->guest;
		}
	}
	finish(&c);
	unlock();
	return c.err ? 0 : addr;
}

void* emu_hostlib32_host_callback(const struct emu_hl_library* lib, const char* type_name, uint32_t guest_fn)
{
	int ti = emu_hl_type_named(lib, type_name);
	if (ti >= 0 && lib->types[ti].kind == EMU_HL_POINTER)
		ti = lib->types[ti].ref;
	if (ti < 0 || lib->types[ti].kind != EMU_HL_FUNCTION || guest_fn == 0)
		return NULL;
	void* host = emu_dlsym32_stub_target(guest_fn);
	if (host != NULL)
		return host;
	struct conv c = { .lib = lib, .name = type_name };
	lock();
	host = callback_for(&c, guest_fn, (uint16_t)ti);
	unlock();
	return c.err ? NULL : host;
}

void* emu_hostlib32_host_of(const struct emu_hl_library* lib, uint32_t guest)
{
	(void)lib;
	lock();
	void* host = (void*)(uintptr_t)guest;
	struct twin* t = find_containing(guest, false);
	if (t != NULL) {
		const int64_t off = twin_map(t, guest - t->guest, I386, HOST);
		host = off < 0 ? NULL : t->host + off;
	}
	unlock();
	return host;
}

void emu_hostlib32_fork_lock(void)
{
	lock();
	emu_hostlib32_dbus_fork_lock();
	emu_hostlib32_wayland_fork_lock();
	emu_hostlib32_pulse_fork_lock();
}

void emu_hostlib32_fork_unlock(bool is_child)
{
	emu_hostlib32_pulse_fork_unlock(is_child);
	emu_hostlib32_wayland_fork_unlock(is_child);
	emu_hostlib32_dbus_fork_unlock(is_child);
	t_locked = false;
	if (is_child) {
		pthread_mutex_init(&g_lock, NULL);
		g_inflight = 0; // the calls in progress were other threads'
	} else {
		pthread_mutex_unlock(&g_lock);
	}
}
