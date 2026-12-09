/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_glue.h"

#include <string.h>

const struct classic_glue *classic_glue_find(uint16_t trap_word)
{
	size_t i;

	for (i = 0; i < classic_glue_count; i++)
		if (((trap_word ^ classic_glue_table[i].word) & classic_glue_table[i].mask) == 0)
			return &classic_glue_table[i];
	return NULL;
}

const struct classic_glue *classic_glue_find24(uint16_t trap_word)
{
	size_t i;

	for (i = 0; i < classic_glue_count24; i++)
		if (((trap_word ^ classic_glue_table24[i].word) & classic_glue_table24[i].mask) == 0)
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
