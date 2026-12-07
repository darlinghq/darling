/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_resolve.h"

#include <string.h>

static const struct { const char *name; const char *path; } libraries[] = {
	{ "StdCLib", "/usr/lib/libSystem.B.dylib" },  /* the C library of MPW and CodeWarrior */
	{ "MathLib", "/usr/lib/libSystem.B.dylib" },  /* libm is part of libSystem */
};

const char *cfm_library_path(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof libraries / sizeof libraries[0]; i++)
		if (strcmp(name, libraries[i].name) == 0)
			return libraries[i].path;
	return NULL;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void miss(struct cfm_resolve *r, enum cfm_miss_reason reason, const struct pef_import_library *lib,
	const struct pef_import_symbol *sym)
{
	r->miss.reason = reason;
	r->miss.library = lib->name;
	r->miss.symbol = sym != NULL ? sym->name : NULL;
	r->miss.symbol_class = sym != NULL ? sym->symbol_class : 0;
}

static int find_library(void *ctx, const struct pef_import_library *lib)
{
	struct cfm_resolve *r = ctx;
	const char *path = cfm_library_path(lib->name);

	if (path != NULL && r->host->open_library(r->host->ctx, path))
		return 1;
	if (!lib->weak)
		miss(r, path == NULL ? CFM_MISS_LIBRARY : CFM_MISS_LOAD, lib, NULL);
	return 0;
}

/* The address of a name of cfm_stdclib.h: code is a class 0 or 2 import and data class 1 (GUESS S6), and the first
   one installs the code and the data. A failed install is CFM_MISS_RUNTIME, which cfm_prepare treats as fatal even
   for a weak symbol. */
static int runtime_address(struct cfm_resolve *r, const struct pef_import_library *lib,
	const struct pef_import_symbol *sym, enum cfm_stdclib_kind kind, uint32_t *p)
{
	if ((sym->symbol_class == PEF_SYMBOL_DATA) != (kind == CFM_STDCLIB_DATA)) {
		if (!sym->weak)
			miss(r, CFM_MISS_CLASS, lib, sym);
		return 0;
	}
	if (!r->stdclib.installed && !cfm_stdclib_install(r->host, &r->stdclib)) {
		miss(r, CFM_MISS_RUNTIME, lib, sym);
		return 0;
	}
	*p = cfm_stdclib_address(&r->stdclib, sym->name);
	return 1;
}

static int find_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	struct cfm_resolve *r = ctx;
	enum cfm_stdclib_kind kind = strcmp(lib->name, "StdCLib") == 0 ? cfm_stdclib_kind(sym->name) : CFM_STDCLIB_NONE;
	uint32_t p;
	uint8_t *vector;

	if (kind != CFM_STDCLIB_NONE) {
		if (!runtime_address(r, lib, sym, kind, &p))
			return 0;
	} else if (!r->host->lookup(r->host->ctx, cfm_library_path(lib->name), sym->name, &p)) {
		if (!sym->weak)
			miss(r, CFM_MISS_SYMBOL, lib, sym);
		return 0;
	}
	switch (sym->symbol_class) {
	case PEF_SYMBOL_CODE:
	case PEF_SYMBOL_DATA:
		*address = p;
		return 1;
	case PEF_SYMBOL_TVECT:
		if (!r->host->alloc_tvect(r->host->ctx, &vector, address)) {
			miss(r, CFM_MISS_MEMORY, lib, sym);
			return 0;
		}
		put32(vector, p);
		put32(vector + 4, 0);
		return 1;
	default:
		if (!sym->weak)
			miss(r, CFM_MISS_CLASS, lib, sym);
		return 0;
	}
}

void cfm_resolver(struct cfm_resolve *r, struct pef_resolver *out)
{
	out->ctx = r;
	out->find_library = find_library;
	out->find_symbol = find_symbol;
}
