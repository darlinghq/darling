/* SPDX-License-Identifier: GPL-3.0-only */
/* The table of heap blocks (plan task M3s): find, insert and erase over a table that grows, with erasures in the middle of
   probe chains. */
/* The .c file itself is included, to see the table: the longest distance an entry sits from its home slot. */
#include "classic_blocks.c"
#include "classic_test.h"

#define N 2000

/* N distinct addresses from a pseudo-random sequence: addresses in arithmetic progression would spread over the table and
   never collide, and the point is erasing from the middle of a probe chain. They are keys only, never dereferenced. */
static uint8_t *key[N];

static void make_keys(void)
{
	static uint8_t seen[1 << 20];
	uint32_t x = 12345;
	int i;

	for (i = 0; i < N;) {
		uint32_t slot;

		x = x * 1103515245u + 12345u;
		slot = (x >> 8) & ((1u << 20) - 1);
		if (!seen[slot]) {
			seen[slot] = 1;
			key[i++] = (uint8_t *)(uintptr_t)(0x100000u + slot * 8u);
		}
	}
}

/* How far the entries of the table lie from the slot their address hashes to, at most. */
static size_t longest_probe(const struct classic_blocks *t)
{
	size_t i, worst = 0;

	for (i = 0; i < t->slots; i++)
		if (t->table[i].block) {
			size_t d = (i - home(t, t->table[i].block)) & (t->slots - 1);

			if (d > worst)
				worst = d;
		}
	return worst;
}

/* A key of the table `t` (64 slots) whose home slot is h, the n-th one found. */
static void *key_homed_at(const struct classic_blocks *t, size_t h, int n)
{
	uintptr_t a;

	for (a = 0x1000; ; a += 8)
		if (home(t, (void *)a) == h && n-- == 0)
			return (void *)a;
}

int main(void)
{
	struct classic_blocks t = { 0 };
	int i;

	make_keys();
	CHECK("an empty table finds nothing", classic_blocks_find(&t, key[0]) == NULL && t.count == 0);
	for (i = 0; i < N; i++)
		classic_blocks_insert(&t, (struct classic_mem_block){ key[i], i, i / 2, (uint8_t)(i & 1) });
	CHECK("every block is counted", t.count == N && t.slots >= 2 * N);
	for (i = 0; i < N; i++) {
		struct classic_mem_block *b = classic_blocks_find(&t, key[i]);

		CHECK("a block is found with its fields", b && b->size == i && b->base == i / 2 && b->sys == (i & 1));
	}
	CHECK("an address that was never inserted is not found", classic_blocks_find(&t, key[0] + 1) == NULL);
	for (i = 0; i < N; i += 3)
		classic_blocks_erase(&t, classic_blocks_find(&t, key[i]));
	for (i = 0; i < N; i++)
		CHECK("after erasing every third block, the others are found and the third ones are not",
			(classic_blocks_find(&t, key[i]) != NULL) == (i % 3 != 0));
	CHECK("the count follows the erasures", t.count == N - (N + 2) / 3);
	for (i = 0; i < N; i++)
		if (i % 3 != 0)
			classic_blocks_erase(&t, classic_blocks_find(&t, key[i]));
	CHECK("erasing the rest empties the table", t.count == 0 && classic_blocks_find(&t, key[1]) == NULL);
	classic_blocks_free(&t);

	/* A cluster that wraps past slot 0: X (home 62), Y and Z (home 63, Z lands in slot 0), W (home 0, lands in slot 1). Erasing X
	   must leave Y and Z where their probes find them, and erasing Y must pull Z back into 63. */
	{
		struct classic_blocks small = { .bits = 6, .slots = 64 };
		void *x = key_homed_at(&small, 62, 0), *y = key_homed_at(&small, 63, 0), *z = key_homed_at(&small, 63, 1), *w = key_homed_at(&small, 0, 0);

		classic_blocks_insert(&t, (struct classic_mem_block){ x, 1, 0, 0 });
		CHECK("the small table has 64 slots", t.slots == 64 && t.bits == 6);
		classic_blocks_insert(&t, (struct classic_mem_block){ y, 2, 0, 0 });
		classic_blocks_insert(&t, (struct classic_mem_block){ z, 3, 0, 0 });
		classic_blocks_insert(&t, (struct classic_mem_block){ w, 4, 0, 0 });
		CHECK("the cluster wraps: Z is in slot 0 and W in slot 1", t.table[0].block == z && t.table[1].block == w && t.table[62].block == x);
		classic_blocks_erase(&t, classic_blocks_find(&t, x));
		CHECK("erasing X before the wrap leaves Y, Z and W findable", classic_blocks_find(&t, x) == NULL && classic_blocks_find(&t, y)
			&& classic_blocks_find(&t, z) && classic_blocks_find(&t, w) && t.table[0].block == z);
		classic_blocks_erase(&t, classic_blocks_find(&t, y));
		CHECK("erasing Y pulls Z back across the wrap", t.table[63].block == z && classic_blocks_find(&t, z) && classic_blocks_find(&t, w));
		classic_blocks_free(&t);
	}

	/* Page-aligned addresses, as malloc hands out for large blocks, must not pile into a few slots */
	for (i = 0; i < N; i++)
		classic_blocks_insert(&t, (struct classic_mem_block){ (void *)(uintptr_t)(0x555500001000u + (uintptr_t)i * 4096u), 1, 0, 0 });
	CHECK("page-aligned addresses spread over the table", t.count == N && longest_probe(&t) <= 40);
	classic_blocks_free(&t);
	for (i = 0; i < N; i++)
		classic_blocks_insert(&t, (struct classic_mem_block){ (void *)(uintptr_t)(0x555500001000u + (uintptr_t)i * 32u), 1, 0, 0 });
	CHECK("so do blocks 32 bytes apart", longest_probe(&t) <= 40);
	classic_blocks_free(&t);
	CHECK("free leaves a table that can be used again", t.table == NULL && t.slots == 0);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
