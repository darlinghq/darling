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
#include "emu_x11_layout.h"
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <unistd.h>

#define HOST EMU_HL_ABI_X86_64

// The guest's ABI: the column of the descriptions its data is laid out in. mldr runs one guest architecture per process;
// the ppc backend sets it before the guest runs (emu_hostlib32_set_guest). The ppc32 ABI is big-endian.
static int g_gabi = EMU_HL_ABI_I386;
#define GABI g_gabi

static bool abi_be(int abi)
{
	return abi == EMU_HL_ABI_PPC32;
}

// The flag of types whose bytes are the same in the guest's ABI and the host's
static uint8_t same_flag(void)
{
	return g_gabi == EMU_HL_ABI_PPC32 ? EMU_HL_F_SAME_PPC32 : EMU_HL_F_SAME;
}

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
	bool in_kept_list;         // on g_kept_guest (kept, and owned by the guest)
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
	// Host data that is the library's own (a "hostowned" type of the .hostlib file and what hangs off it): the guest only
	// reads its copy, so nothing goes from the guest to the host, and the copy is brought up to date only where the host
	// bytes changed since its last full update.
	bool hostowned;
	uint8_t* hsnap;            // the host bytes as of the last full update (NULL: none yet)
	uint64_t hgen;             // g_hostowned_gen as of then
	struct twin** kids;        // the twins its pointers led to then
	uint32_t nkids, capkids;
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
// Parallel to the two tables: how far the twins up to and including each entry reach (the largest end address of the
// entries at or before it), so that a search for the twin around an address can stop as soon as nothing earlier reaches it
static uintptr_t* g_reach_guest;
static uintptr_t* g_reach_host;
// The kept twins owned by the guest, in the order they were kept: the library may read or write them on any call, so
// every call brings them up to date, without a look at the other twins. It has room for every twin (see table_grow).
static struct twin** g_kept_guest;
static size_t g_nkept_guest;
static size_t g_ntwins, g_captwins;
static uint64_t g_epoch;
static uint64_t g_hostowned_gen; // a hostowned twin went: the lists of the twins hostowned ones lead to are stale

// What one call (or callback) converted: its temporary twins, and the twins to bring back up to date after it
struct conv {
	const struct emu_hl_library* lib;
	const char* name;
	struct twin** list;
	size_t n, cap;
	struct open_array* open_arrays; // freed after the call
	int err;
	bool keep;                 // twins made now are kept (they hang off a kept one)
	bool host_temp;            // host data the guest gets a copy of is only lent for this callback
	struct twin* anchor;       // the kept twin of the call's first argument, if it has one
	struct twin* ro_parent;    // the hostowned twin being brought up to date in full: the twins it leads to
};

