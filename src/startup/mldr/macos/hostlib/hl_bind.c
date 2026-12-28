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
struct table {
	size_t n;
	int abi;
	struct slot s[];
};
static _Atomic(const struct table *) g_tab;

int hl_stub_verify(const struct macho_image *img, const struct emu_hl_library *lib)
{
	const uint64_t at = binder_lookup(img, "___dh_abi_hash");
	if (!at) return 0;
	const uint64_t host = img->host_base + at;
	if (gmem_check(host, 8, HL_ACC_R) != 0) return -1;
	const uint8_t *p = (const uint8_t *)(uintptr_t)host;
	uint64_t v = 0;
	for (int i = 0; i < 8; i++) v = v << 8 | p[i];
	return v == hl_abi_hash(lib) ? 1 : -1;
}

int hl_provider_open(const struct emu_hl_library *lib, int abi, int32_t (*resolve)(void), char *err, size_t en)
{
	if (atomic_load_explicit(&g_tab, memory_order_acquire)) { snprintf(err, en, "hostlib provider opened twice"); return -1; }
#ifndef HL_BRIDGE_TEST
	if (!resolve) { snprintf(err, en, "no provider resolve step"); return -1; }
#endif
	int32_t st = resolve ? resolve() : 0;
	if (st) { snprintf(err, en, "provider resolve failed: %d", (int)st); return -1; }
	struct table *t = calloc(1, sizeof *t + lib->nfuncs * sizeof t->s[0]);
	if (!t) { snprintf(err, en, "out of memory"); return -1; }
	t->n = lib->nfuncs;
	t->abi = abi;
	for (size_t i = 0; i < lib->nfuncs; i++) {
		if (hl_bind(lib, i, abi, &t->s[i].b, err, en)) goto fail;
		const char *name = emu_hl_name(lib, lib->funcs[i].name);
		if (!(t->s[i].fn = dlsym(RTLD_MAIN_ONLY, name))) {
			snprintf(err, en, "%s: not found in the host executable", name);
			goto fail;
		}
	}
	atomic_store_explicit(&g_tab, t, memory_order_release);
	return 0;
fail:
	free(t);
	return -1;
}

int32_t hl_trap(uint32_t nr, void *frame)
{
	const struct table *t = atomic_load_explicit(&g_tab, memory_order_acquire);
	if (!t) return HL_E_FAULT;
	uint32_t slot = nr - HL_NR_BASE;
	if (slot >= t->n) {
		const struct hl_engine_ops *ops = hl_engine(t->abi);
		if (ops) ops->set_result(frame, HL_E_FAULT);
		return HL_E_FAULT;
	}
	return hl_dispatch(&t->s[slot].b, t->s[slot].fn, frame);
}

#ifdef HL_TEST
void hl_bind_reset(void) { free((void *)atomic_exchange(&g_tab, NULL)); }
#endif
