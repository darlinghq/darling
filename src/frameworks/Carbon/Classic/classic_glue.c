/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_glue.h"

#include <stdlib.h>
#include <string.h>

const struct classic_glue *classic_glue_find(uint16_t trap_word)
{
	size_t i;

	for (i = 0; i < classic_glue_count; i++)
		if (classic_glue_table[i].sel_loc == 0 && ((trap_word ^ classic_glue_table[i].word) & classic_glue_table[i].mask) == 0)
			return &classic_glue_table[i];
	return NULL;
}

const struct classic_glue *classic_glue_find_selector(const struct classic_glue_env *env, uint16_t trap_word, uint32_t d0, uint32_t args_at,
	int table24)
{
	const struct classic_glue *t = table24 ? classic_glue_table24 : classic_glue_table;
	size_t i, n = table24 ? classic_glue_count24 : classic_glue_count;

	for (i = 0; i < n; i++) {
		uint32_t sel;

		if (t[i].sel_loc == 0 || ((trap_word ^ t[i].word) & t[i].mask) != 0)
			continue;
		if (t[i].sel_loc <= 3)
			sel = d0;
		else if (t[i].sel_loc == 4)
			sel = classic_get16(cg_host(env, args_at));
		else
			sel = classic_get32(cg_host(env, args_at));
		if ((sel & t[i].sel_mask) == t[i].selector)
			return &t[i];
	}
	return NULL;
}

const struct classic_glue *classic_glue_find24(uint16_t trap_word)
{
	size_t i;

	for (i = 0; i < classic_glue_count24; i++)
		if (classic_glue_table24[i].sel_loc == 0 && ((trap_word ^ classic_glue_table24[i].word) & classic_glue_table24[i].mask) == 0)
			return &classic_glue_table24[i];
	return NULL;
}

void classic_glue_serve(const struct classic_glue *g, const struct classic_glue_env *env, uint32_t d[8], uint32_t a[8], uint32_t args_at,
	uint32_t *popped)
{
	struct classic_regs r;
	unsigned i;

	memset(&r, 0, sizeof r);
	for (i = 0; i < 8; i++) {
		cg_set_d(&r, i, d[i]);
		cg_set_a(&r, i, a[i]);
	}
	/* the glue pops its return address as RTS does: the stack pointer it sees is the one of a call, with that address on top, which is
	   the word below the parameters */
	cg_set_a(&r, 7, args_at - 4u);
	g->fn(env, &r);
	for (i = 0; i < 8; i++) {
		d[i] = cg_d(&r, i);
		a[i] = i == 7 ? a[7] : cg_a(&r, i);
	}
	*popped = cg_a(&r, 7) - args_at;
}

/* ---- windows in the application's storage ---- */

/* The WindowRecord of Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record": a GrafPort and the fields after it. */
enum { WINDOW_RECORD = 156, FIRST_ALIASES = 16, RECORD_WINDOW_KIND = 108, RECORD_NEXT_WINDOW = 144, RECORD_REF_CON = 152 };

/* kind and ref_con are what the storage held when it was last copied from the window: a different value now is the application's write */
static struct alias { void *storage, *window; uint16_t kind; uint32_t ref_con; } *aliases;
static unsigned alias_capacity;
static const struct classic_alias_ops *alias_ops;
unsigned classic_alias_count;

/* The storage of the window that Darling's window says is behind it, so that a program that walks nextWindow meets the pointers it keeps */
static void map_next_window(struct alias *a)
{
	uint8_t *next_at = (uint8_t *)a->storage + RECORD_NEXT_WINDOW;
	void *storage = classic_alias_storage((void *)(uintptr_t)classic_get32(next_at));

	if (storage)
		classic_put32(next_at, (uint32_t)(uintptr_t)storage);
}

static void copy_record(struct alias *a)
{
	memcpy(a->storage, a->window, WINDOW_RECORD);
	map_next_window(a);
	a->kind = classic_get16((const uint8_t *)a->storage + RECORD_WINDOW_KIND);
	a->ref_con = classic_get32((const uint8_t *)a->storage + RECORD_REF_CON);
}

void classic_alias_set_ops(const struct classic_alias_ops *ops)
{
	alias_ops = ops;
}

/* An entry is stale when the application gives its storage a new window (it reused the storage), or when its window address is made
   again (the window was disposed of without a call that forgets it): the old entry would map the storage, or the window, to the wrong one. */
static void drop_stale(void *storage, void *window)
{
	unsigned i = 0;

	while (i < classic_alias_count) {
		if (aliases[i].storage == storage || aliases[i].window == window)
			aliases[i] = aliases[--classic_alias_count];
		else
			i++;
	}
}

void *classic_alias_add(void *storage, void *window)
{
	if (!storage || !window)
		return window;
	drop_stale(storage, window);
	if (classic_alias_count == alias_capacity) {
		unsigned capacity = alias_capacity ? alias_capacity * 2 : FIRST_ALIASES;
		struct alias *grown = realloc(aliases, capacity * sizeof *grown);

		if (!grown)
			return NULL;
		aliases = grown;
		alias_capacity = capacity;
	}
	aliases[classic_alias_count].storage = storage;
	aliases[classic_alias_count].window = window;
	copy_record(&aliases[classic_alias_count++]);
	return storage;
}

void classic_alias_remove(void *window)
{
	unsigned i;

	for (i = 0; i < classic_alias_count; i++) {
		if (aliases[i].window == window) {
			aliases[i] = aliases[--classic_alias_count];
			return;
		}
	}
}

void *classic_alias_window(const void *storage)
{
	unsigned i;

	for (i = 0; i < classic_alias_count; i++)
		if (aliases[i].storage == storage)
			return aliases[i].window;
	return NULL;
}

void *classic_alias_storage(const void *window)
{
	unsigned i;

	for (i = 0; i < classic_alias_count; i++)
		if (aliases[i].window == window)
			return aliases[i].storage;
	return NULL;
}

void classic_alias_sync(void)
{
	unsigned i;

	for (i = 0; i < classic_alias_count; i++)
		copy_record(&aliases[i]);
}

void classic_alias_before(void)
{
	unsigned i;

	for (i = 0; alias_ops && i < classic_alias_count; i++) {
		struct alias *a = &aliases[i];
		uint16_t kind = classic_get16((const uint8_t *)a->storage + RECORD_WINDOW_KIND);
		uint32_t ref_con = classic_get32((const uint8_t *)a->storage + RECORD_REF_CON);

		if (kind != a->kind)
			alias_ops->set_window_kind(a->window, (int16_t)kind);
		if (ref_con != a->ref_con)
			alias_ops->set_ref_con(a->window, (int32_t)ref_con);
		a->kind = kind;
		a->ref_con = ref_con;
	}
}
