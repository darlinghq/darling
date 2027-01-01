/* SPDX-License-Identifier: GPL-3.0-only */
/* The 24-bit application zone (classic_zone.h): blocks, master pointers with flag bytes, locking, purging, compaction and
   the errors of the Memory Manager, on a zone in a host buffer. The behaviour is the one Inside Macintosh volume II ("The
   Memory Manager") documents; the details it leaves open are the GUESS Z rows of classic_zone.h. */
#include "classic_test.h"
#include "classic_zone.h"

#include <pthread.h>
#include <stdlib.h>

#define BASE 0x00100000u
#define ZSIZE 0x4000u  /* 16 KiB: small enough to fill */

static uint8_t arena[0x10000];
static struct classic_glue_env env;
static struct classic_zone z;

static uint8_t *at(uint32_t guest) { return arena + (guest - BASE); }
static uint32_t master_word(uint32_t h) { return classic_get32(at(h)); }

static void fresh_mode(uint32_t addr_mask)
{
	classic_zone_free(&z);
	memset(arena, 0, sizeof arena);
	env = (struct classic_glue_env){ .base = arena - BASE, .lowmem = 0, .addr_mask = addr_mask };
	CHECK("the zone initialises", classic_zone_init(&z, &env, BASE, sizeof arena, ZSIZE));
}

static void fresh(void) { fresh_mode(0x00FFFFFFu); }  /* 24-bit addressing */

#define HEAD 8u  /* the block header of a 24-bit zone; 12 bytes in a 32-bit one (Inside Macintosh: Memory, "Block Headers") */

/* Walks the zone by its block headers, as the Memory Manager of the book does: physical size to physical size, from the first block to the
   end of the zone. 1 if the headers lead exactly there and every block's type, size correction and last long word are those of the book. */
static int walk(void)
{
	const int wide = env.addr_mask == 0;
	const uint32_t head = wide ? 12 : 8, record = z.record != 0 ? z.record : z.base, end = z.base + z.size;
	uint32_t p = z.base;
	size_t n = 0;

	while (p < end) {
		const uint8_t *h = at(p);
		uint32_t physical = wide ? classic_get32(h + 4) : classic_get32(h) & 0x00FFFFFFu, last = classic_get32(h + head - 4);
		uint32_t correction = wide ? h[3] : h[0] & 0x0Fu, contents = p + head;
		unsigned type = h[0] >> 6;

		if (physical < 12 || (physical & 3u) != 0 || physical > end - p || n >= z.count || (wide && (h[0] & 0x3Fu) != 0))
			return 0;
		if (type == 1 && (last != record || classic_zone_ptr_size(&z, contents) != (int32_t)(physical - head - correction)))
			return 0;
		if (type == 2 && (classic_zone_deref(&z, record + last) != contents || classic_zone_recover_handle(&z, contents) != record + last
			|| classic_zone_handle_size(&z, record + last) != (int32_t)(physical - head - correction)
			|| (wide && h[1] != classic_zone_get_state(&z, record + last))))
			return 0;
		if (type == 3)
			return 0;
		p += physical;
		n++;
	}
	return p == end && n == z.count;
}

