/* SPDX-License-Identifier: GPL-3.0-only */
/* See hl_bind.h. */
#include "hl_bind.h"
#include "hl_abi_hash.h"
#include "../gmem.h"
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct slot {
	struct hl_bound b;
	void *fn;
};
struct lib {
	size_t n;
	struct slot s[];
};
struct table {
	int abi;
	const struct lib *lib[HL_LIB_COUNT]; /* by library index; NULL: no table owns these numbers */
};
static _Atomic(const struct table *) g_tab;

int hl_stub_verify(const struct macho_image *img, const struct hl_table *t)
{
	const uint64_t at = binder_lookup(img, "___dh_abi_hash");
	if (!at) return 0;
	if (!t) return -1; /* it carries a stub datum, and there is no table for it */
	const uint64_t host = img->host_base + at;
	if (gmem_check(host, 8, HL_ACC_R) != 0) return -1;
	const uint8_t *p = (const uint8_t *)(uintptr_t)host;
	uint64_t v = 0;
	for (int i = 0; i < 8; i++) v = v << 8 | p[i];
	return v == hl_abi_hash(t->lib, HL_LIB_BASE(t->index)) ? 1 : -1;
}

static const struct lib *bind_lib(const struct emu_hl_library *lib, int abi, char *err, size_t en)
{
	struct lib *l = calloc(1, sizeof *l + lib->nfuncs * sizeof l->s[0]);
	if (!l) { snprintf(err, en, "%s: out of memory", lib->name); return NULL; }
	l->n = lib->nfuncs;
	for (size_t i = 0; i < lib->nfuncs; i++) {
		if (hl_bind(lib, i, abi, &l->s[i].b, err, en)) goto fail;
		const char *name = emu_hl_name(lib, lib->funcs[i].name);
		if (!(l->s[i].fn = dlsym(RTLD_MAIN_ONLY, name))) {
			snprintf(err, en, "%s: not found in the host executable", name);
			goto fail;
		}
	}
	return l;
fail:
	free(l);
	return NULL;
}

int hl_provider_open(const struct hl_table *const *tabs, size_t n, int abi, const struct hl_host_env *env, char *err, size_t en)
{
	if (atomic_load_explicit(&g_tab, memory_order_acquire)) { snprintf(err, en, "hostlib provider opened twice"); return -1; }
	if (!n || n > HL_LIB_COUNT) { snprintf(err, en, "%zu tables: 1 to %u are allowed", n, HL_LIB_COUNT); return -1; }
	struct table *t = calloc(1, sizeof *t);
	if (!t) { snprintf(err, en, "out of memory"); return -1; }
	t->abi = abi;
	/* first everything that can be wrong with the descriptors and the symbols, then the open steps: a table that is wrong leaves no
	 * provider open, since there is no close step */
	for (size_t k = 0; k < n; k++) {
		const struct hl_table *d = tabs[k];
		const char *name = d->lib->name;
		if (d->index >= HL_LIB_COUNT) { snprintf(err, en, "%s: index %u is past the last library %u", name, d->index, HL_LIB_COUNT - 1); goto fail; }
		if (t->lib[d->index]) { snprintf(err, en, "%s: index %u is taken by another table", name, d->index); goto fail; }
		if (d->lib->nfuncs > HL_LIB_SLOTS) { snprintf(err, en, "%s: %zu functions do not fit %u slots", name, d->lib->nfuncs, HL_LIB_SLOTS); goto fail; }
#ifndef HL_BRIDGE_TEST
		if (!d->open) { snprintf(err, en, "%s: no provider open step", name); goto fail; }
#endif
		if (!(t->lib[d->index] = bind_lib(d->lib, abi, err, en))) goto fail;
	}
	for (size_t k = 0; k < n; k++) {
		const struct hl_table *d = tabs[k];
		int32_t st = d->open ? d->open(env) : 0;
		if (st) { snprintf(err, en, "%s: provider open failed: %d", d->lib->name, (int)st); goto fail; }
	}
	atomic_store_explicit(&g_tab, t, memory_order_release);
	return 0;
fail:
	for (unsigned i = 0; i < HL_LIB_COUNT; i++) free((void *)t->lib[i]);
	free(t);
	return -1;
}

int32_t hl_trap(uint32_t nr, void *frame)
{
	const struct table *t = atomic_load_explicit(&g_tab, memory_order_acquire);
	if (!t) return HL_E_FAULT;
	const uint32_t off = nr - HL_NR_BASE, slot = off % HL_LIB_SLOTS;
	const struct lib *l = off / HL_LIB_SLOTS < HL_LIB_COUNT ? t->lib[off / HL_LIB_SLOTS] : NULL;
	if (!l || slot >= l->n) {
		const struct hl_engine_ops *ops = hl_engine(t->abi);
		if (ops) ops->set_result(frame, HL_E_FAULT);
		return HL_E_FAULT;
	}
	return hl_dispatch(&l->s[slot].b, l->s[slot].fn, frame);
}

#ifdef HL_TEST
void hl_bind_reset(void)
{
	const struct table *t = atomic_exchange(&g_tab, NULL);
	if (!t) return;
	for (unsigned i = 0; i < HL_LIB_COUNT; i++) free((void *)t->lib[i]);
	free((void *)t);
}
#endif