// The host's copy of an array argument whose length only the library knows (open_array_arg)
struct open_array {
	struct open_array* next;
	uint64_t elems[]; // aligned for any element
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

static const struct emu_hl_selector* sel_self(const struct emu_hl_library* lib, uint16_t ti);

// A pointer to this type needs no conversion: the same bytes on both sides, or a handle the guest does not look into.
// A struct or union with a selector can point to a larger subtype whose layout differs, so it is never passed as is.
static bool passes_as_is(const struct emu_hl_library* lib, uint16_t i)
{
	const struct emu_hl_type* t = ty(lib, i);
	if ((t->kind == EMU_HL_STRUCT || t->kind == EMU_HL_UNION) && sel_self(lib, i) != NULL)
		return false;
	return (t->flags & same_flag()) || t->kind == EMU_HL_VOID || t->kind == EMU_HL_OPAQUE;
}

struct rodata_query {
	uintptr_t addr;
	bool found;
};

static int rodata_phdr_cb(struct dl_phdr_info* info, size_t size, void* data)
{
	(void)size;
	struct rodata_query* q = (struct rodata_query*)data;
	for (ElfW(Half) i = 0; i < info->dlpi_phnum; i++) {
		const ElfW(Phdr)* ph = &info->dlpi_phdr[i];
		if (ph->p_type != PT_LOAD || (ph->p_flags & PF_W) != 0)
			continue;
		const uintptr_t start = info->dlpi_addr + ph->p_vaddr;
		if (q->addr >= start && q->addr < start + ph->p_memsz) {
			q->found = true;
			return 1;
		}
	}
	return 0;
}

static bool in_host_rodata(const void* hv)
{
	struct rodata_query q = { (uintptr_t)hv, false };
	dl_iterate_phdr(rodata_phdr_cb, &q);
	return q.found;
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

static void reverse_bytes(uint8_t* to, const uint8_t* from, uint32_t size)
{
	for (uint32_t i = 0; i < size; i++)
		to[i] = from[size - 1 - i];
}

// An integer in the byte order of `abi`
static int64_t load_int_abi(int abi, const void* p, uint32_t size, bool is_signed)
{
	if (!abi_be(abi) || size <= 1 || size > 8)
		return load_int(p, size, is_signed);
	uint8_t le[8];
	reverse_bytes(le, p, size);
	return load_int(le, size, is_signed);
}

static void store_int_abi(int abi, void* p, uint32_t size, int64_t v)
{
	if (!abi_be(abi) || size <= 1 || size > 8) {
		store_int(p, size, v);
		return;
	}
	uint8_t le[8];
	store_int(le, size, v);
	reverse_bytes(p, le, size);
}

// A floating-point value of `size` bytes between the host's byte order and that of `abi` (in either direction)
static void copy_float_abi(int abi, void* to, const void* from, uint32_t size)
{
	if (abi_be(abi))
		reverse_bytes(to, from, size);
	else
		memcpy(to, from, size);
}

// A guest pointer value, in the guest's byte order
static uint32_t gload_ptr(const void* p)
{
	return (uint32_t)load_int_abi(GABI, p, 4, false);
}

static void gstore_ptr(void* p, uint32_t v)
{
	store_int_abi(GABI, p, 4, v);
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
	uintptr_t* ra = realloc(g_reach_guest, ncap * sizeof(*ra));
	if (ra == NULL)
		return false;
	g_reach_guest = ra;
	uintptr_t* rb = realloc(g_reach_host, ncap * sizeof(*rb));
	if (rb == NULL)
		return false;
	g_reach_host = rb;
	struct twin** k = realloc(g_kept_guest, ncap * sizeof(*k));
	if (k == NULL)
		return false;
	g_kept_guest = k;
	g_captwins = ncap;
	return true;
}

// The address after the last byte of an entry (an empty twin counts as one byte, the one it is found at)
static uintptr_t twin_end(const struct twin* t, bool by_host)
{
	const size_t size = by_host ? t->hsize : t->gsize;
	return (by_host ? (uintptr_t)t->host : t->guest) + (size ? size : 1);
}

// Brings the reach values from entry `from` on up to date after an entry was put in at `from` or taken out there: they
// change only until one comes out as it was, as the values after it depend on nothing else
static void reach_update(struct twin** arr, uintptr_t* reach, size_t from, bool by_host, bool inserted)
{
	uintptr_t prev = from ? reach[from - 1] : 0;
	for (size_t j = from; j < g_ntwins; j++) {
		const uintptr_t end = twin_end(arr[j], by_host);
		const uintptr_t v = end > prev ? end : prev;
		if (!(inserted && j == from) && reach[j] == v)
			break;
		reach[j] = v;
		prev = v;
	}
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
	memmove(&g_reach_guest[i + 1], &g_reach_guest[i], (g_ntwins - i) * sizeof(*g_reach_guest));
	g_by_guest[i] = t;
	size_t k = lower_bound(g_by_host, (uintptr_t)t->host, true);
	memmove(&g_by_host[k + 1], &g_by_host[k], (g_ntwins - k) * sizeof(*g_by_host));
	memmove(&g_reach_host[k + 1], &g_reach_host[k], (g_ntwins - k) * sizeof(*g_reach_host));
	g_by_host[k] = t;
	g_ntwins++;
	reach_update(g_by_guest, g_reach_guest, i, false, true);
	reach_update(g_by_host, g_reach_host, k, true, true);
}

static void table_remove(struct twin* t)
{
	size_t at[2] = { g_ntwins, g_ntwins };
	for (int pass = 0; pass < 2; pass++) {
		struct twin** arr = pass ? g_by_host : g_by_guest;
		uintptr_t* reach = pass ? g_reach_host : g_reach_guest;
		for (size_t i = lower_bound(arr, pass ? (uintptr_t)t->host : t->guest, pass); i < g_ntwins; i++) {
			if (arr[i] == t) {
				memmove(&arr[i], &arr[i + 1], (g_ntwins - i - 1) * sizeof(*arr));
				memmove(&reach[i], &reach[i + 1], (g_ntwins - i - 1) * sizeof(*reach));
				at[pass] = i;
				break;
			}
		}
	}
	g_ntwins--;
	if (at[0] < g_ntwins + 1)
		reach_update(g_by_guest, g_reach_guest, at[0], false, false);
	if (at[1] < g_ntwins + 1)
		reach_update(g_by_host, g_reach_host, at[1], true, false);
}

// The library keeps the twin. One owned by the guest goes on the list note_kept goes through.
static void twin_keep(struct twin* t, bool keep)
{
	t->kept = keep;
	if (keep && t->owner == TWIN_GUEST && !t->in_kept_list) {
		g_kept_guest[g_nkept_guest++] = t; // room: there is one slot for each twin
		t->in_kept_list = true;
	}
}

static void kept_list_remove(struct twin* t)
{
	for (size_t i = g_nkept_guest; i-- > 0;) {
		if (g_kept_guest[i] == t) {
			memmove(&g_kept_guest[i], &g_kept_guest[i + 1], (g_nkept_guest - i - 1) * sizeof(*g_kept_guest));
			g_nkept_guest--;
			break;
		}
	}
	t->in_kept_list = false;
}

// The twin whose guest (or host) bytes contain addr; the innermost-starting one if several do
static struct twin* find_containing(uintptr_t addr, bool by_host)
{
	struct twin** arr = by_host ? g_by_host : g_by_guest;
	const uintptr_t* reach = by_host ? g_reach_host : g_reach_guest;
	size_t i = lower_bound(arr, addr + 1, by_host);
	while (i-- > 0) {
		if (reach[i] <= addr) // no entry up to here reaches it
			break;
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
	if (t->in_kept_list)
		kept_list_remove(t);
	if (t->hostowned)
		g_hostowned_gen++;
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
		free(t->hsnap);
		free(t->kids);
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
			if (strcmp(emu_hl_name(lib, lib->fields[t->first + f].name), g_sel_rows[r]->field) == 0)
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
	if (ctx->abi != GABI)
		return (void*)(uintptr_t)value;
	struct twin* t = find_containing((uintptr_t)value, false);
	if (t == NULL)
		return (void*)(uintptr_t)value;
	const int64_t off = twin_map(t, value - t->guest, GABI, HOST);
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
static uint32_t h2g_ptr(struct conv* c, uint16_t ptr_type, void* hv, uint32_t count, bool is_string, bool counted);

// Where bit `i` (0: the least significant) of a bitfield at bit offset `off` and `width` bits wide is in the ABI: in a
// little-endian one, bit n of a struct is bit n % 8 of its byte n / 8, and the offset is that of the least significant
// bit; in a big-endian one (ppc32), bits are counted from the most significant bit of byte 0, and the offset is that of
// the field's most significant bit.
static void bit_at(int abi, uint32_t off, uint32_t width, uint32_t i, uint32_t* byte, uint8_t* mask)
{
	if (abi_be(abi)) {
		const uint32_t n = off + width - 1 - i;
		*byte = n / 8;
		*mask = (uint8_t)(0x80u >> (n % 8));
	} else {
		*byte = (off + i) / 8;
		*mask = (uint8_t)(1u << ((off + i) % 8));
	}
}

// A bitfield's bits, from `from` at bit `from_bit` in `from_abi` to `to` at bit `to_bit` in `to_abi`
static void copy_bits(const uint8_t* from, int from_abi, uint32_t from_bit, uint8_t* to, int to_abi, uint32_t to_bit,
	uint32_t width)
{
	for (uint32_t i = 0; i < width; i++) {
		uint32_t fb, tb;
		uint8_t fm, tm;
		bit_at(from_abi, from_bit, width, i, &fb, &fm);
		bit_at(to_abi, to_bit, width, i, &tb, &tm);
		if (from[fb] & fm)
			to[tb] |= tm;
		else
			to[tb] &= (uint8_t)~tm;
	}
}
static void* g2h_ptr_to(struct conv* c, uint16_t pointee, bool readonly, uint32_t gv, uint32_t count, bool keep);
static uint32_t h2g_ptr_to(struct conv* c, uint16_t pointee, bool readonly, void* hv, uint32_t count, bool is_string,
	bool counted);

static bool field_is_counted(const struct emu_hl_field* f)
{
	return f->ann == EMU_HL_FA_COUNT_FIELD || f->ann == EMU_HL_FA_COUNT_CONST || f->ann == EMU_HL_FA_COUNT_PRODUCT;
}

static uint32_t field_count(const struct emu_hl_library* lib, const struct emu_hl_type* st, const struct emu_hl_field* f,
	const uint8_t* base, int abi)
{
	if (f->ann == EMU_HL_FA_COUNT_CONST)
		return f->count;
	if (f->ann == EMU_HL_FA_COUNT_PRODUCT) {
		uint64_t product = 1;
		for (int part = 0; part < 2; part++) {
			const uint32_t index = part ? f->count >> 16 : f->count & 0xFFFF;
			if (index >= st->count)
				return 1;
			const struct emu_hl_field* nf = &lib->fields[st->first + index];
			const struct emu_hl_type* nt = ty(lib, nf->type);
			if (nt->kind != EMU_HL_SINT && nt->kind != EMU_HL_UINT)
				return 1;
			const int64_t n = load_int_abi(abi, base + nf->offset_bits[abi] / 8, nt->size[abi], nt->kind == EMU_HL_SINT);
			product *= n < 0 ? 0 : (uint64_t)n;
			if (product > (1 << 24))
				return 1 << 24;
		}
		return (uint32_t)product;
	}
	if (f->ann != EMU_HL_FA_COUNT_FIELD || f->count >= st->count)
		return 1;
	const struct emu_hl_field* nf = &lib->fields[st->first + f->count];
	const struct emu_hl_type* nt = ty(lib, nf->type);
	if (nt->kind != EMU_HL_SINT && nt->kind != EMU_HL_UINT)
		return 1;
	const int64_t n = load_int_abi(abi, base + nf->offset_bits[abi] / 8, nt->size[abi], nt->kind == EMU_HL_SINT);
	return n < 0 ? 0 : (n > (1 << 24) ? (1 << 24) : (uint32_t)n);
}

// The member of a union whose bytes a big-endian guest's copy is converted as, when no selector tells the members
// apart: the first, as C initializes a union (copying the bytes as they are, as for a little-endian guest, would swap
// every multi-byte member). -1 if it has no layout.
static int union_default_member(const struct emu_hl_library* lib, const struct emu_hl_type* u)
{
	const uint16_t m = lib->fields[u->first].type;
	return lib->types[m].size[GABI] != 0 ? m : -1;
}

// The guest value at g (and the snapshot of it, when there is one: values the guest did not change are left alone)
// into the host value at h
static void g2h_value(struct conv* c, uint16_t ti, const uint8_t* g, uint8_t* h, const uint8_t* snap, uint32_t count,
	bool is_string)
{
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* t = ty(lib, ti);
	const uint32_t gs = t->size[GABI], hs = t->size[HOST];
	if (snap != NULL && memcmp(g, snap, gs) == 0)
		return;
	if (t->flags & same_flag()) {
		memcpy(h, g, gs);
		return;
	}
	switch (t->kind) {
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		store_int(h, hs, load_int_abi(GABI, g, gs, t->kind == EMU_HL_SINT));
		break;
	case EMU_HL_FLOAT:
		if (abi_be(GABI) && gs != hs)
			conv_fail(c, "cannot convert", emu_hl_name(c->lib, t->name)); // ppc's long double is a pair of doubles
		else
			copy_float_abi(GABI, h, g, gs < hs ? gs : hs);
		break;
	case EMU_HL_POINTER: {
		const uint32_t gv = gload_ptr(g);
		void* hv = g2h_ptr(c, ti, gv, count, c->keep);
		(void)is_string;
		memcpy(h, &hv, sizeof(hv));
		break;
	}
	case EMU_HL_ARRAY: {
		const struct emu_hl_type* e = ty(lib, t->ref);
		for (uint32_t i = 0; i < t->count; i++)
			g2h_value(c, t->ref, g + i * e->size[GABI], h + i * e->size[HOST],
				snap ? snap + i * e->size[GABI] : NULL, 1, false);
		break;
	}
	case EMU_HL_STRUCT:
		for (uint32_t i = 0; i < t->count; i++) {
			const struct emu_hl_field* f = &lib->fields[t->first + i];
			if (f->bits != 0) {
				copy_bits(g, GABI, f->offset_bits[GABI], h, HOST, f->offset_bits[HOST], f->bits);
				continue;
			}
			const uint32_t go = f->offset_bits[GABI] / 8;
			const struct emu_hl_selector* s = sel_field(lib, t->first + i);
			if (s != NULL) {
				const struct emu_hl_type* ft = ty(lib, f->type);
				if (snap != NULL && memcmp(g + go, snap + go, ft->size[GABI]) == 0)
					continue;
				uint8_t* hf = h + f->offset_bits[HOST] / 8;
				if (ft->kind == EMU_HL_UNION) {
					const int ct = sel_choose(lib, s, ti, f->type, g, GABI);
					if (ct >= 0 && ty(lib, ct)->size[GABI] <= ft->size[GABI] &&
					    ty(lib, ct)->size[HOST] <= ft->size[HOST]) {
						memset(hf, 0, ft->size[HOST]);
						g2h_value(c, (uint16_t)ct, g + go, hf, NULL, 1, false);
						continue;
					}
				} else if (ft->kind == EMU_HL_POINTER) {
					const int ct = sel_choose(lib, s, ti, -1, g, GABI);
					if (ct >= 0) {
						const uint32_t gv = gload_ptr(g + go);
						void* hv = g2h_ptr_to(c, (uint16_t)ct, false, gv, field_count(lib, t, f, g, GABI), c->keep);
						memcpy(hf, &hv, sizeof(hv));
						continue;
					}
				}
			}
			g2h_value(c, f->type, g + go, h + f->offset_bits[HOST] / 8, snap ? snap + go : NULL,
				field_count(lib, t, f, g, GABI), f->ann == EMU_HL_FA_STRING);
		}
		break;
	case EMU_HL_UNION: {
		const struct emu_hl_selector* s = sel_self(lib, ti);
		int ct = s != NULL ? sel_choose(lib, s, ti, ti, g, GABI) : -1;
		memset(h, 0, hs);
		if (ct < 0 && abi_be(GABI) && t->count != 0)
			ct = union_default_member(lib, t);
		if (ct >= 0 && ty(lib, ct)->size[GABI] <= gs && ty(lib, ct)->size[HOST] <= hs) {
			g2h_value(c, (uint16_t)ct, g, h, NULL, 1, false);
			break;
		}
		// the members are not told apart: the bytes are copied, and a pointer member keeps its value (host
		// pointers the guest can hold are below 4 GiB)
		memcpy(h, g, gs < hs ? gs : hs);
		break;
	}
	default:
		conv_fail(c, "cannot convert", emu_hl_name(c->lib, t->name));
	}
}

static void h2g_value(struct conv* c, uint16_t ti, const uint8_t* h, uint8_t* g, uint32_t count, bool is_string,
	bool counted)
{
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* t = ty(lib, ti);
	const uint32_t gs = t->size[GABI], hs = t->size[HOST];
	if (t->flags & same_flag()) {
		memcpy(g, h, gs);
		return;
	}
	switch (t->kind) {
	case EMU_HL_SINT:
	case EMU_HL_UINT:
		store_int_abi(GABI, g, gs, load_int(h, hs, t->kind == EMU_HL_SINT));
		break;
	case EMU_HL_FLOAT:
		if (abi_be(GABI) && gs != hs)
			conv_fail(c, "cannot convert", emu_hl_name(c->lib, t->name));
		else
			copy_float_abi(GABI, g, h, gs < hs ? gs : hs);
		break;
	case EMU_HL_POINTER: {
		void* hv;
		memcpy(&hv, h, sizeof(hv));
		uint32_t gv;
		const struct emu_hl_type* pt = ty(lib, t->ref);
		if ((uintptr_t)hv >= EMU_GUEST32_TOP && passes_as_is(lib, t->ref) && pt->kind != EMU_HL_OPAQUE && !is_string &&
		    !(pt->flags & EMU_HL_F_CHAR) && !c->host_temp &&
		    (emu_lowheap32_enabled() || pt->kind == EMU_HL_VOID || in_host_rodata(hv))) {
			// a field pointing into a library's own data above 4 GiB (a constant table): the guest sees NULL, and
			// the host keeps its pointer as long as the guest does not change the field
			gv = 0;
		} else {
			gv = h2g_ptr(c, ti, hv, count, is_string, counted);
		}
		gstore_ptr(g, gv);
		break;
	}
	case EMU_HL_ARRAY: {
		const struct emu_hl_type* e = ty(lib, t->ref);
		for (uint32_t i = 0; i < t->count; i++)
			h2g_value(c, t->ref, h + i * e->size[HOST], g + i * e->size[GABI], 1, false, false);
		break;
	}
	case EMU_HL_STRUCT:
		for (uint32_t i = 0; i < t->count; i++) {
			const struct emu_hl_field* f = &lib->fields[t->first + i];
			if (f->bits != 0) {
				copy_bits(h, HOST, f->offset_bits[HOST], g, GABI, f->offset_bits[GABI], f->bits);
				continue;
			}
			const struct emu_hl_selector* s = sel_field(lib, t->first + i);
			if (s != NULL) {
				const struct emu_hl_type* ft = ty(lib, f->type);
				const uint8_t* hf = h + f->offset_bits[HOST] / 8;
				uint8_t* gf = g + f->offset_bits[GABI] / 8;
				if (ft->kind == EMU_HL_UNION) {
					const int ct = sel_choose(lib, s, ti, f->type, h, HOST);
					if (ct >= 0 && ty(lib, ct)->size[GABI] <= ft->size[GABI] &&
					    ty(lib, ct)->size[HOST] <= ft->size[HOST]) {
						memset(gf, 0, ft->size[GABI]);
						h2g_value(c, (uint16_t)ct, hf, gf, 1, false, false);
						continue;
					}
				} else if (ft->kind == EMU_HL_POINTER) {
					const int ct = sel_choose(lib, s, ti, -1, h, HOST);
					if (ct >= 0) {
						void* hv;
						memcpy(&hv, hf, sizeof(hv));
						const uint32_t gv = h2g_ptr_to(c, (uint16_t)ct, false, hv, field_count(lib, t, f, h, HOST),
							false, field_is_counted(f));
						gstore_ptr(gf, gv);
						continue;
					}
				}
			}
			h2g_value(c, f->type, h + f->offset_bits[HOST] / 8, g + f->offset_bits[GABI] / 8,
				field_count(lib, t, f, h, HOST), f->ann == EMU_HL_FA_STRING, field_is_counted(f));
		}
		break;
	case EMU_HL_UNION: {
		const struct emu_hl_selector* s = sel_self(lib, ti);
		int ct = s != NULL ? sel_choose(lib, s, ti, ti, h, HOST) : -1;
		if (ct < 0 && abi_be(GABI) && t->count != 0)
			ct = union_default_member(lib, t);
		if (ct >= 0 && ty(lib, ct)->size[GABI] <= gs && ty(lib, ct)->size[HOST] <= hs) {
			memset(g, 0, gs);
			h2g_value(c, (uint16_t)ct, h, g, 1, false, false);
			break;
		}
		memcpy(g, h, gs < hs ? gs : hs);
		break;
	}
	default:
		conv_fail(c, "cannot convert", emu_hl_name(c->lib, t->name));
	}
}

// --- twins ---

static struct twin* twin_new(struct conv* c, uint16_t elem, uint32_t count, enum twin_owner owner, uint32_t guest,
	void* host)
{
	const struct emu_hl_type* e = ty(c->lib, elem);
	if (e->kind == EMU_HL_FOREIGN || e->kind == EMU_HL_FUNCTION || (e->size[GABI] == 0 && count != 0)) {
		conv_fail(c, "no layout for", emu_hl_name(c->lib, e->name));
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
	t->hostowned = owner == TWIN_HOST && ((e->flags & EMU_HL_F_HOSTOWNED) || c->ro_parent != NULL);
	t->type = elem;
	t->count = count;
	t->owner = owner;
	t->gsize = e->size[GABI] * count;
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
		conv_fail(c, "out of memory for a twin of", emu_hl_name(c->lib, e->name));
		return NULL;
	}
	table_insert(t);
	return t;
}

// A hostowned twin is never converted from the guest side to the host side, except the fields the guest may set
// (guestwrites in the .hostlib file), and those of the hostowned twins it leads to
static void carry_guest_fields(struct conv* c, struct twin* t)
{
	if (t->dead || t->raw)
		return;
	const struct emu_hl_type* e = ty(t->lib, t->type);
	if (e->kind == EMU_HL_STRUCT && (e->flags & EMU_HL_F_GUEST_WRITES)) {
		const bool keep = c->keep;
		struct twin* const anchor = c->anchor;
		const struct emu_hl_library* const lib = c->lib;
		c->lib = t->lib;
		c->keep = t->kept;
		if (t->kept)
			c->anchor = t->anchor ? t->anchor : t;
		for (uint32_t n = 0; n < t->count && c->err == 0; n++) {
			for (uint32_t i = 0; i < e->count; i++) {
				const struct emu_hl_field* f = &t->lib->fields[e->first + i];
				if (f->ann != EMU_HL_FA_GUEST_WRITES)
					continue;
				const uint32_t go = n * e->size[GABI] + f->offset_bits[GABI] / 8;
				const uint32_t ho = n * e->size[HOST] + f->offset_bits[HOST] / 8;
				g2h_value(c, f->type, (const uint8_t*)(uintptr_t)t->guest + go, t->host + ho, t->snap + go, 1, false);
			}
		}
		c->keep = keep;
		c->anchor = anchor;
		c->lib = lib;
	}
	for (uint32_t i = 0; i < t->nkids && c->err == 0; i++) {
		struct twin* k = t->kids[i];
		if (k->epoch != g_epoch && !k->dead) {
			k->epoch = g_epoch;
			carry_guest_fields(c, k);
		}
	}
}

// The whole of a twin from the guest side to the host side (only what changed since the last update), then on through
// the pointers in it
static void sync_g2h(struct conv* c, struct twin* t)
{
	if (t->epoch == g_epoch || t->dead)
		return;
	t->epoch = g_epoch;
	conv_note(c, t);
	if (t->owner == TWIN_HOST && (t->readonly || t->hostowned)) { // the guest's changes to it are not carried over
		if (t->hostowned && !t->readonly)
			carry_guest_fields(c, t);
		return;
	}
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
		g2h_value(c, t->type, (const uint8_t*)(uintptr_t)t->guest + i * e->size[GABI], t->host + i * e->size[HOST],
			t->snap + i * e->size[GABI], 1, false);
	c->keep = keep;
	c->anchor = anchor;
	c->lib = lib;
}

static void sync_h2g_all(struct conv* c, struct twin* t);

// Copies host memory that may end, or be unmapped by another thread, anywhere: as many bytes of it as can be read, up
// to len. Returns how many.
static size_t host_read(void* to, const void* from, size_t len)
{
	size_t done = 0;
	while (done < len) {
		const uintptr_t at = (uintptr_t)from + done;
		size_t n = 4096u - (at & 4095u);
		if (n > len - done)
			n = len - done;
		struct iovec local = { (uint8_t*)to + done, n }, remote = { (void*)at, n };
		if (process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != (ssize_t)n)
			break;
		done += n;
	}
	return done;
}

// A twin p leads to: brought up to date with it
static void kid_add(struct conv* c, struct twin* p, struct twin* k)
{
	if (k == p || k->temp)
		return;
	for (uint32_t i = 0; i < p->nkids; i++)
		if (p->kids[i] == k)
			return;
	if (p->nkids == p->capkids) {
		const uint32_t ncap = p->capkids ? 2 * p->capkids : 4;
		struct twin** nk = realloc(p->kids, ncap * sizeof(*nk));
		if (nk == NULL) {
			conv_fail(c, "out of memory", NULL);
			return;
		}
		p->kids = nk;
		p->capkids = ncap;
	}
	p->kids[p->nkids++] = k;
}

// A hostowned twin: in full when its host bytes changed, or a twin it led to went; else only the twins it leads to
static void sync_hostowned(struct conv* c, struct twin* t)
{
	if (t->hsnap != NULL && t->hgen == g_hostowned_gen && memcmp(t->hsnap, t->host, t->hsize) == 0) {
		for (uint32_t i = 0; i < t->nkids && c->err == 0; i++)
			sync_h2g(c, t->kids[i]);
		return;
	}
	const uint64_t gen = g_hostowned_gen;
	struct twin* const parent = c->ro_parent;
	c->ro_parent = t;
	t->nkids = 0;
	sync_h2g_all(c, t);
	c->ro_parent = parent;
	if (c->err == 0 && t->hsnap == NULL)
		t->hsnap = malloc(t->hsize ? t->hsize : 1);
	if (c->err == 0 && t->hsnap != NULL && gen == g_hostowned_gen) {
		memcpy(t->hsnap, t->host, t->hsize);
		t->hgen = gen;
	} else {
		free(t->hsnap); // in full again next time
		t->hsnap = NULL;
	}
}

static void sync_h2g(struct conv* c, struct twin* t)
{
	if (t->epoch == g_epoch || t->dead)
		return;
	t->epoch = g_epoch;
	if (t->hostowned && !t->raw)
		sync_hostowned(c, t);
	else
		sync_h2g_all(c, t);
}

static void sync_h2g_all(struct conv* c, struct twin* t)
{
	if (t->owner == TWIN_GUEST && t->readonly)
		return;
	if (t->raw) {
		// only the start of it is known to be the buffer that was lent (lend_raw): what follows is another thread's
		// to unmap at any time, so the copy stops where the memory does
		const size_t n = host_read(t->snap, t->host, t->gsize);
		memcpy((void*)(uintptr_t)t->guest, t->snap, n);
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
		h2g_value(c, t->type, t->host + i * e->size[HOST], out + i * e->size[GABI], inner, false, false);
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
	if (!t->raw && !t->hostowned) { // the guest does not write into what hangs off a hostowned twin either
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

// Whether the `len` bytes at guest address `addr` can be read
static bool guest_readable(uint32_t addr, uint32_t len)
{
	const uint64_t end = (uint64_t)addr + (len ? len : 1);
	if (end > EMU_GUEST32_TOP)
		return false;
	char probe;
	for (uint64_t at = addr; at < end; at = (at | 4095u) + 1) {
		if (emu_copy_from_guest(&probe, (const void*)(uintptr_t)at, 1) != 0)
			return false;
	}
	return emu_copy_from_guest(&probe, (const void*)(uintptr_t)(end - 1), 1) == 0;
}

static void* g2h_ptr(struct conv* c, uint16_t ptr_type, uint32_t gv, uint32_t count, bool keep)
{
	return g2h_ptr_to(c, ty(c->lib, ptr_type)->ref, (ty(c->lib, ptr_type)->flags & EMU_HL_F_CONST) != 0, gv, count,
		keep);
}

// The shadow kind a described pointee type stands for, EMU_SHADOW_NONE for any other type
static enum emu_shadow_kind shadow_kind_of(const struct emu_hl_library* lib, uint16_t pointee)
{
	const char* n = emu_hl_name(lib, ty(lib, pointee)->name);
	if (n == NULL)
		return EMU_SHADOW_NONE;
	if (strcmp(n, "struct _XDisplay") == 0)
		return EMU_SHADOW_X11_DISPLAY;
	if (strcmp(n, "Screen") == 0)
		return EMU_SHADOW_X11_SCREEN;
	if (strcmp(n, "Visual") == 0)
		return EMU_SHADOW_X11_VISUAL;
	return EMU_SHADOW_NONE;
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
			const int64_t off = twin_map(t, gv - t->guest, GABI, HOST);
			if (off >= 0)
				return t->host + off;
		}
		return (void*)(uintptr_t)gv;
	}
	// a guest shadow of a host object (the Display, Screen and Visual of the XOpenDisplay thunk) is that object
	const enum emu_shadow_kind shadow = shadow_kind_of(lib, pointee);
	void* object;
	if (shadow != EMU_SHADOW_NONE && emu_arena32_shadow_get(gv, shadow, &object, NULL))
		return object;
	if (pt->kind == EMU_HL_OPAQUE) {
		const struct twin* t = find_containing(gv, false);
		if (t != NULL && t->handle && t->guest == gv)
			return t->host;
	}
	if (passes_as_is(lib, pointee)) {
		struct twin* t = find_containing(gv, false);
		if (t != NULL && t->owner == TWIN_HOST) {
			const int64_t off = twin_map(t, gv - t->guest, GABI, HOST);
			if (off >= 0) {
				if (!readonly)
					t->readonly = false;
				walk_twin_g2h(c, t);
				return t->host + off;
			}
		}
		return (void*)(uintptr_t)gv;
	}
	// Nothing to read at the address: a field the caller left unset because the function does not use it, as the
	// display of an event given to XSendEvent. The value is passed on as it is (guest addresses are host addresses),
	// so it faults only if the library does read it, as it would natively.
	if (find_containing(gv, false) == NULL && !guest_readable(gv, pt->size[GABI]))
		return (void*)(uintptr_t)gv;
	const struct emu_hl_selector* sel = pt->kind == EMU_HL_STRUCT ? sel_self(lib, pointee) : NULL;
	if (sel != NULL) {
		const int ct = sel_choose(lib, sel, pointee, -1, (const uint8_t*)(uintptr_t)gv, GABI);
		if (ct >= 0) {
			pointee = (uint16_t)ct;
			pt = ty(lib, pointee);
		}
	}
	struct twin* t = find_containing(gv, false);
	if (t != NULL) {
		if (!readonly)
			t->readonly = false;
		const int64_t off = twin_map(t, gv - t->guest, GABI, HOST);
		if (off < 0) {
			conv_fail(c, "a pointer into the middle of a converted value", emu_hl_name(c->lib, pt->name));
			return NULL;
		}
		walk_twin_g2h(c, t);
		return t->host + off;
	}
	t = twin_new(c, pointee, count ? count : 1, TWIN_GUEST, gv, NULL);
	if (t == NULL)
		return NULL;
	twin_keep(t, keep);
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
		g2h_value(c, pointee, (const uint8_t*)(uintptr_t)gv + i * pt->size[GABI], t->host + i * pt->size[HOST], NULL,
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
static struct twin* find_handle_host(const void* hv)
{
	const uintptr_t addr = (uintptr_t)hv;
	for (size_t i = lower_bound(g_by_host, addr, true);
	     i < g_ntwins && (uintptr_t)g_by_host[i]->host == addr; i++) {
		if (g_by_host[i]->handle)
			return g_by_host[i];
	}
	return NULL;
}

static uint32_t handle_of(struct conv* c, uint16_t pointee, void* hv)
{
	struct twin* t = find_handle_host(hv);
	if (t != NULL)
		return t->guest;
	t = twin_new(c, pointee, 0, TWIN_HOST, 0, hv);
	if (t == NULL)
		return 0;
	t->handle = true;
	twin_keep(t, true);
	t->anchor = NULL; // not released with what it came with
	return t->guest;
}

static uint32_t lend_raw(struct conv* c, void* hv, bool readonly)
{
	struct twin* t = find_containing((uintptr_t)hv, true);
	if (t != NULL && t->raw) {
		if (!readonly)
			t->readonly = false;
		return t->guest + (uint32_t)((uintptr_t)hv - (uintptr_t)t->host);
	}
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
	memset(t->snap, 0, n); // equal, for any part that turns out to be gone when it is copied
	memset((void*)(uintptr_t)t->guest, 0, n);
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

// The guest's value for a pointer in the library's memory that points at nothing mapped. Such a pointer is not a bug of
// the library: the memory it allocates holds whatever its last user left until the library sets a field (jpeg_set_defaults
// leaves the quantization table pointer of every component it allocated unset), and a library may keep a sentinel such
// as (void *)1 or (void *)-1 in a pointer. The library does not read these values as pointers, but converting its
// structs follows every pointer field, so a pointer that cannot be read gets no twin: the guest gets its low 32 bits,
// which is the sentinel itself and an arbitrary value, as natively, for an unset field.
static uint32_t indeterminate_pointer(const void* hv)
{
	return (uint32_t)(uintptr_t)hv;
}

static uint32_t h2g_ptr(struct conv* c, uint16_t ptr_type, void* hv, uint32_t count, bool is_string, bool counted)
{
	return h2g_ptr_to(c, ty(c->lib, ptr_type)->ref, (ty(c->lib, ptr_type)->flags & EMU_HL_F_CONST) != 0, hv, count,
		is_string, counted);
}

static uint32_t h2g_ptr_to(struct conv* c, uint16_t pointee, bool readonly, void* hv, uint32_t count, bool is_string,
	bool counted)
{
	if (hv == NULL || c->err)
		return 0;
	const struct emu_hl_library* lib = c->lib;
	const struct emu_hl_type* pt = ty(lib, pointee);
	if (pt->kind == EMU_HL_VOID) {
		// a pointer to anything: host data the guest has a copy of is seen there
		struct twin* t = find_containing((uintptr_t)hv, true);
		if (t != NULL) {
			const int64_t off = twin_map(t, (uintptr_t)hv - (uintptr_t)t->host, HOST, GABI);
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
		if (!host_readable(hv, 1))
			return indeterminate_pointer(hv);
		if (c->host_temp)
			return lend_raw(c, hv, readonly);
		// most likely a string in a library's read-only data, or in a file the library has mapped (fontconfig's cache, whose
		// strings are unsigned char *). Without the low heap it can as well be a buffer the library has allocated: then only
		// what cannot be a buffer of bytes is taken for a string.
		uint32_t addr = 0;
		const bool char_string = (pt->flags & EMU_HL_F_CHAR) != 0 &&
			(emu_lowheap32_enabled() || (!counted && (readonly || pt->kind == EMU_HL_SINT)));
		if ((is_string || char_string) && emu_dlsym32_intern_string(hv, &addr) == 0)
			return addr;
		// or a constant table in it
		if (readonly && pt->kind != EMU_HL_VOID && pt->kind != EMU_HL_OPAQUE &&
		    (addr = copy_of_const(hv, (size_t)pt->size[HOST] * (count ? count : 1))) != 0)
			return addr;
		if (!emu_lowheap32_enabled() && pt->kind != EMU_HL_VOID && pt->kind != EMU_HL_OPAQUE && pt->size[GABI] != 0)
			goto make_twin;
		conv_fail(c, "a host pointer above 4 GiB", emu_hl_name(c->lib, pt->name));
		return 0;
	}
make_twin:
	;
	struct twin* t = find_containing((uintptr_t)hv, true);
	if (t != NULL && t->raw) // what follows a lent buffer (lend_raw) is not part of it
		t = NULL;
	if (t != NULL && t->owner == TWIN_HOST && (uintptr_t)hv == (uintptr_t)t->host &&
	    (t->lib != lib || t->type != pointee) && ty(t->lib, t->type)->size[HOST] < pt->size[HOST]) {
		// host memory used again for something larger: the old copy is stale
		twin_free(t);
		t = NULL;
	}
	if (t != NULL) {
		if (!readonly)
			t->readonly = false;
		const int64_t off = twin_map(t, (uintptr_t)hv - (uintptr_t)t->host, HOST, GABI);
		if (off < 0) {
			conv_fail(c, "a host pointer into the middle of a converted value", emu_hl_name(c->lib, pt->name));
			return 0;
		}
		if (count > t->count && t->owner == TWIN_HOST && off == 0) {
			// the array grew: a new copy
			twin_free(t);
		} else {
			if (c->ro_parent != NULL && t->owner == TWIN_HOST) {
				t->hostowned = true;
				kid_add(c, c->ro_parent, t);
			}
			if (t->epoch != g_epoch)
				conv_note(c, t);
			sync_h2g(c, t);
			return t->guest + (uint32_t)off;
		}
	}
	if (!host_readable(hv, 1))
		return indeterminate_pointer(hv);
	t = twin_new(c, pointee, count ? count : 1, TWIN_HOST, 0, hv);
	if (t == NULL)
		return 0;
	// stays until released, as the guest may keep it, unless it is only lent to a callback
	twin_keep(t, !c->host_temp);
	t->temp = c->host_temp;
	t->readonly = readonly;
	if (c->ro_parent != NULL)
		kid_add(c, c->ro_parent, t);
	conv_note(c, t);
	sync_h2g(c, t);
	return t->guest;
}

// --- callbacks: host function pointers that call guest functions ---

#if defined(__x86_64__) || defined(__aarch64__)
// the two registers the entry returns: rax and xmm0 on x86_64, x0 and d0 on aarch64
struct cb_ret { uint64_t ret, fp; };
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

// Fills a fresh page with the stubs of callbacks first_index and on: each loads its index into the register the entry
// reads (r10d on x86_64, w17 on aarch64) and jumps to emu_hostlib32_callback_entry.
static void cb_write_stubs(uint8_t* page, uint32_t first_index)
{
	const uint64_t entry = (uint64_t)(uintptr_t)emu_hostlib32_callback_entry;
	for (uint32_t i = 0; i < CB_PER_PAGE; i++) {
		uint8_t* p = page + i * CB_STUB_SIZE;
		const uint32_t idx = first_index + i;
#if defined(__x86_64__)
		p[0] = 0x41; p[1] = 0xba; memcpy(&p[2], &idx, 4);      // mov $idx, %r10d
		p[6] = 0x49; p[7] = 0xbb; memcpy(&p[8], &entry, 8);    // movabs $entry, %r11
		p[16] = 0x41; p[17] = 0xff; p[18] = 0xe3;              // jmp *%r11
		memset(&p[19], 0xcc, CB_STUB_SIZE - 19);
#else
		_Static_assert(CB_MAX <= 0x10000, "the index is a 16-bit immediate");
		const uint32_t code[CB_STUB_SIZE / 4] = {
			0x52800000u | idx << 5 | 17,                             // movz w17, #idx
			0xd2800000u | (uint32_t)(entry & 0xffff) << 5 | 16,      // movz x16, #entry[15:0]
			0xf2a00000u | (uint32_t)(entry >> 16 & 0xffff) << 5 | 16, // movk x16, #entry[31:16], lsl 16
			0xf2c00000u | (uint32_t)(entry >> 32 & 0xffff) << 5 | 16, // movk x16, #entry[47:32], lsl 32
			0xf2e00000u | (uint32_t)(entry >> 48) << 5 | 16,         // movk x16, #entry[63:48], lsl 48
			0xd61f0200u,                                             // br x16
			0xd4200000u, 0xd4200000u,                                // brk #0
		};
		memcpy(p, code, sizeof(code));
#endif
	}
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
		cb_write_stubs(page, index);
		__builtin___clear_cache((char*)page, (char*)page + 4096);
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

// --- the guest: its ABI, and how its functions are called back ---

// The i386 guest's backend returns %eax only
static struct emu_hl_guest_result invoke_i386(const struct emu_hl_guest_call* call)
{
	const struct emu_hl_guest_result r = { .integer = emu_invoke_guest_callback32(call->fn, call->words, call->nwords) };
	return r;
}

static emu_hl_guest_invoke_fn g_invoke = invoke_i386;

void emu_hostlib32_set_guest(int abi, emu_hl_guest_invoke_fn invoke)
{
	g_gabi = abi;
	g_invoke = invoke;
}

int emu_hostlib32_guest_abi(void)
{
	return g_gabi;
}

uint32_t emu_hostlib32_load32(const void* guest)
{
	return gload_ptr(guest);
}

void emu_hostlib32_store32(void* guest, uint32_t value)
{
	gstore_ptr(guest, value);
}

int emu_hostlib32_read_u32(uint32_t guest, uint32_t* value)
{
	uint32_t v;
	if ((uint64_t)guest + 4u > EMU_GUEST32_TOP || emu_copy_from_guest(&v, (const void*)(uintptr_t)guest, 4) != 0)
		return -EFAULT;
	*value = GABI == EMU_HL_ABI_PPC32 ? __builtin_bswap32(v) : v;
	return 0;
}

int emu_hostlib32_write_u32(uint32_t guest, uint32_t value)
{
	const uint32_t v = GABI == EMU_HL_ABI_PPC32 ? __builtin_bswap32(value) : value;
	if ((uint64_t)guest + 4u > EMU_GUEST32_TOP || emu_copy_to_guest((void*)(uintptr_t)guest, &v, 4) != 0)
		return -EFAULT;
	return 0;
}

uint16_t emu_hostlib32_load16(const void* guest)
{
	return (uint16_t)load_int_abi(GABI, guest, 2, false);
}

void emu_hostlib32_store16(void* guest, uint16_t value)
{
	store_int_abi(GABI, guest, 2, value);
}

uint32_t emu_hostlib32_invoke_guest(uint32_t fn, const uint32_t* args, size_t nargs)
{
	uint8_t arg_words[EMU_DLSYM32_MAX_ARGS];
	if (nargs > EMU_DLSYM32_MAX_ARGS)
		return 0;
	memset(arg_words, 1, sizeof(arg_words));
	const struct emu_hl_guest_call call = { .fn = fn, .words = args, .nwords = nargs, .arg_words = arg_words,
		.nargs = nargs };
	return (uint32_t)g_invoke(&call).integer;
}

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

// Whether a struct is made of 32-bit integers only
static bool only_words(const struct emu_hl_library* lib, uint16_t type)
{
	const struct emu_hl_type* t = ty(lib, type);
	if (t->kind != EMU_HL_STRUCT)
		return false;
	for (uint32_t i = 0; i < t->count; i++) {
		const struct emu_hl_type* f = ty(lib, lib->fields[t->first + i].type);
		if ((f->kind != EMU_HL_SINT && f->kind != EMU_HL_UINT) || f->size[GABI] != 4 || f->size[HOST] != 4)
			return false;
	}
	return true;
}

// A struct or union passed or returned by value as an integer would be: one of 1, 2, 4 or 8 bytes with the same
// layout on both sides and no floating-point member. The i386 caller passes its bytes on the stack and Darwin i386
// returns them in %eax and %edx; the x86_64 and AAPCS64 hosts pass and return them in one integer register. Darwin ppc32
// passes a struct in the registers of the arguments, a word for each 4 bytes, so one made of 32-bit integers is passed
// as the same words the i386 caller puts on the stack; it returns every struct through memory (not supported).
static bool aggregate_as_integer(const struct emu_hl_library* lib, uint16_t type, bool result)
{
	const struct emu_hl_type* t = ty(lib, type);
	const uint32_t size = t->size[HOST];
	if (!(t->kind == EMU_HL_STRUCT || t->kind == EMU_HL_UNION) || !(t->flags & EMU_HL_F_SAME) ||
	    t->size[GABI] != size || !(size == 1 || size == 2 || size == 4 || size == 8) || has_float(lib, type))
		return false;
	if (GABI == EMU_HL_ABI_I386)
		return true;
	return GABI == EMU_HL_ABI_PPC32 && !result && size % 4 == 0 && only_words(lib, type);
}

const char* emu_hostlib32_unsupported(const struct emu_hl_library* lib, uint16_t fn_type)
{
	const struct emu_hl_type* f = ty(lib, fn_type);
	if (f->kind != EMU_HL_FUNCTION)
		return "not a function";
	// the data this library exchanges has not been made to work with a big-endian guest yet
	static const char* const not_for_ppc[] = { "pipewire" };
	for (size_t i = 0; GABI == EMU_HL_ABI_PPC32 && i < sizeof(not_for_ppc) / sizeof(not_for_ppc[0]); i++)
		if (strcmp(lib->name, not_for_ppc[i]) == 0)
			return "a library not yet bridged for ppc code";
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
			if (t->size[GABI] > 8)
				return "a 128-bit integer";
			break;
		case EMU_HL_FLOAT:
			if (t->size[GABI] > 8)
				return "a long double";
			break;
		default:
			if (aggregate_as_integer(lib, ti, i == f->count))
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

// The length of the array argument `arg` points to: the product of the arguments its count annotations name
static uint32_t count_of_args(const struct emu_hl_ann* anns, size_t n, unsigned arg, unsigned nparams,
	const uint32_t* words, const uint32_t* at)
{
	uint64_t count = 1;
	for (size_t i = 0; i < n; i++) {
		if (anns[i].arg != arg || anns[i].kind != EMU_HL_A_COUNT_ARG || anns[i].value < 1 || anns[i].value > nparams)
			continue;
		count *= words[at[anns[i].value - 1]];
		if (count > UINT32_MAX)
			return 0;
	}
	return (uint32_t)count;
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
	while (c->open_arrays != NULL) {
		struct open_array* a = c->open_arrays;
		c->open_arrays = a->next;
		free(a);
	}
	if (--g_inflight == 0)
		dead_free();
}

// Twins the guest owns that the library keeps: the library may read or write them on any call
static void note_kept(struct conv* c)
{
	// Twins made while this goes on are kept at the end of the list and are up to date already
	for (size_t i = 0; i < g_nkept_guest; i++) {
		struct twin* t = g_kept_guest[i];
		if (t->lib == c->lib)
			sync_g2h(c, t);
	}
}

// An array argument whose length only the library knows: the host's copy of up to `max` elements at guest address gv.
// What follows the array is unrelated memory that other threads use meanwhile, and may unmap between any two reads. So
// the guest's bytes are taken with copies that stop where the memory does, and the result is a plain copy of the call's
// own, not a twin: a twin would stand for the memory after the array as well, and another thread's pointer into that
// would be converted as if it pointed into this array. The library only reads such an array: nothing is written back.
static void* open_array_arg(struct conv* c, uint16_t ptr_type, uint32_t gv, uint32_t max)
{
	const uint16_t elem = ty(c->lib, ptr_type)->ref;
	const struct emu_hl_type* e = ty(c->lib, elem);
	// bytes that need no conversion, or the guest's copy of an array the library itself has
	if (gv == 0 || passes_as_is(c->lib, elem) || e->size[GABI] == 0 || find_containing(gv, false) != NULL)
		return g2h_ptr(c, ptr_type, gv, 1, false);
	const uint32_t gs = e->size[GABI], hs = e->size[HOST];
	uint64_t size = (uint64_t)max * gs;
	if (size > EMU_GUEST32_TOP - gv)
		size = EMU_GUEST32_TOP - gv;
	uint8_t* g = NULL;
	size_t done = 0, cap = 0;
	while (done < size) {
		const uint32_t at = gv + (uint32_t)done;
		size_t n = 4096u - (at & 4095u);
		if (n > size - done)
			n = size - done;
		if (done + n > cap) {
			cap = cap ? 2 * cap : 2 * 4096u;
			uint8_t* ng = realloc(g, cap);
			if (ng == NULL) {
				free(g);
				conv_fail(c, "out of memory for an array of", emu_hl_name(c->lib, e->name));
				return NULL;
			}
			g = ng;
		}
		if (emu_copy_from_guest(g + done, (const void*)(uintptr_t)at, n) != 0)
			break;
		done += n;
	}
	struct open_array* a = calloc(1, sizeof(*a) + done / gs * hs);
	if (a == NULL) {
		free(g);
		conv_fail(c, "out of memory for an array of", emu_hl_name(c->lib, e->name));
		return NULL;
	}
	a->next = c->open_arrays;
	c->open_arrays = a;
	for (size_t i = 0; i < done / gs && c->err == 0; i++)
		g2h_value(c, elem, g + i * gs, (uint8_t*)a->elems + i * hs, NULL, 1, false);
	free(g);
	// no element can be read: as any other pointer to nothing (g2h_ptr_to)
	return done >= gs ? (void*)a->elems : (void*)(uintptr_t)gv;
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
	const int64_t off = t != NULL ? twin_map(t, gv - t->guest, GABI, HOST) : -1;
	if (off >= 0)
		n = load_int(t->host + off, it->size[HOST], it->kind == EMU_HL_SINT);
	else
		n = load_int_abi(GABI, (const void*)(uintptr_t)gv, it->size[GABI], it->kind == EMU_HL_SINT);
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
		nwords += ty(lib, lib->params[f->first + i])->size[GABI] > 4 ? 2 : 1;
	}
	const uint64_t arg_base = (uint64_t)st->esp + 4u;
	if (nwords && (arg_base + nwords * 4 > EMU_GUEST32_TOP ||
	    emu_copy_from_guest(words, (const void*)(uintptr_t)arg_base, nwords * 4) != 0))
		return -EFAULT;

	struct emu_host_call call = {0};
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
			v = t->size[GABI] > 4 ? (w[0] | (uint64_t)w[1] << 32) :
				(uint64_t)load_int(w, t->size[GABI], t->kind == EMU_HL_SINT);
			if (t->size[HOST] < 8 && t->kind == EMU_HL_UINT)
				v &= (1ull << (8 * t->size[HOST])) - 1;
			const struct emu_hl_ann* a = ann_find(anns, nanns, i + 1, EMU_HL_A_SIZEOF);
			if (a != NULL && a->value >= 1 && a->value <= f->count) {
				const struct emu_hl_type* pt = ty(lib, lib->params[f->first + a->value - 1]);
				if (pt->kind == EMU_HL_POINTER && v == ty(lib, pt->ref)->size[GABI])
					v = ty(lib, pt->ref)->size[HOST];
			}
			break;
		}
		case EMU_HL_FLOAT:
			v = t->size[GABI] > 4 ? (w[0] | (uint64_t)w[1] << 32) : w[0];
			is_fp = true;
			break;
		case EMU_HL_STRUCT:
		case EMU_HL_UNION:
			if (!aggregate_as_integer(lib, ti, false)) {
				v = 0;
				conv_fail(&c, "cannot pass", emu_hl_name(lib, t->name));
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
			else if (ann_find(anns, nanns, i + 1, EMU_HL_A_COUNT_ARG) != NULL)
				count = count_of_args(anns, nanns, i + 1, f->count, words, at);
			const bool keep = ann_find(anns, nanns, i + 1, EMU_HL_A_KEEP) != NULL;
			const bool out_only = ann_find(anns, nanns, i + 1, EMU_HL_A_OUT) != NULL;
			if (ann_find(anns, nanns, i + 1, EMU_HL_A_ASIS) != NULL) {
				v = w[0];
			} else if ((a = ann_find(anns, nanns, i + 1, EMU_HL_A_COUNT_UPTO)) != NULL) {
				v = (uint64_t)(uintptr_t)open_array_arg(&c, ti, w[0], a->value);
			} else if (out_only && w[0] != 0 && !passes_as_is(lib, t->ref) && ty(lib, t->ref)->kind != EMU_HL_FUNCTION &&
			    find_containing(w[0], false) == NULL) {
				// written only: a blank host copy
				struct twin* tw = twin_new(&c, t->ref, count, TWIN_GUEST, w[0], NULL);
				if (tw != NULL) {
					twin_keep(tw, keep);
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
			conv_fail(&c, "cannot pass", emu_hl_name(lib, t->name));
		}
		emu_host_call_add(&call, is_fp, v);
	}
	if (c.err) {
		finish(&c);
		unlock();
		return c.err;
	}
	unlock();

	const struct emu_aapcs64_ret ret = emu_host_call_run(&call, fn);

	// the call advanced the host Display (its request counter): bring the guest's shadow of it up to date
	for (uint32_t i = 0; i < f->count; i++) {
		const struct emu_hl_type* t = ty(lib, lib->params[f->first + i]);
		void* host;
		if (t->kind == EMU_HL_POINTER && shadow_kind_of(lib, t->ref) == EMU_SHADOW_X11_DISPLAY &&
		    emu_arena32_shadow_get(words[at[i]], EMU_SHADOW_X11_DISPLAY, &host, NULL))
			(void)emu_x11_display_refresh(host, (void*)(uintptr_t)words[at[i]]);
	}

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
		if (rt->size[GABI] > 4) {
			st->eax = (uint32_t)ret.x0;
			st->edx = (uint32_t)(ret.x0 >> 32);
			st->ret_flags |= EMU_I386_RET_EDX;
		} else {
			st->eax = (uint32_t)load_int(&ret.x0, rt->size[HOST], rt->kind == EMU_HL_SINT);
			if (rt->size[GABI] < 4)
				st->eax = (uint32_t)load_int(&st->eax, rt->size[GABI], rt->kind == EMU_HL_SINT);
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
		bool counted = false;
		const struct emu_hl_ann* a = ann_find(anns, nanns, 0, EMU_HL_A_COUNT_CONST);
		if (a != NULL) {
			count = a->value;
			counted = true;
		} else if ((a = ann_find(anns, nanns, 0, EMU_HL_A_COUNT_DEREF)) != NULL) {
			count = deref_count(lib, f, words, at, a->value);
			counted = true;
		}
		++g_epoch;
		if (ann_find(anns, nanns, 0, EMU_HL_A_ASIS) != NULL) {
			if (ret.x0 >= EMU_GUEST32_TOP)
				conv_fail(&c, "a host pointer above 4 GiB", NULL);
			st->eax = (uint32_t)ret.x0;
		} else {
			st->eax = h2g_ptr(&c, f->ref, (void*)(uintptr_t)ret.x0, count,
				ann_find(anns, nanns, 0, EMU_HL_A_STRING) != NULL, counted);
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

#if defined(__x86_64__) || defined(__aarch64__)
struct cb_ret emu_hostlib32_callback(uint32_t index, const uint64_t* gp, const uint64_t* fp, const uint64_t* stack)
{
	const struct callback cb = g_callbacks[index];
	const struct emu_hl_library* lib = cb.lib;
	const struct emu_hl_type* f = ty(lib, cb.type);
	uint32_t words[2 * EMU_DLSYM32_MAX_ARGS];
	uint8_t arg_words[EMU_DLSYM32_MAX_ARGS];
	size_t nwords = 0, ngp = 0, nfp = 0, nstack = 0;
	struct conv c = { .lib = lib, .name = "guest callback", .host_temp = true };
	struct cb_ret r = { 0, 0 };
	struct emu_hl_guest_call call = { .fn = cb.guest_fn, .words = words, .arg_words = arg_words, .nargs = f->count };

	lock();
	g_inflight++;
	++g_epoch;
	for (uint32_t i = 0; i < f->count && c.err == 0; i++) {
		const struct emu_hl_type* t = ty(lib, lib->params[f->first + i]);
		const bool is_fp = t->kind == EMU_HL_FLOAT;
		uint64_t v = is_fp ? (nfp < EMU_HOST_FP_ARG_REGS ? fp[nfp++] : stack[nstack++]) :
			(ngp < EMU_HOST_GP_ARG_REGS ? gp[ngp++] : stack[nstack++]);
		if (is_fp)
			call.fp_args |= 1ull << i;
		if (is_fp && GABI != EMU_HL_ABI_I386 && t->size[GABI] > 8) {
			conv_fail(&c, "cannot convert", emu_hl_name(lib, t->name)); // ppc's long double: two doubles
		} else if (t->kind == EMU_HL_POINTER) {
			words[nwords++] = h2g_ptr(&c, lib->params[f->first + i], (void*)(uintptr_t)v, 1, false, false);
		} else if (t->size[GABI] > 4) {
			words[nwords++] = (uint32_t)v;
			words[nwords++] = (uint32_t)(v >> 32);
		} else {
			if (!is_fp && t->size[GABI] < 4) // the guest gets a whole word, extended as the type is
				v = (uint64_t)load_int(&v, t->size[GABI], t->kind == EMU_HL_SINT);
			words[nwords++] = (uint32_t)v;
		}
		arg_words[i] = t->size[GABI] > 4 ? 2 : 1;
	}
	if (c.err) {
		dprintf(2, "[mldr/emu32] cannot convert the arguments of a callback into guest code: aborting\n");
		abort();
	}
	unlock();

	const struct emu_hl_type* rt = ty(lib, f->ref);
	call.nwords = nwords;
	call.wide_result = (rt->kind == EMU_HL_SINT || rt->kind == EMU_HL_UINT) && rt->size[GABI] > 4;
	call.fp_result = rt->kind == EMU_HL_FLOAT;
	const struct emu_hl_guest_result res = g_invoke(&call);

	lock();
	// what the guest changed in what it was passed goes back to the host
	++g_epoch;
	for (size_t i = 0; i < c.n; i++)
		sync_g2h(&c, c.list[i]);
	if (rt->kind == EMU_HL_SINT || rt->kind == EMU_HL_UINT) {
		// (the i386 backend returns eax alone)
		r.ret = rt->size[GABI] > 4 && GABI != EMU_HL_ABI_I386 ? res.integer :
			(uint64_t)load_int(&res.integer, rt->size[GABI] > 4 ? 4 : rt->size[GABI], rt->kind == EMU_HL_SINT);
	} else if (rt->kind == EMU_HL_POINTER) {
		r.ret = (uint64_t)(uintptr_t)g2h_ptr(&c, f->ref, (uint32_t)res.integer, 1, false);
	} else if (rt->kind == EMU_HL_FLOAT && res.has_fp && rt->size[HOST] <= 8) {
		if (rt->size[HOST] == 4) {
			const float fv = (float)res.fp;
			memcpy(&r.fp, &fv, sizeof(fv));
		} else {
			memcpy(&r.fp, &res.fp, sizeof(res.fp));
		}
	} else if (rt->kind == EMU_HL_FLOAT) {
		dprintf(2, "[mldr/emu32] a guest callback returning a floating-point value: returning 0\n");
	}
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

int emu_hostlib32_push_guest_copy(const struct emu_hl_library* lib, uint32_t guest)
{
	struct conv c = { .lib = lib, .name = "a guest copy" };
	pthread_once(&g_hook_once, register_hook);
	lock();
	g_inflight++;
	++g_epoch;
	struct twin* t = find_containing(guest, false);
	if (t != NULL && t->owner == TWIN_HOST)
		sync_g2h(&c, t);
	finish(&c);
	unlock();
	return c.err;
}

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
	if (ty(lib, ti)->kind == EMU_HL_OPAQUE) {
		addr = (uintptr_t)host < EMU_GUEST32_TOP ? (uint32_t)(uintptr_t)host : handle_of(&c, ti, host);
	} else {
		struct twin* t = find_containing((uintptr_t)host, true);
		if (t != NULL && t->host == host && t->type == ti) {
			conv_note(&c, t);
			addr = t->guest;
		} else {
			t = twin_new(&c, ti, 1, TWIN_HOST, 0, host);
			if (t != NULL) {
				twin_keep(t, true);
				conv_note(&c, t);
				addr = t->guest;
			}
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
		const int64_t off = twin_map(t, guest - t->guest, GABI, HOST);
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
