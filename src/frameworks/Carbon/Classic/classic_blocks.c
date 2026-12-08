/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>

#include "classic_blocks.h"

static size_t home(const struct classic_blocks *m, const void *block)
{
	return (size_t)(((uint64_t)(uintptr_t)block * 0x9E3779B97F4A7C15ull) >> (64 - m->bits));
}

struct classic_mem_block *classic_blocks_find(struct classic_blocks *m, const void *block)
{
	size_t i;

	if (!m->slots)
		return NULL;
	for (i = home(m, block); m->table[i].block; i = (i + 1) & (m->slots - 1))
		if (m->table[i].block == block)
			return &m->table[i];
	return NULL;
}

void classic_blocks_insert(struct classic_blocks *m, struct classic_mem_block b)
{
	size_t i;

	if ((m->count + 1) * 2 > m->slots) {
		struct classic_mem_block *old = m->table;
		size_t n = m->slots, k;

		m->bits = n ? m->bits + 1 : 6;
		m->slots = (size_t)1 << m->bits;
		m->table = calloc(m->slots, sizeof *m->table);
		if (!m->table) {
			fputs("classic: out of memory for the heap's block table\n", stderr);
			abort();  /* losing the record of a block that exists would leak the partition */
		}
		for (k = 0; k < n; k++)
			if (old[k].block) {
				for (i = home(m, old[k].block); m->table[i].block; i = (i + 1) & (m->slots - 1))
					;
				m->table[i] = old[k];
			}
		free(old);
	}
	for (i = home(m, b.block); m->table[i].block; i = (i + 1) & (m->slots - 1))
		;
	m->table[i] = b;
	m->count++;
}

/* Backward-shift deletion keeps every probe sequence unbroken. */
void classic_blocks_erase(struct classic_blocks *m, struct classic_mem_block *b)
{
	size_t mask = m->slots - 1, i = (size_t)(b - m->table), j = i;

	for (;;) {
		size_t k;

		j = (j + 1) & mask;
		if (!m->table[j].block)
			break;
		k = home(m, m->table[j].block);
		if (i <= j ? (i < k && k <= j) : (i < k || k <= j))
			continue;
		m->table[i] = m->table[j];
		i = j;
	}
	m->table[i].block = NULL;
	m->count--;
}

void classic_blocks_free(struct classic_blocks *m)
{
	free(m->table);
	*m = (struct classic_blocks){ 0 };
}