/* Many calls on blocks of many sizes: after each one the headers lead through the zone, and no block lost its bytes */
static int churn(uint32_t addr_mask)
{
	enum { N = 40 };
	uint32_t block[N] = { 0 }, rnd = 12345;
	uint8_t handle[N] = { 0 }, mark[N] = { 0 };
	int32_t size[N] = { 0 };
	int step, bad = 0;

	fresh_mode(addr_mask);
	classic_zone_set_record(&z, classic_zone_new_ptr(&z, 64, 1));
	for (step = 0; step < 20000 && !bad; step++) {
		unsigned i, op;
		int32_t want, k;

		rnd = rnd * 1103515245u + 12345u;
		i = (rnd >> 16) % N;
		op = (rnd >> 8) % 10;
		want = (int32_t)((rnd >> 20) % 700);
		if (block[i] == 0) {
			handle[i] = (uint8_t)((rnd >> 12) & 1);
			block[i] = !handle[i] ? (op == 0 ? classic_zone_new_ptr_high(&z, want) : classic_zone_new_ptr(&z, want, 0))
				: op == 0 ? classic_zone_new_pinned_handle(&z, want) : classic_zone_new_handle(&z, want, 0);
			size[i] = want;
		} else if (op < 3) {
			if (handle[i])
				classic_zone_dispose_handle(&z, block[i]);
			else
				classic_zone_dispose_ptr(&z, block[i]);
			block[i] = 0;
		} else if (op < 6) {
			if (handle[i])
				classic_zone_set_handle_size(&z, block[i], want);
			else
				classic_zone_set_ptr_size(&z, block[i], want);
			if (z.err == 0)
				size[i] = want;
		} else if (handle[i]) {
			if (op == 6)
				classic_zone_set_flags(&z, block[i], CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
			else if (op < 9)
				classic_zone_set_flags(&z, block[i], CLASSIC_FLAG_LOCKED, 0);
			else
				classic_zone_move_hhi(&z, block[i]);
		} else if (op == 9) {
			classic_zone_compact(&z, ZSIZE);
		}
		if (block[i] != 0) {
			mark[i] = (uint8_t)(step | 1);
			memset(at(handle[i] ? classic_zone_deref(&z, block[i]) : block[i]), mark[i], (size_t)size[i]);
		}
		bad = !walk();
		for (i = 0; i < N && !bad; i++) {
			const uint8_t *p = block[i] != 0 ? at(handle[i] ? classic_zone_deref(&z, block[i]) : block[i]) : NULL;

			for (k = 0; p != NULL && k < size[i]; k++)
				bad |= p[k] != mark[i];
		}
	}
	if (bad)
		printf("step %d\n", step);
	return !bad;
}

/* Calls that the program makes no write between, and writes after many of them: a block of master pointers is read through only when it
   was written, so both a block that was and one that was not must come out as the Memory Manager documents. 70 handles need a second
   block of master pointers. */
static void quiet_calls(uint32_t addr_mask)
{
	enum { N = 70 };
	uint32_t h[N], first, last, moved_from;
	int i, k, good = 1;

	fresh_mode(addr_mask);
	first = classic_zone_new_handle(&z, 100, 0);
	for (i = 0; i < N; i++)
		h[i] = classic_zone_new_handle(&z, 8, 0);
	last = h[N - 1];
	classic_zone_set_flags(&z, h[1], CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
	classic_zone_set_flags(&z, last, CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
	for (k = 0; k < 3; k++) {
		classic_zone_publish(&z);
		if (addr_mask != 0)
			good = good && (master_word(h[1]) >> 24) == CLASSIC_FLAG_PURGEABLE && (master_word(last) >> 24) == CLASSIC_FLAG_PURGEABLE;
		classic_zone_absorb(&z);
		good = good && master_word(h[1]) == classic_zone_deref(&z, h[1]) && master_word(last) == classic_zone_deref(&z, last)
			&& classic_zone_get_state(&z, h[1]) == CLASSIC_FLAG_PURGEABLE && classic_zone_get_state(&z, last) == CLASSIC_FLAG_PURGEABLE;
	}
	CHECK("calls with nothing written keep the flags and the addresses", good);
	classic_zone_publish(&z);
	if (addr_mask != 0) {
		at(last)[0] = CLASSIC_FLAG_LOCKED;  /* a store of the whole byte: locked, no longer purgeable */
		classic_zone_absorb(&z);
		CHECK("a flag byte stored after quiet calls is the handle's flags", classic_zone_get_state(&z, last) == CLASSIC_FLAG_LOCKED
			&& classic_zone_get_state(&z, h[1]) == CLASSIC_FLAG_PURGEABLE && master_word(last) == classic_zone_deref(&z, last));
		classic_zone_publish(&z);
		classic_zone_absorb(&z);
		classic_zone_publish(&z);
		at(first)[0] = CLASSIC_FLAG_LOCKED;
		classic_zone_absorb(&z);
		CHECK("in the first block too", classic_zone_get_state(&z, first) == CLASSIC_FLAG_LOCKED);
		/* the lock the program stored holds through a compaction */
		classic_zone_dispose_handle(&z, h[0]);
		moved_from = classic_zone_deref(&z, last);
		classic_zone_compact(&z, ZSIZE);
		CHECK("a handle locked by a store does not move", classic_zone_deref(&z, last) == moved_from);
		classic_zone_publish(&z);
		CHECK("and is published with its flag", (master_word(last) >> 24) == CLASSIC_FLAG_LOCKED);
		at(last)[0] = 0;
		at(first)[0] = 0;
		classic_zone_absorb(&z);
		CHECK("cleared by a store", classic_zone_get_state(&z, last) == 0 && classic_zone_get_state(&z, first) == 0);
	} else {
		classic_put32(at(last), 0x12345678u);
		classic_zone_absorb(&z);
		CHECK("32-bit: a master pointer overwritten after quiet calls is the address again",
			master_word(last) == classic_zone_deref(&z, last));
	}
	classic_zone_free(&z);
}

/* Blocks of many sizes made, disposed of, resized and locked at random: the blocks that are moved out of the way of a locked block
   that grows end up with headers that still lead through the zone */
static int grow_locked(uint32_t seed)
{
	uint32_t h[16] = { 0 }, r = seed * 7919u;
	int step;

	fresh();
	for (step = 0; step < 4000; step++) {
		r = r * 1103515245u + 12345u;
		const unsigned i = (r >> 16) % 16u;
		const int32_t n = (int32_t)((r >> 8) % 300u);

		if (h[i] == 0) {
			h[i] = classic_zone_new_handle(&z, n, 0);
		} else if ((r & 3u) == 0) {
			classic_zone_dispose_handle(&z, h[i]);
			h[i] = 0;
		} else if ((r & 3u) == 1) {
			classic_zone_set_handle_size(&z, h[i], n);
		} else {
			classic_zone_set_flags(&z, h[i], CLASSIC_FLAG_LOCKED, (r & 4u) != 0 ? CLASSIC_FLAG_LOCKED : 0);
		}
		if (!walk())
			return 0;
	}
	return 1;
}

/* The lock under the zone does not nest, so the zone counts: a holder takes it again and holds it until its last release */
static int nested_lock(void)
{
	struct classic_zone_lock outer = classic_zone_lock(&z), inner = classic_zone_lock(&z);
	int held = classic_zone_held_here();

	classic_zone_unlock(&inner);
	held = held && classic_zone_held_here();
	classic_zone_unlock(&outer);
	return held && !classic_zone_held_here();
}

/* What a program's thread and a sound callback's do at once: the Memory Manager calls of a trap, which runs without the engine's lock.
   Each works on handles of its own and counts the answers that are not its own. */
static void *memory_calls(void *arg)
{
	uint32_t h[8] = { 0 }, seed = (uint32_t)(uintptr_t)arg;
	int32_t size[8] = { 0 };
	uintptr_t wrong = 0;
	int step;

	for (step = 0; step < 200000 && wrong == 0; step++) {
		seed = seed * 1103515245u + 12345u;
		const unsigned i = (seed >> 16) % 8u;
		const int32_t n = (int32_t)((seed >> 8) % 300u);

		if (h[i] == 0) {
			h[i] = classic_zone_new_handle(&z, n, 0);
			size[i] = n;
		} else if ((seed & 3u) == 0) {
			classic_zone_dispose_handle(&z, h[i]);
			h[i] = 0;
		} else if ((seed & 3u) == 1) {
			classic_zone_set_handle_size(&z, h[i], n);
			if (classic_zone_handle_size(&z, h[i]) == n)
				size[i] = n;
		} else if ((seed & 3u) == 2) {
			classic_zone_set_flags(&z, h[i], CLASSIC_FLAG_LOCKED, (seed & 4u) ? CLASSIC_FLAG_LOCKED : 0);
		} else {
			wrong += classic_zone_handle_size(&z, h[i]) != size[i];
		}
	}
	return (void *)wrong;
}

static int two_threads(void)
{
	pthread_t a, b;
	void *wrong_a = NULL, *wrong_b = NULL;

	fresh();
	if (pthread_create(&a, NULL, memory_calls, (void *)1) || pthread_create(&b, NULL, memory_calls, (void *)2))
		return 0;
	pthread_join(a, &wrong_a);
	pthread_join(b, &wrong_b);
	classic_zone_publish(&z);
	return wrong_a == NULL && wrong_b == NULL && walk();
}

/* The program sets and clears flag bits in its master pointers itself, whatever the zone is doing at the time */
static int flags_of_both(void)
{
	uint32_t h, wall;
	int ok;

	fresh();
	h = classic_zone_new_handle(&z, 40, 0);
	classic_zone_publish(&z);
	at(h)[0] |= CLASSIC_FLAG_PURGEABLE;  /* the program's BSET */
	classic_zone_publish(&z);  /* with nothing absorbed since the last one */
	ok = (master_word(h) >> 24) == CLASSIC_FLAG_PURGEABLE;
	classic_zone_set_flags(&z, h, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);  /* a framework's HLock */
	at(h)[0] |= CLASSIC_FLAG_RESOURCE;
	classic_zone_absorb(&z);
	ok &= classic_zone_get_state(&z, h) == (CLASSIC_FLAG_LOCKED | CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_RESOURCE);
	classic_zone_set_state(&z, h, 0);
	classic_zone_publish(&z);
	wall = classic_zone_new_ptr(&z, 4, 0);  /* the block has to move to grow */
	at(h)[0] |= CLASSIC_FLAG_PURGEABLE;
	classic_zone_set_handle_size(&z, h, 400);
	ok &= wall != 0 && z.err == 0 && master_word(h) == ((uint32_t)CLASSIC_FLAG_PURGEABLE << 24 | classic_zone_deref(&z, h));
	return ok;
}

static struct {
	int calls;
} warned;

static uint32_t due(void *ctx, uint32_t master)
{
	warned.calls++;
	return master == *(const uint32_t *)ctx ? 7u : 0;
}

static int purge_warnings(void)
{
	struct classic_zone_warning *w;
	uint32_t h, other;
	int ok;

	fresh();
	h = classic_zone_new_handle(&z, 100, 0);
	other = classic_zone_new_handle(&z, 60, 0);
	memset(at(classic_zone_deref(&z, h)), 0x5A, 100);
	classic_zone_set_flags(&z, h, CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
	classic_zone_set_flags(&z, other, CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
	z.purge_due = due;
	z.purge_ctx = &h;
	memset(&warned, 0, sizeof warned);
	ok = !classic_zone_warnings_pending();
	classic_zone_purge(&z, ZSIZE);
	ok &= classic_zone_deref(&z, h) == 0 && classic_zone_deref(&z, other) == 0 && warned.calls == 2 && classic_zone_warnings_pending();
	w = classic_zone_take_warning();
	ok &= w != NULL && w->master == h && w->token == 7 && w->size == 100 && w->bytes[0] == 0x5A && w->bytes[99] == 0x5A;
	free(w);
	ok &= classic_zone_take_warning() == NULL && !classic_zone_warnings_pending() && walk();
	return ok;
}

int main(void)
{
	uint32_t h1, h2, h3, p1, p2, big[256];
	uint32_t before;
	int i;

	fresh();
	CHECK("a zone in a region smaller than itself is refused", !classic_zone_init(&z, &env, BASE, 0x1000, 0x2000));
	fresh();
	CHECK("a whole zone is free at the start", classic_zone_free_mem(&z) == (int32_t)(ZSIZE - HEAD));

	/* blocks and sizes */
	p1 = classic_zone_new_ptr(&z, 100, 1);
	CHECK("NewPtr gives an address in the zone", p1 >= BASE && p1 < BASE + ZSIZE && z.err == 0);
	CHECK("NewPtrClear clears", at(p1)[0] == 0 && at(p1)[99] == 0);
	CHECK("GetPtrSize is the size asked for", classic_zone_ptr_size(&z, p1) == 100);
	h1 = classic_zone_new_handle(&z, 50, 0);
	CHECK("NewHandle gives a master pointer in the zone", h1 >= BASE && h1 < BASE + ZSIZE && z.err == 0);
	CHECK("the master pointer in guest memory holds the block's address at once, for the host", master_word(h1) == classic_zone_deref(&z, h1));
	CHECK("the master pointer holds the block's address once published", (classic_zone_publish(&z), (master_word(h1) & 0x00FFFFFFu) == classic_zone_deref(&z, h1)));
	classic_zone_absorb(&z);
	CHECK("the block is in the zone", classic_zone_deref(&z, h1) >= BASE && classic_zone_deref(&z, h1) < BASE + ZSIZE);
	CHECK("GetHandleSize", classic_zone_handle_size(&z, h1) == 50);
	CHECK("a zero-length handle is valid", (h2 = classic_zone_new_handle(&z, 0, 0)) != 0 && classic_zone_handle_size(&z, h2) == 0);
	CHECK("negative sizes are memFullErr (a huge unsigned size)", classic_zone_new_handle(&z, -1, 0) == 0 && z.err == CLASSIC_ERR_MEMFULL
		&& classic_zone_new_ptr(&z, -5, 0) == 0 && z.err == CLASSIC_ERR_MEMFULL);
	CHECK("more than the zone holds is memFullErr", classic_zone_new_ptr(&z, ZSIZE, 0) == 0 && z.err == CLASSIC_ERR_MEMFULL);
	CHECK("a handle that is not a master pointer is memWZErr", classic_zone_handle_size(&z, BASE + 0x2000 + 2) == -1 && z.err == CLASSIC_ERR_MEMWZ);
	CHECK("NIL is nilHandleErr", classic_zone_get_state(&z, 0) == -1 && z.err == CLASSIC_ERR_NILHANDLE);

	/* flags: the master pointer's high byte */
	classic_zone_set_state(&z, h1, 0xE0);
	classic_zone_publish(&z);
	CHECK("a published master pointer has the flag byte in its high byte", (master_word(h1) >> 24) == 0xE0
		&& (master_word(h1) & 0x00FFFFFFu) == classic_zone_deref(&z, h1));
	classic_zone_absorb(&z);
	CHECK("an absorbed master pointer is the plain address", master_word(h1) == classic_zone_deref(&z, h1));
	classic_zone_set_state(&z, h1, 0);
	classic_zone_publish(&z);
	CHECK("no flags, no high byte", (master_word(h1) >> 24) == 0);
	/* BSET #6,(A0): the 68K sets the purgeable bit in the master pointer; BSET #7: locked; BCLR #7 */
	arena[h1 - BASE] |= 0x40;
	classic_zone_absorb(&z);
	CHECK("a bit the program set in the master pointer is the handle's flag", classic_zone_get_state(&z, h1) == 0x40);
	classic_zone_publish(&z);
	arena[h1 - BASE] |= 0x80;
	classic_zone_absorb(&z);
	CHECK("BSET of the lock bit", classic_zone_get_state(&z, h1) == 0xC0);
	classic_zone_publish(&z);
	arena[h1 - BASE] &= (uint8_t)~0x80;
	classic_zone_absorb(&z);
	CHECK("BCLR of the lock bit", classic_zone_get_state(&z, h1) == 0x40);
	classic_zone_set_flags(&z, h1, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
	CHECK("HLock sets bit 7 and keeps the rest", classic_zone_get_state(&z, h1) == 0xC0);
	/* a call into the Toolbox absorbs the master pointers (classic_mirror.c), and code it runs may absorb them again (classic_launch.c,
	   the segment loader): the second reading finds plain addresses and must leave the flags as they are */
	classic_zone_absorb(&z);
	CHECK("absorbing master pointers that are not published keeps the flags", classic_zone_get_state(&z, h1) == 0xC0);
	classic_zone_set_flags(&z, h1, CLASSIC_FLAG_LOCKED, 0);
	classic_zone_set_flags(&z, h1, CLASSIC_FLAG_PURGEABLE, 0);
	CHECK("HNoPurge clears bit 6", classic_zone_get_state(&z, h1) == 0);

	/* compaction slides unlocked relocatable blocks down and leaves locked ones */
	fresh();
	h1 = classic_zone_new_handle(&z, 1000, 0);
	h2 = classic_zone_new_handle(&z, 1000, 0);
	h3 = classic_zone_new_handle(&z, 1000, 0);
	memset(at(classic_zone_deref(&z, h2)), 0xA2, 1000);
	memset(at(classic_zone_deref(&z, h3)), 0xA3, 1000);
	{
		uint32_t d2 = classic_zone_deref(&z, h2), d3 = classic_zone_deref(&z, h3);

		classic_zone_dispose_handle(&z, h1);
		classic_zone_set_state(&z, h2, CLASSIC_FLAG_LOCKED);
		classic_zone_compact(&z, ZSIZE);
		CHECK("a locked block does not move", classic_zone_deref(&z, h2) == d2);
		CHECK("an unlocked block below a locked one stays put when nothing is free under it", classic_zone_deref(&z, h3) == d3);
		classic_zone_set_state(&z, h2, 0);
		classic_zone_compact(&z, ZSIZE);
		CHECK("an unlocked block slides down over free space", classic_zone_deref(&z, h2) < d2 && classic_zone_deref(&z, h3) < d3);
		CHECK("the master pointers follow a block that slid", master_word(h2) == classic_zone_deref(&z, h2) && master_word(h3) == classic_zone_deref(&z, h3));
		CHECK("the contents moved with the block", at(classic_zone_deref(&z, h2))[0] == 0xA2 && at(classic_zone_deref(&z, h2))[999] == 0xA2
			&& at(classic_zone_deref(&z, h3))[0] == 0xA3 && at(classic_zone_deref(&z, h3))[999] == 0xA3);
	}
	/* a nonrelocatable block stays, relocatable ones go around it */
	fresh();
	h1 = classic_zone_new_handle(&z, 800, 0);
	p1 = classic_zone_new_ptr(&z, 800, 0);
	h2 = classic_zone_new_handle(&z, 800, 0);
	classic_zone_dispose_handle(&z, h1);
	classic_zone_compact(&z, ZSIZE);
	CHECK("a pointer is nonrelocatable", classic_zone_ptr_size(&z, p1) == 800);

	/* purging: a purgeable unlocked block goes when room is needed, and its master pointer is NIL with the purge bit kept */
	fresh();
	for (i = 0; i < 256; i++) {
		big[i] = classic_zone_new_handle(&z, 200, 0);
		if (!big[i])
			break;
	}
	CHECK("the zone filled with handles", i >= 8 && i < 256);
	{
		int n = i, k;

		for (k = 0; k < n; k++)
			classic_zone_set_state(&z, big[k], CLASSIC_FLAG_PURGEABLE);
		uint32_t keep = big[n - 1];

		classic_zone_set_state(&z, keep, CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_LOCKED);
		h1 = classic_zone_new_handle(&z, 1000, 0);
		CHECK("a request that does not fit purges purgeable blocks", h1 != 0 && z.err == 0);
		CHECK("an earlier purgeable handle was purged: NIL master pointer", classic_zone_deref(&z, big[0]) == 0 && master_word(big[0]) == 0);
		classic_zone_publish(&z);
		CHECK("a purged handle's master pointer is NIL in guest memory", master_word(big[0]) == 0);
		CHECK("a purged handle is still purgeable", classic_zone_get_state(&z, big[0]) == CLASSIC_FLAG_PURGEABLE);
		CHECK("a purged handle is 0 bytes long", classic_zone_handle_size(&z, big[0]) == 0);
		CHECK("a locked purgeable block is not purged", classic_zone_deref(&z, keep) != 0);
		classic_zone_reallocate_handle(&z, big[0], 100);
		CHECK("ReallocateHandle gives a purged handle a block", z.err == 0 && classic_zone_deref(&z, big[0]) != 0
			&& classic_zone_handle_size(&z, big[0]) == 100);
		CHECK("the purge bit survives ReallocateHandle", classic_zone_get_state(&z, big[0]) == CLASSIC_FLAG_PURGEABLE);
	}
	/* non-purgeable blocks are never purged: memFullErr */
	fresh();
	for (i = 0; i < 256; i++) {
		big[i] = classic_zone_new_handle(&z, 200, 0);
		if (!big[i])
			break;
	}
	CHECK("a zone full of ordinary handles refuses more", classic_zone_new_handle(&z, 1000, 0) == 0 && z.err == CLASSIC_ERR_MEMFULL);
	CHECK("none of them was purged", classic_zone_deref(&z, big[0]) != 0);
	CHECK("PurgeMem finds nothing to purge", classic_zone_purge(&z, 1000) < 1000);
	CHECK("EmptyHandle of a locked handle is memPurErr", (classic_zone_set_state(&z, big[0], CLASSIC_FLAG_LOCKED), classic_zone_empty_handle(&z, big[0]), z.err == CLASSIC_ERR_MEMPUR));
	classic_zone_set_state(&z, big[0], 0);
	before = (uint32_t)classic_zone_free_mem(&z);
	classic_zone_empty_handle(&z, big[0]);
	CHECK("EmptyHandle frees the block", z.err == 0 && classic_zone_deref(&z, big[0]) == 0 && (uint32_t)classic_zone_free_mem(&z) > before);

	/* SetHandleSize and SetPtrSize */
	fresh();
	h1 = classic_zone_new_handle(&z, 100, 0);
	memset(at(classic_zone_deref(&z, h1)), 0x5A, 100);
	classic_zone_set_handle_size(&z, h1, 40);
	CHECK("a shrunk handle keeps its data", z.err == 0 && classic_zone_handle_size(&z, h1) == 40 && at(classic_zone_deref(&z, h1))[39] == 0x5A);
	h2 = classic_zone_new_handle(&z, 100, 0);
	classic_zone_set_handle_size(&z, h1, 3000);
	CHECK("a grown handle (it had to move) keeps its first bytes", z.err == 0 && classic_zone_handle_size(&z, h1) == 3000
		&& at(classic_zone_deref(&z, h1))[0] == 0x5A && at(classic_zone_deref(&z, h1))[39] == 0x5A);
	classic_zone_set_state(&z, h2, CLASSIC_FLAG_LOCKED);
	classic_zone_set_state(&z, h1, CLASSIC_FLAG_LOCKED);  /* h1 is the block above h2 */
	p1 = classic_zone_deref(&z, h2);
	classic_zone_set_handle_size(&z, h2, 5000);
	CHECK("a locked handle that cannot grow in place is memLockedErr and untouched", z.err == CLASSIC_ERR_MEMLOCKED
		&& classic_zone_deref(&z, h2) == p1 && classic_zone_handle_size(&z, h2) == 100);
	classic_zone_set_handle_size(&z, h2, 1000000);
	CHECK("a size that does not fit leaves the handle alone", (z.err == CLASSIC_ERR_MEMFULL || z.err == CLASSIC_ERR_MEMLOCKED) && classic_zone_handle_size(&z, h2) == 100);
	p2 = classic_zone_new_ptr(&z, 64, 0);
	classic_zone_set_ptr_size(&z, p2, 32);
	CHECK("SetPtrSize shrinks a pointer", z.err == 0 && classic_zone_ptr_size(&z, p2) == 32);
	classic_zone_set_ptr_size(&z, p2, 100000);
	CHECK("SetPtrSize that cannot grow in place is memFullErr", z.err == CLASSIC_ERR_MEMFULL && classic_zone_ptr_size(&z, p2) == 32);
	CHECK("RecoverHandle finds a handle by its block", classic_zone_recover_handle(&z, classic_zone_deref(&z, h1)) == h1);
	CHECK("RecoverHandle of a pointer is memWZErr", classic_zone_recover_handle(&z, p2) == 0 && z.err == CLASSIC_ERR_MEMWZ);
	classic_zone_set_state(&z, h1, 0);

	/* a locked handle or a pointer grows where it is when the blocks above it can move (Inside Macintosh: Memory, SetHandleSize and
	   SetPtrSize fail only for a nonrelocatable or a locked block above) */
	fresh();
	h2 = classic_zone_new_handle(&z, 100, 0);
	h3 = classic_zone_new_handle(&z, 200, 0);
	p2 = classic_zone_new_ptr(&z, 16, 0);
	memset(at(classic_zone_deref(&z, h2)), 0x11, 100);
	memset(at(classic_zone_deref(&z, h3)), 0x33, 200);
	classic_zone_set_state(&z, h2, CLASSIC_FLAG_LOCKED);
	p1 = classic_zone_deref(&z, h2);
	classic_zone_set_handle_size(&z, h2, 106);
	CHECK("a locked handle grows when the block above can move", z.err == 0 && classic_zone_deref(&z, h2) == p1
		&& classic_zone_handle_size(&z, h2) == 106 && at(p1)[99] == 0x11);
	CHECK("the block above moved out of the way with its bytes", (classic_zone_deref(&z, h3) >= p1 + 106 || classic_zone_deref(&z, h3) + 200 <= p1)
		&& classic_zone_handle_size(&z, h3) == 200 && at(classic_zone_deref(&z, h3))[0] == 0x33 && at(classic_zone_deref(&z, h3))[199] == 0x33
		&& (master_word(h3) & 0x00FFFFFFu) == classic_zone_deref(&z, h3));
	classic_zone_set_handle_size(&z, h2, 2000);
	CHECK("a pointer above still stops it", z.err == CLASSIC_ERR_MEMLOCKED && classic_zone_handle_size(&z, h2) == 106);

	fresh();
	CHECK("the master pointers are made first, below the blocks", classic_zone_new_empty_handle(&z) != 0);
	p2 = classic_zone_new_ptr(&z, 40, 0);
	h3 = classic_zone_new_handle(&z, 200, 0);
	memset(at(classic_zone_deref(&z, h3)), 0x33, 200);
	classic_zone_set_ptr_size(&z, p2, 1000);
	CHECK("SetPtrSize grows when the block above can move", z.err == 0 && classic_zone_ptr_size(&z, p2) == 1000
		&& (classic_zone_deref(&z, h3) >= p2 + 1000 || classic_zone_deref(&z, h3) + 200 <= p2)
		&& at(classic_zone_deref(&z, h3))[199] == 0x33);
	classic_zone_set_ptr_size(&z, p2, (int32_t)ZSIZE);
	CHECK("SetPtrSize past the zone is memFullErr and moves nothing", z.err == CLASSIC_ERR_MEMFULL && classic_zone_ptr_size(&z, p2) == 1000);

	/* with no room to move the block above, a purgeable block is purged to make some */
	fresh();
	h1 = classic_zone_new_handle(&z, 4000, 0);
	p2 = classic_zone_new_ptr(&z, 40, 0);
	h3 = classic_zone_new_handle(&z, 1000, 0);
	p1 = classic_zone_new_ptr(&z, (int32_t)(classic_zone_max_block(&z) - 16), 0);
	CHECK("the zone is filled", p1 != 0 && z.err == 0);
	classic_zone_set_state(&z, h1, CLASSIC_FLAG_PURGEABLE);
	classic_zone_set_ptr_size(&z, p2, 500);
	CHECK("SetPtrSize purges to make room for the block above", z.err == 0 && classic_zone_ptr_size(&z, p2) == 500
		&& classic_zone_deref(&z, h1) == 0 && classic_zone_handle_size(&z, h3) == 1000);

	/* disposing */
	before = (uint32_t)classic_zone_free_mem(&z);
	classic_zone_dispose_handle(&z, h1);
	classic_zone_dispose_ptr(&z, p2);
	CHECK("Dispose gives the room back", z.err == 0 && (uint32_t)classic_zone_free_mem(&z) > before);
	CHECK("a disposed handle is memWZErr", classic_zone_get_state(&z, h1) == -1 && z.err == CLASSIC_ERR_MEMWZ);
	CHECK("DisposePtr of what is not a pointer is memWZErr", (classic_zone_dispose_ptr(&z, p2), z.err == CLASSIC_ERR_MEMWZ));

	/* MoreMasters: more handles than one block of masters has */
	fresh();
	for (i = 0; i < 200; i++) {
		uint32_t h = classic_zone_new_handle(&z, 4, 0);

		CHECK("200 handles", h != 0);
		if (!h)
			break;
	}
	classic_zone_free_mem(&z);
	CHECK("the master pointers are blocks of the zone", classic_zone_owns(&z, z.chunks[0].addr) && z.nchunks >= 4);

	/* ReserveMem, MaxMem */
	fresh();
	h1 = classic_zone_new_handle(&z, 4000, 0);
	h2 = classic_zone_new_handle(&z, 4000, 0);
	classic_zone_set_state(&z, h1, CLASSIC_FLAG_PURGEABLE);
	CHECK("MaxMem purges and compacts: the biggest block", classic_zone_max_mem(&z) > 8000 && classic_zone_deref(&z, h1) == 0);

	/* SetApplLimit: the zone's end moves within the reserve */
	fresh();
	CHECK("the zone grows into its reserve", classic_zone_resize(&z, 0x8000) && classic_zone_free_mem(&z) == 0x8000 - (int32_t)HEAD);
	CHECK("the zone cannot grow past its reserve", !classic_zone_resize(&z, 0x20000) && z.err == CLASSIC_ERR_MEMFULL);
	h1 = classic_zone_new_handle(&z, 0x7000, 0);
	CHECK("the zone cannot shrink below what is in use", !classic_zone_resize(&z, 0x2000));
	classic_zone_dispose_handle(&z, h1);
	CHECK("an unused end can be given back", classic_zone_resize(&z, 0x2000) && classic_zone_free_mem(&z) > 0x1000);

	/* A record of Darling stands at the top of the zone: lowering the limit under it is not refused (SetApplLimit on a zone that has not grown) */
	fresh();
	{
		uint32_t record = classic_zone_new_pinned_handle(&z, 100), p = classic_zone_new_ptr(&z, 100, 1);
		uint32_t where = classic_zone_deref(&z, record);
		int32_t before = classic_zone_free_mem(&z);

		CHECK("the limit goes down under the records at the top", classic_zone_resize(&z, ZSIZE - 0x1000) && z.err == 0 && walk());
		CHECK("the record stays where it is", classic_zone_deref(&z, record) == where);
		CHECK("the space above the limit is not the program's", classic_zone_free_mem(&z) < before - 0xC00
			&& !classic_zone_new_ptr(&z, before - 0x400, 0));
		CHECK("a second lower limit holds more", classic_zone_resize(&z, ZSIZE - 0x2000) && walk()
			&& classic_zone_free_mem(&z) < before - 0x1C00);
		CHECK("a limit under a block of the program is refused", !classic_zone_resize(&z, 0x80) && z.err == CLASSIC_ERR_MEMFULL && walk()
			&& classic_zone_free_mem(&z) < before - 0x1C00);
		CHECK("the old limit gives the space back", classic_zone_resize(&z, ZSIZE) && classic_zone_free_mem(&z) == before && walk());
		classic_zone_dispose_ptr(&z, p);
	}

	/* A locked block high in a zone that has not grown, as a code segment that LoadSeg moved up (MoveHHi), does not stop the limit */
	fresh();
	{
		uint32_t code = classic_zone_new_handle(&z, 100, 0);
		int32_t before;

		classic_zone_move_hhi(&z, code);
		before = classic_zone_free_mem(&z);
		CHECK("an unlocked block above the limit refuses it", !classic_zone_resize(&z, ZSIZE - 0x1000) && z.err == CLASSIC_ERR_MEMFULL);
		classic_zone_set_flags(&z, code, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
		CHECK("a locked one does not", classic_zone_resize(&z, ZSIZE - 0x1000) && z.err == 0 && walk()
			&& classic_zone_free_mem(&z) < before - 0xC00);
	}
	classic_zone_free(&z);

	/* a zone of 32-bit addressing (a 32-bit application's heap below 2 GiB): the high byte of a master pointer is address, so the pointers
	   carry no flag bytes and a byte the program stores there is not read as flags */
	fresh_mode(0);
	h1 = classic_zone_new_handle(&z, 100, 0);
	classic_zone_set_flags(&z, h1, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
	classic_zone_publish(&z);
	CHECK("32-bit: a published master pointer of a locked block is the address alone", master_word(h1) == classic_zone_deref(&z, h1));
	classic_put32(at(h1), master_word(h1) | 0x60000000u);
	classic_zone_absorb(&z);
	CHECK("32-bit: bits stored in the master pointer are not flags, the pointer is the address again",
		classic_zone_get_state(&z, h1) == CLASSIC_FLAG_LOCKED && master_word(h1) == classic_zone_deref(&z, h1));
	/* a block that moves while a call is served (between absorb and publish), and a handle made then, are where their master pointers
	   say once published */
	classic_zone_set_flags(&z, h1, CLASSIC_FLAG_LOCKED, 0);
	{
		uint32_t was = classic_zone_deref(&z, h1), h2;

		classic_zone_absorb(&z);
		classic_zone_move_hhi(&z, h1);
		h2 = classic_zone_new_handle(&z, 40, 0);
		classic_zone_publish(&z);
		CHECK("32-bit: a block moved during a call: the published master pointer is its new address",
			classic_zone_deref(&z, h1) != was && master_word(h1) == classic_zone_deref(&z, h1));
		CHECK("32-bit: a handle made during a call: its published master pointer is its address",
			h2 != 0 && master_word(h2) == classic_zone_deref(&z, h2));
		classic_put32(at(h2), 0x12345678u);
		classic_zone_absorb(&z);
		classic_zone_publish(&z);
		CHECK("32-bit: a master pointer the program overwrote is the address again after a call", master_word(h2) == classic_zone_deref(&z, h2));
	}
	classic_zone_free(&z);

	/* MaxBlock and PurgeSpace: neither changes the zone. Layout: ptr A (1000), handle B (2000, purgeable), ptr C (500), handle D (3000, purgeable
	   and locked), ptr E (700), ptr F that leaves a free tail of 400. Block sizes are multiples of 4, and a
	   block that is freed next to another gives its header to the free space too. */
	fresh();
	{
		uint32_t a = classic_zone_new_ptr(&z, 1000, 0), b = classic_zone_new_handle(&z, 2000, 0), c = classic_zone_new_ptr(&z, 500, 0);
		uint32_t d = classic_zone_new_handle(&z, 3000, 0), e = classic_zone_new_ptr(&z, 700, 0);
		uint32_t f = classic_zone_new_ptr(&z, classic_zone_max_block(&z) - 400 - (int32_t)HEAD, 0);  // the master pointers' own block is in the zone too
		int32_t total = -1, contig = -1, free_before;

		CHECK("the layout was built", a && b && c && d && e && f);
		CHECK("MaxBlock is the free tail", classic_zone_max_block(&z) == 400 && z.err == 0);
		classic_zone_set_flags(&z, b, CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE);
		classic_zone_set_flags(&z, d, CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_LOCKED);
		free_before = classic_zone_free_mem(&z);
		classic_zone_purge_space(&z, &total, &contig);
		CHECK("PurgeSpace total adds the purgeable unlocked block B to the free space (D is locked)", total == 400 + 2000 + (int32_t)HEAD && z.err == 0);
		CHECK("PurgeSpace contig is the largest run: B alone, between the pointers A and C", contig == 2000);
		CHECK("PurgeSpace purges and moves nothing", classic_zone_free_mem(&z) == free_before && classic_zone_deref(&z, b) != 0
			&& classic_zone_max_block(&z) == 400);
		classic_zone_dispose_ptr(&z, c);
		classic_zone_purge_space(&z, &total, &contig);
		CHECK("freeing C joins B and C into one run of 2500", total == 400 + 2000 + 500 + 2 * (int32_t)HEAD && contig == 2500 + (int32_t)HEAD);
		CHECK("MaxBlock looks at free blocks only: C's hole is now the largest", classic_zone_max_block(&z) == 500);
		classic_zone_set_flags(&z, d, CLASSIC_FLAG_LOCKED, 0);
		classic_zone_purge_space(&z, &total, &contig);
		CHECK("unlocking D makes it purgeable space too: the run B, C, D is 5500", total == 400 + 2000 + 500 + 3000 + 3 * (int32_t)HEAD
			&& contig == 5500 + 2 * (int32_t)HEAD);
		classic_zone_free(&z);
	}

	/* MoveHHi moves a relocatable block up until the top of the zone, a nonrelocatable block or a locked relocatable block (Inside
	   Macintosh: Memory, "Introduction to Memory Management", heap fragmentation); the unlocked blocks it passes slide down (GUESS Z6) */
	fresh();
	{
		uint32_t a = classic_zone_new_handle(&z, 100, 0), b = classic_zone_new_handle(&z, 200, 0), c = classic_zone_new_handle(&z, 300, 0);
		uint32_t a_at = classic_zone_deref(&z, a), b_at = classic_zone_deref(&z, b), top = BASE + ZSIZE;

		memset(at(a_at), 0xAA, 100);
		memset(at(b_at), 0xBB, 200);
		memset(at(classic_zone_deref(&z, c)), 0xCC, 300);
		classic_zone_move_hhi(&z, a);
		CHECK("MoveHHi puts the block at the top of the zone", z.err == 0 && classic_zone_deref(&z, a) == top - 100
			&& at(top - 100)[0] == 0xAA && at(top - 1)[0] == 0xAA && master_word(a) == top - 100);
		CHECK("the unlocked blocks it passed slid down in their order, with their bytes", classic_zone_deref(&z, b) == a_at
			&& at(a_at)[199] == 0xBB && classic_zone_deref(&z, c) == a_at + 200 + HEAD && at(a_at + 200 + HEAD)[299] == 0xCC);
		CHECK("the free space is one block under it", classic_zone_max_block(&z) == (int32_t)(top - 100 - HEAD - (a_at + 500 + 2 * HEAD)));
		classic_zone_move_hhi(&z, a);
		CHECK("a block already at the top stays", z.err == 0 && classic_zone_deref(&z, a) == top - 100);
		classic_zone_set_state(&z, c, CLASSIC_FLAG_LOCKED);
		classic_zone_move_hhi(&z, c);
		CHECK("a locked block is memLockedErr and stays", z.err == CLASSIC_ERR_MEMLOCKED && classic_zone_deref(&z, c) == a_at + 200 + HEAD);
		classic_zone_set_state(&z, c, 0);
		classic_zone_set_state(&z, a, CLASSIC_FLAG_LOCKED);
		classic_zone_move_hhi(&z, b);
		CHECK("a locked block above stops it: the block goes just under it", z.err == 0 && classic_zone_deref(&z, b) == top - 100 - HEAD - 200
			&& at(top - 300 - HEAD)[0] == 0xBB && classic_zone_deref(&z, c) == a_at && at(a_at)[0] == 0xCC);
		classic_zone_empty_handle(&z, c);
		classic_zone_move_hhi(&z, c);
		CHECK("an empty handle is nilHandleErr", z.err == CLASSIC_ERR_NILHANDLE);
		classic_zone_set_state(&z, a, 0);
	}
	fresh();
	{
		uint32_t a = classic_zone_new_handle(&z, 100, 0), p = classic_zone_new_ptr(&z, 40, 0), b = classic_zone_new_handle(&z, 60, 0);
		uint32_t a_at = classic_zone_deref(&z, a);

		classic_zone_move_hhi(&z, a);
		CHECK("a nonrelocatable block above stops it", z.err == 0 && classic_zone_deref(&z, a) == a_at && p == a_at + 100 + HEAD && b != 0);
	}
	/* a pointer under a segment that the segment loader locked: grows when the segment was moved high before it was locked (Inside
	   Macintosh: Processes, Segment Manager, "Loading Code Segments") and cannot grow when it was locked where it was loaded */
	fresh();
	classic_zone_new_empty_handle(&z);  /* the master pointers first, below the blocks */
	{
		uint32_t p = classic_zone_new_ptr(&z, 2000, 0), seg = classic_zone_new_handle(&z, 3000, 0);

		classic_zone_set_state(&z, seg, CLASSIC_FLAG_LOCKED);
		classic_zone_set_ptr_size(&z, p, 2500);
		CHECK("a segment locked right above a pointer keeps it from growing", z.err == CLASSIC_ERR_MEMFULL && classic_zone_ptr_size(&z, p) == 2000);
		classic_zone_set_state(&z, seg, 0);
		classic_zone_move_hhi(&z, seg);
		classic_zone_set_state(&z, seg, CLASSIC_FLAG_LOCKED);
		classic_zone_set_ptr_size(&z, p, 2500);
		CHECK("the segment moved high first: the pointer grows", z.err == 0 && classic_zone_ptr_size(&z, p) == 2500
			&& classic_zone_deref(&z, seg) == BASE + ZSIZE - 3000);
	}
	/* Darling's own records (pinned handles, NewPtr for its frameworks) come from the top of the free space, so that they are not in the room
	   above a pointer of the program (Inside Macintosh: Memory, heap fragmentation) */
	fresh();
	classic_zone_new_empty_handle(&z);
	{
		uint32_t p = classic_zone_new_ptr(&z, 2000, 0), r = classic_zone_new_pinned_handle(&z, 64), q = classic_zone_new_ptr_high(&z, 32);
		uint32_t top = BASE + ZSIZE;

		CHECK("a pinned handle is at the top of the zone", z.err == 0 && classic_zone_deref(&z, r) == top - 64 && at(top - 64)[0] == 0);
		CHECK("a high pointer is just under it", q == top - 64 - HEAD - 32 && at(q)[31] == 0);
		classic_zone_set_ptr_size(&z, p, 10000);
		CHECK("the program's pointer grows into the room above it", z.err == 0 && classic_zone_ptr_size(&z, p) == 10000);
		classic_zone_new_handle(&z, 100, 0);  /* a block right above the pointer: the pinned handle cannot grow in place */
		classic_zone_set_handle_size(&z, r, 400);
		CHECK("a pinned handle that cannot grow in place goes to the top of the free space",
			z.err == 0 && classic_zone_deref(&z, r) == top - 64 - 32 - 400 - 2 * HEAD && classic_zone_handle_size(&z, r) == 400);
	}

	/* the block headers in guest memory: the example of a nonrelocatable and a relocatable block in each addressing mode */
	fresh();
	{
		uint32_t p = classic_zone_new_ptr(&z, 101, 0), h = classic_zone_new_handle(&z, 30, 0), b = classic_zone_deref(&z, h);

		CHECK("24-bit: the header of a pointer block: tag 01, correction 3, physical size, zone", classic_get32(at(p - 8)) == 0x43000070u
			&& classic_get32(at(p - 4)) == BASE);
		CHECK("24-bit: the header of a handle block: tag 10, correction 2, physical size, relative handle",
			classic_get32(at(b - 8)) == 0x82000028u && classic_get32(at(b - 4)) == h - BASE);
	}
	fresh_mode(0);
	{
		uint32_t p = classic_zone_new_ptr(&z, 101, 0), h = classic_zone_new_handle(&z, 30, 0), b = classic_zone_deref(&z, h), q, r;

		CHECK("32-bit: the header of a pointer block", at(p - 12)[0] == 0x40 && at(p - 12)[3] == 3 && classic_get32(at(p - 8)) == 104 + 12
			&& classic_get32(at(p - 4)) == BASE);
		classic_zone_set_flags(&z, h, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
		CHECK("32-bit: the header of a locked handle block", at(b - 12)[0] == 0x80 && at(b - 12)[1] == CLASSIC_FLAG_LOCKED
			&& at(b - 12)[3] == 2 && classic_get32(at(b - 8)) == 32 + 12 && classic_get32(at(b - 4)) == h - BASE);
		/* a program that reads a few entries before the start of two tables of one size finds the same there */
		q = classic_zone_new_ptr(&z, 1792, 0);
		r = classic_zone_new_ptr(&z, 1792, 0);
		memset(at(q), 0x11, 1792);
		memset(at(r), 0x22, 1792);
		CHECK("32-bit: the headers of two pointer blocks of one size are the same", q != 0 && r != 0 && memcmp(at(q - 12), at(r - 12), 12) == 0);
		memset(at(q - 12), 0xFF, 12);
		classic_zone_dispose_ptr(&z, q);
		CHECK("a header the program overwrote does the heap no harm", z.err == 0 && walk());
	}
	CHECK("24-bit: the headers lead through the zone after any call, and blocks keep their bytes", churn(0x00FFFFFFu));
	CHECK("32-bit: the headers lead through the zone after any call, and blocks keep their bytes", churn(0));
	classic_zone_free(&z);

	quiet_calls(0x00FFFFFFu);
	quiet_calls(0);

	CHECK("headers lead through the zone after blocks have moved out of the way of a locked one", grow_locked(12));
	classic_zone_free(&z);

	CHECK("a thread that holds the zone's lock takes it again", nested_lock());
	CHECK("Memory Manager calls of two threads at once leave the zone whole", two_threads());
	CHECK("24-bit: the flag bits the program writes and the zone's are both kept", flags_of_both());
	CHECK("a warning that is due is queued with the block's bytes", purge_warnings());

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
