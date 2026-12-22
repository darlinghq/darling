/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* LNew with a list definition of the application's own: the 'LDEF' resource that theProc names (Inside Macintosh: Macintosh Toolbox Essentials,
   List Manager, "Defining Your Own List"). Darling's List Manager (HIToolbox ListManager.c) takes a list definition as a function, and makes the
   standard one for theProc 0; for any other ID the application's resource chain holds the 68k code, which a thunk here runs with the messages of the
   book (lInitMsg, lDrawMsg, lHiliteMsg, lCloseMsg) and the parameters of its Pascal procedure. The list is made by CreateCustomList with the thunk
   as its definition (kListDefUserProcType). The launcher, which links no framework, binds the environment of the 68k engine (classic_late.h). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_lists.h"

CLASSIC_LATE_VOID(_HIListStandardDefinition, (int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list),
	(message, selected, rect, cell, offset, length, list))
/* a Cell: a Point, the row first */
struct list_cell { int16_t v, h; };
CLASSIC_LATE(struct list_cell, LLastClick, (void *list), (list))
CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE_VOID(HNoPurge, (void *h), (h))
CLASSIC_LATE_VOID(HLock, (void *h), (h))
CLASSIC_LATE(void *, LNew, (void *view, void *bounds, uint32_t cell_size, int16_t proc, void *window, uint8_t draw_it, uint8_t has_grow,
	uint8_t scroll_h, uint8_t scroll_v), (view, bounds, cell_size, proc, window, draw_it, has_grow, scroll_h, scroll_v))

/* The ListDefSpec of CarbonCore's Lists.h: the kind of definition (kListDefUserProcType, 0), then the procedure */
struct list_def_spec {
	uint32_t def_type;
	void *user_proc;
};

CLASSIC_LATE(int32_t, CreateCustomList, (void *view, void *bounds, uint32_t cell_size, const struct list_def_spec *spec, void *window,
	uint8_t draw_it, uint8_t has_grow, uint8_t scroll_h, uint8_t scroll_v, void **list),
	(view, bounds, cell_size, spec, window, draw_it, has_grow, scroll_h, scroll_v, list))

enum { LDEF_TYPE = 0x4C444546, LDEF_POOL = 8, LDEF_PROC_INFO = 0xEBD80 };
/* (the procInfo of a list definition function: Pascal stack, no result, then 2-, 1-, 4-, 4-, 2-, 2- and 4-byte parameters: the message, selected,
   the cell's rectangle, the cell, dataOffset, dataLen and the list) */

static const struct classic_glue_env *ldef_env;
static uint32_t ldef_code[LDEF_POOL];  /* the 68k address of each pool entry's definition function, 0 for unused */

static void ldef_call(unsigned n, int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list)
{
	uint32_t args[7], result = 0;
	const struct classic_cb_buf buf = { 2, rect, 8, 0 };  /* the rectangle is a block the routine may change */
	const char *why;

	if (!ldef_env || !ldef_env->call68k)
		return;
	args[0] = (uint32_t)(uint16_t)message;
	args[1] = selected;
	args[2] = 0;  /* the address of the copy of the rectangle */
	args[3] = cell;
	args[4] = (uint32_t)(uint16_t)offset;
	args[5] = (uint32_t)(uint16_t)length;
	args[6] = cg_guest(ldef_env, list);
	why = ldef_env->call68k(ldef_env->call_ctx, ldef_code[n], LDEF_PROC_INFO, args, &buf, 1, &result);
	if (why)
		fprintf(stderr, "classic: the list definition function at 0x%08x did not run: %s\n", (unsigned)ldef_code[n], why);
}

#define LDEF_THUNK(n) \
	static void ldef_thunk_##n(int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list) \
	{ \
		ldef_call(n, message, selected, rect, cell, offset, length, list); \
	}
LDEF_THUNK(0) LDEF_THUNK(1) LDEF_THUNK(2) LDEF_THUNK(3) LDEF_THUNK(4) LDEF_THUNK(5) LDEF_THUNK(6) LDEF_THUNK(7)
static void *const ldef_thunks[LDEF_POOL] = { (void *)ldef_thunk_0, (void *)ldef_thunk_1, (void *)ldef_thunk_2, (void *)ldef_thunk_3,
	(void *)ldef_thunk_4, (void *)ldef_thunk_5, (void *)ldef_thunk_6, (void *)ldef_thunk_7 };

/* The thunk that runs the 'LDEF' resource id, NULL when there is none (the resource is not there, the program has 24-bit addressing, where the
   list record of Darling's List Manager is above what the code reaches, or the pool is used up) */
static void *ldef_resolve(int16_t id)
{
	void *h;
	uint32_t code;
	unsigned i;
	uint32_t handle;

	if (!ldef_env || ldef_env->addr_mask)
		return NULL;
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h) */
	if (!classic_checked_code(ldef_env, LDEF_TYPE, id, &code, &handle)) {
		/* the code stays where it is while lists use it (a locked block is neither moved nor purged) */
		if ((h = GetResource(LDEF_TYPE, id)) == NULL)
			return NULL;
		HNoPurge(h);
		HLock(h);
		code = classic_get32(h);  /* the master pointer, as the 68k code sees it */
	}
	if (code == 0)
		return NULL;
	for (i = 0; i < LDEF_POOL && ldef_code[i] != code; i++)
		;
	if (i == LDEF_POOL)
		for (i = 0; i < LDEF_POOL && ldef_code[i] != 0; i++)
			;
	if (i == LDEF_POOL)
		return NULL;
	ldef_code[i] = code;
	return ldef_thunks[i];
}

void *classic_LNew(void *view, void *bounds, uint32_t cell_size, int16_t proc, void *window, uint8_t draw_it, uint8_t has_grow,
	uint8_t scroll_h, uint8_t scroll_v)
{
	struct list_def_spec spec = { 0, NULL };
	void *list = NULL;

	if (proc == 0 || (spec.user_proc = ldef_resolve(proc)) == NULL)
		return LNew(view, bounds, cell_size, proc, window, draw_it, has_grow, scroll_h, scroll_v);
	if (CreateCustomList(view, bounds, cell_size, &spec, window, draw_it, has_grow, scroll_h, scroll_v, &list) != 0)
		return NULL;
	return list;
}

int32_t classic_LLastClick(void *list)
{
	const struct list_cell cell = LLastClick(list);

	return (int32_t)((uint32_t)(uint16_t)cell.v << 16 | (uint16_t)cell.h);
}

void classic_lists_bind(const struct classic_glue_env *env)
{
	ldef_env = env;
}

void classic_standard_ldef(int16_t message, uint8_t selected, void *rect, uint32_t cell, int16_t offset, int16_t length, void *list)
{
	_HIListStandardDefinition(message, selected, rect, cell, offset, length, list);
}
