/* SPDX-License-Identifier: GPL-3.0-only */
/* The blocks the classic Memory Manager knows (classic_mem.h): an open-addressing hash table keyed by the block address (the
   top bits of a 64-bit multiplicative hash, which spreads page-aligned addresses too), so that Dispose and SetHandleSize find
   their block without a scan. Deletion shifts the entries behind it back, so no probe sequence is broken and there are no
   tombstones. A table that cannot grow aborts with a message: losing the record of a block that exists would leak the
   partition. */
#ifndef CLASSIC_BLOCKS_H
#define CLASSIC_BLOCKS_H

#include <stddef.h>
#include <stdint.h>

/* A block the layer knows: the memory the 68k asked for, or a Carbon handle the 68k grew. base is the part of size that is
   not charged (a grown handle's original size); sys marks a block of the system zone, never charged. */
struct classic_mem_block {
	void *block;  /* NULL marks an empty slot */
	int32_t size, base;
	uint8_t sys;
};

struct classic_blocks {
	struct classic_mem_block *table;
	size_t slots, count;  /* slots is 1 << bits, or 0 for no table yet */
	unsigned bits;
};

/* The entry for block, or NULL. The pointer is good until the next insert. */
struct classic_mem_block *classic_blocks_find(struct classic_blocks *m, const void *block);
/* Adds b (b.block not NULL, not already there). */
void classic_blocks_insert(struct classic_blocks *m, struct classic_mem_block b);
/* Removes the entry that classic_blocks_find returned. */
void classic_blocks_erase(struct classic_blocks *m, struct classic_mem_block *b);
void classic_blocks_free(struct classic_blocks *m);

#endif
