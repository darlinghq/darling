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
enum { WINDOW_RECORD = 156, FIRST_ALIASES = 16 };

static struct alias { void *storage, *window; } *aliases;
static unsigned alias_capacity;
unsigned classic_alias_count;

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
	classic_alias_count++;
	memcpy(storage, window, WINDOW_RECORD);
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
		memcpy(aliases[i].storage, aliases[i].window, WINDOW_RECORD);
}
