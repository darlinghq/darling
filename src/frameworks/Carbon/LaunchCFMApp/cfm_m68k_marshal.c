/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_m68k_internal.h"

#include "cfm_bridge.h"

#include <stdlib.h>
#include <string.h>

#ifdef CLASSIC_HAVE_CFM68K_MARSHAL
#include "classic_cfm68k_marshal.h"
_Static_assert((int)CFM_M68K_KIND_INT == (int)CFM68K_INT
	&& (int)CFM_M68K_KIND_FLOAT == (int)CFM68K_FLOAT
	&& (int)CFM_M68K_KIND_DOUBLE == (int)CFM68K_DOUBLE
	&& (int)CFM_M68K_KIND_AGGREGATE == (int)CFM68K_AGGREGATE
	&& (int)CFM_M68K_KIND_EXTENDED == (int)CFM68K_EXTENDED, "CFM68K slot kind mismatch");
_Static_assert((int)CFM_M68K_CONV_C == (int)CFM68K_C
	&& (int)CFM_M68K_CONV_PASCAL == (int)CFM68K_PASCAL, "CFM68K convention mismatch");
_Static_assert((int)CFM_M68K_RES_NONE == (int)CFM68K_RESULT_NONE
	&& (int)CFM_M68K_RES_D0 == (int)CFM68K_RESULT_D0
	&& (int)CFM_M68K_RES_HIDDEN == (int)CFM68K_RESULT_HIDDEN
	&& (int)CFM_M68K_RES_STACK == (int)CFM68K_RESULT_STACK, "CFM68K result kind mismatch");
#endif

