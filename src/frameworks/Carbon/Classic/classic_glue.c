/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_glue.h"

const struct classic_glue *classic_glue_find(uint16_t trap_word)
{
	size_t i;

	for (i = 0; i < classic_glue_count; i++)
		if (((trap_word ^ classic_glue_table[i].word) & classic_glue_table[i].mask) == 0)
			return &classic_glue_table[i];
	return NULL;
}
