/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_resolve.h"
#include "cfm_trap_export.h"

#include <string.h>

#include "cfm_adapt.h"
#include "cfm_bridge.h"
#include "cfm_libmap.h"
#include "cfm_launch.h"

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
	r->miss.image = NULL;
	r->miss.why = NULL;
	r->miss.symbol_class = sym != NULL ? sym->symbol_class : 0;
	r->miss.param = 0;
}

/* A library is found if the host has it (a host that says, cfm_host.h has_library) and every image of its group opens; the
   first that does not is the miss. A weak library that is not found records nothing. */
/* The fragment of a library that only the program's files have, NULL when none does */
static const struct cfm_fragment *app_library(struct cfm_resolve *r, const struct pef_import_library *lib, const char **why)
{
	*why = NULL;
	if (r->host->app_library == NULL || r->arch == PEF_ARCH_M68K)
		return NULL;
	return r->host->app_library(r->host->app_libraries, lib->name, lib->current_version, lib->old_imp_version, 0, why);
}

static int find_library(void *ctx, const struct pef_import_library *lib)
{
	struct cfm_resolve *r = ctx;
	const struct cfm_library_group *group = cfm_library_group(lib->name);
	unsigned i;

	if (group == NULL) {
		const char *why;

		if (app_library(r, lib, &why) != NULL)
			return 1;
		/* a library that is there and cannot be prepared fails the whole load, a weak one too (Mac OS Runtime Architectures,
		   chapter 1, "Preparing a Closure") */
		if (why != NULL) {
			miss(r, CFM_MISS_LOAD, lib, NULL);
			r->miss.image = "a file of the program";
			r->miss.why = why;
		} else if (!lib->weak)
			miss(r, CFM_MISS_LIBRARY, lib, NULL);
		return 0;
	}
	if (r->host->has_library != NULL && !r->host->has_library(r->host->ctx, lib->name)) {
		if (!lib->weak)
			miss(r, CFM_MISS_ABSENT, lib, NULL);
		return 0;
	}
	for (i = 0; i < group->image_count; i++)
		if (!r->host->open_library(r->host->ctx, group->images[i])) {
			if (!lib->weak) {
				miss(r, CFM_MISS_LOAD, lib, NULL);
				r->miss.image = group->images[i];
				r->miss.why = r->host->library_error != NULL ? r->host->library_error(r->host->ctx) : NULL;
			}
			return 0;
		}
	return 1;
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

/* An import of a Mach-O function that takes a procedure pointer, found at *p: its adapter's entry replaces *p (and *routine says
   so), or the import is refused, naming the parameter, when a parameter has no adapter or the host cannot place one. A weak
   import is left 0 without a record, as any other miss is. */
static int adapt_import(struct cfm_resolve *r, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *p, const struct cfm_bridge_routine **routine)
{
	const struct cfm_adapter *a = cfm_adapter_find(lib->name, sym->name);
	unsigned param;

	if (cfm_unadapted_callback(lib->name, sym->name, &param)) {
		if (!sym->weak) {
			miss(r, CFM_MISS_CALLBACK, lib, sym);
			r->miss.param = param;
		}
		return 0;
	}
	if (a == NULL)
		return 1;
	if (r->host->bridge == NULL || !r->host->bridge(r->host->ctx, &a->routine, p)) {
		if (!sym->weak) {
			miss(r, CFM_MISS_ADAPTER, lib, sym);
			r->miss.param = a->param;
		}
		return 0;
	}
	*routine = &a->routine;
	return 1;
}

static int is_m68k(const struct cfm_resolve *r)
{
	return r->arch == PEF_ARCH_M68K;
}

static int check_m68k_class(struct cfm_resolve *r, const struct pef_import_library *lib,
	const struct pef_import_symbol *sym)
{
	if (sym->symbol_class == PEF_SYMBOL_CODE || sym->symbol_class == PEF_SYMBOL_TVECT)
		return 1;
	if (!sym->weak)
		miss(r, CFM_MISS_CLASS, lib, sym);
	return 0;
}

static int resolve_m68k_stub(struct cfm_resolve *r, const struct pef_import_library *lib,
	const struct pef_import_symbol *sym, uint32_t target, const struct cfm_bridge_routine *routine,
	uint32_t *stub_out)
{
	void *mctx = r->host->m68k_ctx != NULL ? r->host->m68k_ctx : r->host->ctx;
	uint32_t val = 0;
	enum cfm_m68k_stub_status st;

	if (r->host->m68k_stub == NULL) {
		if (!sym->weak)
			miss(r, CFM_MISS_MARSHAL, lib, sym);
		return 0;
	}
	st = r->host->m68k_stub(mctx, lib->name, sym->name, target, routine, &val);
	if (st == CFM_M68K_STUB_OK) {
		*stub_out = val;
		return 1;
	}
	if (st == CFM_M68K_STUB_MEMORY) {
		miss(r, CFM_MISS_MEMORY, lib, sym);
		return 0;
	}
	if (st == CFM_M68K_STUB_HOOKED) {
		if (!sym->weak)
			miss(r, CFM_MISS_ENGINE, lib, sym);
		return 0;
	}
	if (st == CFM_M68K_STUB_CALLBACK) {
		if (!sym->weak) {
			miss(r, CFM_MISS_CALLBACK, lib, sym);
			r->miss.param = val;
		}
		return 0;
	}
	if (!sym->weak)
		miss(r, CFM_MISS_MARSHAL, lib, sym);
	return 0;
}

static int is_mixed_mode_routine(const char *name)
{
	return strcmp(name, "NewRoutineDescriptor") == 0 || strcmp(name, "DisposeRoutineDescriptor") == 0
		|| strcmp(name, "CallUniversalProc") == 0;
}

static int is_mixed_mode_or_upp_ctor(const char *name)
{
	size_t len;

	if (is_mixed_mode_routine(name))
		return 1;
	len = strlen(name);
	return len >= 7 && strncmp(name, "New", 3) == 0 && strcmp(name + len - 3, "UPP") == 0;
}

static int check_m68k_callbacks(struct cfm_resolve *r, const struct pef_import_library *lib,
	const struct pef_import_symbol *sym)
{
	unsigned param;
	const struct cfm_adapter *a;

	if (r->host->m68k_mixedmode && is_mixed_mode_routine(sym->name))
		return 1;
	if (is_mixed_mode_or_upp_ctor(sym->name)) {
		if (!sym->weak) {
			miss(r, CFM_MISS_CALLBACK, lib, sym);
			r->miss.param = 0;
		}
		return 0;
	}
	if (cfm_unadapted_callback(lib->name, sym->name, &param)) {
		if (!sym->weak) {
			miss(r, CFM_MISS_CALLBACK, lib, sym);
			r->miss.param = param;
		}
		return 0;
	}
	a = cfm_adapter_find(lib->name, sym->name);
	if (a != NULL) {
		if (!sym->weak) {
			miss(r, CFM_MISS_CALLBACK, lib, sym);
			r->miss.param = a->param;
		}
		return 0;
	}
	return 1;
}

/* The system heaps names of the Memory Managers routines: a process has one heap, so RecoverHandleSys is RecoverHandle (Inside Macintosh: Memory,
   "Memory Manager Routines": the routines with Sys at the end differ only in the heap they work on) */
static const char *system_heap_name(const char *name)
{
	static const char *const names[][2] = { { "RecoverHandleSys", "RecoverHandle" }, { "NewPtrSys", "NewPtr" },
		{ "NewPtrSysClear", "NewPtrClear" }, { "NewHandleSys", "NewHandle" }, { "NewHandleSysClear", "NewHandleClear" },
		{ "ReallocateHandleSys", "ReallocateHandle" }, { "ReserveMemSys", "ReserveMem" }, { "PurgeSpaceSysTotal", "PurgeSpaceTotal" },
		{ "PurgeSpaceSysContiguous", "PurgeSpaceContiguous" },
		/* the trap of GetHandleSize without its glue (MacMemory.h) */
		{ "InlineGetHandleSize", "GetHandleSize" },
#include "cfm_pkg1_aliases.inc"
#include "cfm_pkg2_aliases.inc"
#include "cfm_pkg3_aliases.inc"
#include "cfm_pkg4_aliases.inc"
#include "cfm_pkg5_aliases.inc"
#include "cfm_pkg6_aliases.inc"
#include "cfm_pkg7_aliases.inc"
	};
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		if (strcmp(name, names[i][0]) == 0)
			return names[i][1];
	return name;
}

/* CodeFragmentMgr shares CarbonCore with other libraries. Keep FindSymbol
   and PEF imports within the public API (IM: PowerPC System Software, 3-34). */
static int cfm_manager_symbol(const char *name)
{
	static const char *const names[] = {
		"GetSharedLibrary", "GetDiskFragment", "GetMemFragment", "CloseConnection",
		"FindSymbol", "CountSymbols", "GetIndSymbol"
	};

	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
		if (strcmp(name, names[i]) == 0)
			return 1;
	return 0;
}

/* The Code Fragment Manager's library and the name of the fragment in the System file */
static int is_fragment_manager(const char *library)
{
	return strcmp(library, "CodeFragmentMgr") == 0 || strcmp(library, "CFragManager") == 0;
}

/* these keep the frame of their caller, or return to it more than once */
static int needs_callers_frame(const char *name)
{
	return strstr(name, "setjmp") != NULL || strstr(name, "longjmp") != NULL || strcmp(name, "vfork") == 0;
}

static int find_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	struct cfm_resolve *r = ctx;
	int m68k = is_m68k(r);
	enum cfm_stdclib_kind kind = !m68k && strcmp(lib->name, "StdCLib") == 0
		? cfm_stdclib_kind(sym->name) : CFM_STDCLIB_NONE;
	const struct cfm_bridge_routine *routine = cfm_bridge_find(lib->name, sym->name);
	const struct cfm_library_group *group = cfm_library_group(lib->name);
	uint32_t p;
	uint8_t *vector;
	int found;

	/* a fragment's export is linked as it is: a transition vector or data of one fragment is what the other one uses */
	if (group == NULL) {
		const char *why;
		const struct cfm_fragment *fragment = app_library(r, lib, &why);

		if (fragment != NULL) {
			uint8_t symbol_class;

			if (cfm_find_symbol_export(fragment, sym->name, address, &symbol_class)) {
				if (symbol_class == sym->symbol_class)
					return 1;
				if (!sym->weak)
					miss(r, CFM_MISS_CLASS, lib, sym);
			} else if (!sym->weak)
				miss(r, CFM_MISS_SYMBOL, lib, sym);
			*address = 0;
			return 0;
		}
	}
	if (!m68k && sym->symbol_class != PEF_SYMBOL_DATA && r->host->program_routine != NULL && group != NULL
		&& group == cfm_library_group("InterfaceLib") && r->host->program_routine(r->host->ctx, sym->name, &p)) {
		routine = NULL;
		found = 1;
	} else if (is_fragment_manager(lib->name) && !cfm_manager_symbol(sym->name)) {
		found = 0;
	} else if (kind != CFM_STDCLIB_NONE) {
		/* runtime_address has recorded its own miss */
		if (!runtime_address(r, lib, sym, kind, &p))
			return 0;
		found = 1;
	} else if (routine != NULL) {
		if (m68k) {
			if (!check_m68k_class(r, lib, sym) || !check_m68k_callbacks(r, lib, sym)
				|| !resolve_m68k_stub(r, lib, sym, 0, routine, &p))
				return 0;
			found = 1;
		} else {
			found = r->host->bridge != NULL && r->host->bridge(r->host->ctx, routine, &p);
		}
	} else {
		found = group != NULL && cfm_lookup_in_group(r->host, cfm_symbol_group(group, lib->name, sym->name),
			system_heap_name(sym->name), &p);
		/* a Toolbox routine that nothing of Darling has but the classic layer serves as a trap for 68K code: the last resort */
		if (!found && !m68k && group == cfm_library_group("InterfaceLib") && sym->symbol_class != PEF_SYMBOL_DATA
			&& (routine = cfm_trap_export_find(sym->name)) != NULL)
			found = r->host->bridge != NULL && r->host->bridge(r->host->ctx, routine, &p);
		if (found && sym->symbol_class != PEF_SYMBOL_DATA) {
			if (m68k) {
				if (!check_m68k_class(r, lib, sym) || !check_m68k_callbacks(r, lib, sym)
					|| !resolve_m68k_stub(r, lib, sym, p, NULL, &p))
					return 0;
			} else if (!adapt_import(r, lib, sym, &p, &routine))
				return 0;
		}
	}
	if (!found) {
		if (!sym->weak)
			miss(r, CFM_MISS_SYMBOL, lib, sym);
		return 0;
	}
	/* a function of the process that PEF code calls directly gets a whole parameter area (bridge routines have the
	   gate's frame) */
	if (!m68k && routine == NULL && sym->symbol_class != PEF_SYMBOL_DATA && r->host->frame_wrap != NULL
		&& !needs_callers_frame(sym->name)) {
		uint32_t wrapped;

		if (r->host->frame_wrap(r->host->ctx, p, &wrapped))
			p = wrapped;
	}
	/* a function of the process that PEF code calls directly: traced calls go through a thunk (bridge routines are traced by the gate) */
	if (routine == NULL && sym->symbol_class != PEF_SYMBOL_DATA && r->host->trace_wrap != NULL) {
		uint32_t wrapped;

		if (r->host->trace_wrap(r->host->ctx, lib->name, sym->name, p, &wrapped))
			p = wrapped;
	}
	/* outside the trace's thunk and the gate, which then see Darling's own pointers */
	if (!m68k && sym->symbol_class != PEF_SYMBOL_DATA && r->host->record_wrap != NULL) {
		uint32_t wrapped;

		if (r->host->record_wrap(r->host->ctx, lib->name, sym->name, p, &wrapped))
			p = wrapped;
	}
	switch (sym->symbol_class) {
	case PEF_SYMBOL_CODE:
		if (routine != NULL && !m68k) {  /* PPC bridge routine has no direct class 0 entry */
			if (!sym->weak)
				miss(r, CFM_MISS_CLASS, lib, sym);
			return 0;
		}
		*address = p;
		return 1;
	case PEF_SYMBOL_DATA:
		if (routine != NULL) {  /* an import of a routine as data would read its entry as data */
			if (!sym->weak)
				miss(r, CFM_MISS_CLASS, lib, sym);
			return 0;
		}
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