/* Supplemental descriptors verified against Darling headers (Navigation.h, Threads.h, cfm_bridge.c, rung 2). */
static const struct cfm_m68k_slot_desc nav_dlg_slots[] = {
	{ "dialogOptions", "NavDialogOptions *", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
};
static const struct cfm_m68k_slot_desc nav_reply_slots[] = {
	{ "reply", "NavReplyRecord *", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
};
static const struct cfm_m68k_slot_desc dispose_thread_slots[] = {
	{ "threadToDump", "ThreadID", CFM_M68K_KIND_INT, 6, 4, 0, 4, 0 },
	{ "threadResult", "void *", CFM_M68K_KIND_INT, 2, 4, 0, 4, 0 },
	{ "recycleThread", "Boolean", CFM_M68K_KIND_INT, 0, 2, 0, 1, 0 },
};
static const struct cfm_m68k_slot_desc cur_thread_slots[] = {
	{ "currentThreadID", "ThreadID *", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
};
static const struct cfm_m68k_slot_desc port_window_slots[] = {
	{ "window", "WindowRef", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
};
static const struct cfm_m68k_slot_desc port_dialog_slots[] = {
	{ "dialog", "DialogRef", CFM_M68K_KIND_INT, 0, 4, 0, 4, 0 },
};

static const struct {
	const char *library;
	struct cfm_m68k_import_desc imp;
	const struct cfm_m68k_slot_desc *slots;
} supplemental_imports[] = {
	{ "NavigationLib", { "NavGetDefaultDialogOptions", 0, 1, 6, 4, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 4, 2, 0, 0, 0 }, nav_dlg_slots },
	{ "NavigationLib", { "NavLoad", 0, 0, 2, 0, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 0, 2, 0, 0, 0 }, NULL },
	{ "NavigationLib", { "NavUnload", 0, 0, 2, 0, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 0, 2, 0, 0, 0 }, NULL },
	{ "NavigationLib", { "NavDisposeReply", 0, 1, 6, 4, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 4, 2, 0, 0, 0 }, nav_reply_slots },
	{ "ThreadsLib", { "DisposeThread", 0, 3, 12, 10, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 10, 2, 0, 0, 0 }, dispose_thread_slots },
	{ "ThreadsLib", { "YieldToAnyThread", 0, 0, 2, 0, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 0, 2, 0, 0, 0 }, NULL },
	{ "ThreadsLib", { "GetCurrentThread", 0, 1, 6, 4, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_STACK, 2, 4, 2, 0, 0, 0 }, cur_thread_slots },
	{ "CarbonLib", { "SetPortWindowPort", 0, 1, 4, 4, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 }, port_window_slots },
	{ "CarbonLib", { "SetPortDialogPort", 0, 1, 4, 4, 0, CFM_M68K_CONV_PASCAL,
		CFM_M68K_RES_NONE, 0, 0, 0, 0, 0, 0 }, port_dialog_slots },
};

static char *dup_str(const char *s)
{
	size_t len = strlen(s) + 1;
	char *p = malloc(len);

	if (p != NULL)
		memcpy(p, s, len);
	return p;
}

static int ends_with(const char *s, const char *suffix)
{
	size_t slen, suflen;

	if (s == NULL)
		return 0;
	slen = strlen(s);
	suflen = strlen(suffix);
	return slen >= suflen && strcmp(s + slen - suflen, suffix) == 0;
}

static int is_callback_slot_type(const char *type)
{
	if (type == NULL)
		return 0;
	return strcmp(type, "ProcPtr") == 0 || strcmp(type, "UniversalProcPtr") == 0
		|| ends_with(type, "UPP") || ends_with(type, "ProcPtr") || ends_with(type, "TPP");
}

#ifdef CLASSIC_HAVE_CFM68K_MARSHAL
static int cmp_classic_import(const void *key, const void *elem)
{
	const char *name = key;
	const struct classic_cfm68k_import *imp = elem;

	return strcmp(name, imp->name);
}
#endif

static int lookup_marshal(const struct cfm_m68k *m, const char *library, const char *symbol,
	struct cfm_m68k_marshal_view *out)
{
	size_t i;

	if (m->extra_imports != NULL && m->extra_imports->imports != NULL) {
		for (i = 0; i < m->extra_imports->nimports; i++) {
			const struct cfm_m68k_import_desc *imp = &m->extra_imports->imports[i];

			if (imp->name != NULL && strcmp(imp->name, symbol) == 0) {
				if (imp->nslots > CFM_M68K_MAX_ARGS)
					return 0;
				if (imp->nslots > 0 && m->extra_imports->slots == NULL)
					return 0;
				if ((size_t)imp->first_slot + imp->nslots > m->extra_imports->nslots)
					return 0;
				out->imp = *imp;
				if (imp->nslots > 0)
					memcpy(out->slots, &m->extra_imports->slots[imp->first_slot],
						imp->nslots * sizeof out->slots[0]);
				return 1;
			}
		}
	}
	for (i = 0; i < sizeof supplemental_imports / sizeof supplemental_imports[0]; i++) {
		if (strcmp(supplemental_imports[i].library, library) == 0
			&& strcmp(supplemental_imports[i].imp.name, symbol) == 0) {
			out->imp = supplemental_imports[i].imp;
			if (out->imp.nslots > 0)
				memcpy(out->slots, supplemental_imports[i].slots,
					out->imp.nslots * sizeof out->slots[0]);
			return 1;
		}
	}
#ifdef CLASSIC_HAVE_CFM68K_MARSHAL
	{
		const struct classic_cfm68k_import *found = bsearch(symbol, classic_cfm68k_imports,
			sizeof classic_cfm68k_imports / sizeof classic_cfm68k_imports[0],
			sizeof classic_cfm68k_imports[0], cmp_classic_import);
		if (found != NULL) {
			if (found->nslots > CFM_M68K_MAX_ARGS)
				return 0;
			out->imp.name = found->name;
			out->imp.first_slot = found->first_slot;
			out->imp.nslots = found->nslots;
			out->imp.arg_bytes = found->arg_bytes;
			out->imp.callee_pops = found->callee_pops;
			out->imp.variadic = found->variadic;
			out->imp.convention = found->convention;
			out->imp.result = found->result;
			out->imp.result_size = found->result_size;
			out->imp.result_offset = found->result_offset;
			out->imp.result_slot_size = found->result_slot_size;
			out->imp.result_value_offset = found->result_value_offset;
			out->imp.result_by_pointer = found->result_by_pointer;
			out->imp.callback_mask = found->callback_mask;
			for (i = 0; i < found->nslots; i++) {
				const struct classic_cfm68k_slot *s = &classic_cfm68k_slots[found->first_slot + i];
				out->slots[i].name = s->name;
				out->slots[i].type = s->type;
				out->slots[i].kind = s->kind;
				out->slots[i].offset = s->offset;
				out->slots[i].slot_size = s->slot_size;
				out->slots[i].value_offset = s->value_offset;
				out->slots[i].value_size = s->value_size;
				out->slots[i].by_pointer = s->by_pointer;
			}
			return 1;
		}
	}
#endif
	return 0;
}

static int validate_marshal(const struct cfm_m68k_marshal_view *v, const struct cfm_bridge_routine *routine)
{
	const struct cfm_m68k_import_desc *imp = &v->imp;
	uint16_t i;

	if (imp->name == NULL || imp->nslots > CFM_M68K_MAX_ARGS || imp->callee_pops > imp->arg_bytes)
		return 0;
	if (routine != NULL && imp->nslots > CFM_BRIDGE_ARGS)
		return 0;
	if (imp->convention != CFM_M68K_CONV_C && imp->convention != CFM_M68K_CONV_PASCAL)
		return 0;
	switch (imp->result) {
	case CFM_M68K_RES_NONE:
		break;
	case CFM_M68K_RES_D0:
		if (imp->result_size != 1u && imp->result_size != 2u && imp->result_size != 4u)
			return 0;
		break;
	case CFM_M68K_RES_HIDDEN:
		if (imp->convention != CFM_M68K_CONV_C || imp->arg_bytes < 4u
			|| imp->result_size == 0 || imp->result_size > CFM_M68K_MAX_RESULT_BYTES)
			return 0;
		break;
	case CFM_M68K_RES_STACK:
		if (imp->result_by_pointer > 1u || imp->result_size == 0 || imp->result_size > CFM_M68K_MAX_RESULT_BYTES)
			return 0;
		if ((uint32_t)imp->result_offset + imp->result_slot_size > imp->arg_bytes)
			return 0;
		if (imp->result_by_pointer == 1u) {
			if (imp->result_slot_size != 4u)
				return 0;
		} else if ((uint32_t)imp->result_value_offset + imp->result_size > imp->result_slot_size) {
			return 0;
		}
		break;
	default:
		return 0;
	}
	for (i = 0; i < imp->nslots; i++) {
		const struct cfm_m68k_slot_desc *s = &v->slots[i];

		if (imp->result == CFM_M68K_RES_HIDDEN && s->offset < 4u)
			return 0;
		if (s->by_pointer > 1u || (uint32_t)s->offset + s->slot_size > imp->arg_bytes)
			return 0;
		if (s->by_pointer == 1u) {
			if (s->slot_size != 4u || s->value_offset != 0)
				return 0;
			continue;
		}
		if ((uint32_t)s->value_offset + s->value_size > s->slot_size)
			return 0;
		switch (s->kind) {
		case CFM_M68K_KIND_INT:
			if (s->value_size != 1u && s->value_size != 2u && s->value_size != 4u)
				return 0;
			break;
		case CFM_M68K_KIND_FLOAT:
			if (s->value_size != 4u)
				return 0;
			break;
		case CFM_M68K_KIND_DOUBLE:
			if (s->value_size != 8u)
				return 0;
			break;
		case CFM_M68K_KIND_AGGREGATE:
		case CFM_M68K_KIND_EXTENDED:
			if (s->value_size == 0 || s->value_size > CFM_M68K_MAX_RESULT_BYTES)
				return 0;
			break;
		default:
			return 0;
		}
	}
	return 1;
}

static int find_callback_param(const struct cfm_m68k_marshal_view *v, uint32_t *param_out)
{
	uint32_t mask = v->imp.callback_mask;
	uint16_t i;

	for (i = 0; i < v->imp.nslots; i++)
		if (is_callback_slot_type(v->slots[i].type))
			mask |= 1u << i;
	if (mask == 0)
		return 0;
	for (i = 0; i < 32u; i++)
		if ((mask & (1u << i)) != 0) {
			*param_out = i;
			return 1;
		}
	return 0;
}

void cfm_m68k_set_imports(struct cfm_m68k *m, const struct cfm_m68k_import_table *table)
{
	m->extra_imports = table;
}

enum cfm_m68k_stub_status cfm_m68k_alloc_stub(struct cfm_m68k *m, const char *library, const char *symbol,
	uint32_t target, const struct cfm_bridge_routine *routine, uint32_t *stub_out)
{
	struct cfm_m68k_marshal_view v;
	uint32_t cb_param = 0;
	size_t i, max_stubs;
	char *lib_copy, *sym_copy;

	if (m == NULL || library == NULL || symbol == NULL || stub_out == NULL)
		return CFM_M68K_STUB_UNKNOWN;
	if (m->hooks.serve != NULL)
		return CFM_M68K_STUB_HOOKED;
	for (i = 0; i < m->nimport_stubs; i++) {
		const struct cfm_m68k_stub_entry *e = &m->import_stubs[i];
		if (e->target == target && e->routine == routine
			&& strcmp(e->library, library) == 0 && strcmp(e->symbol, symbol) == 0) {
			*stub_out = m->stubs + 2u * e->stub_index;
			return CFM_M68K_STUB_OK;
		}
	}
	memset(&v, 0, sizeof v);
	if (!lookup_marshal(m, library, symbol, &v) || !validate_marshal(&v, routine))
		return CFM_M68K_STUB_UNKNOWN;
	if (find_callback_param(&v, &cb_param)) {
		*stub_out = cb_param;
		return CFM_M68K_STUB_CALLBACK;
	}
	max_stubs = (size_t)(m->nstubs - CFM_M68K_FIRST_NATIVE);
	if (m->nimport_stubs >= max_stubs)
		return CFM_M68K_STUB_MEMORY;
	if (m->nimport_stubs == m->cap_import_stubs) {
		size_t next = m->cap_import_stubs == 0 ? 16u : m->cap_import_stubs * 2u;
		struct cfm_m68k_stub_entry *grown;

		if (next > max_stubs)
			next = max_stubs;
		grown = realloc(m->import_stubs, next * sizeof grown[0]);
		if (grown == NULL)
			return CFM_M68K_STUB_MEMORY;
		m->import_stubs = grown;
		m->cap_import_stubs = next;
	}
	lib_copy = dup_str(library);
	sym_copy = dup_str(symbol);
	if (lib_copy == NULL || sym_copy == NULL) {
		free(lib_copy);
		free(sym_copy);
		return CFM_M68K_STUB_MEMORY;
	}
	i = m->nimport_stubs++;
	m->import_stubs[i].stub_index = CFM_M68K_FIRST_NATIVE + (uint32_t)i;
	m->import_stubs[i].target = target;
	m->import_stubs[i].routine = routine;
	m->import_stubs[i].library = lib_copy;
	m->import_stubs[i].symbol = sym_copy;
	m->import_stubs[i].marshal = v;
	*stub_out = m->stubs + 2u * m->import_stubs[i].stub_index;
	return CFM_M68K_STUB_OK;
}

const struct cfm_m68k_stub_entry *cfm_m68k_find_stub(const struct cfm_m68k *m, uint32_t stub_id)
{
	uint32_t idx;

	if (stub_id < CFM_M68K_FIRST_NATIVE)
		return NULL;
	idx = stub_id - CFM_M68K_FIRST_NATIVE;
	if (idx >= m->nimport_stubs)
		return NULL;
	return &m->import_stubs[idx];
}

void cfm_m68k_free_stubs(struct cfm_m68k *m)
{
	size_t i;

	for (i = 0; i < m->nimport_stubs; i++) {
		free(m->import_stubs[i].library);
		free(m->import_stubs[i].symbol);
	}
	free(m->import_stubs);
	m->import_stubs = NULL;
	m->nimport_stubs = 0;
	m->cap_import_stubs = 0;
}
