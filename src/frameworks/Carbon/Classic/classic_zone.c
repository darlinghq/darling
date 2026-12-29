/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh volume II, "The Memory Manager"; Inside Macintosh: Memory. See classic_zone.h. */
#include "classic_zone.h"

#include <pthread.h>
#ifdef __APPLE__
#include <os/lock.h>
#endif
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"

enum { K_FREE, K_PTR, K_HANDLE };

#define MIN_BLOCK 4u  /* the contents of the smallest block: with the header of a 24-bit zone the 12 bytes of Inside Macintosh */
#define NO_BLOCK ((size_t)-1)
#define MASTER_BYTES (4u * CLASSIC_ZONE_MASTERS)

static uint32_t round_up(uint32_t n)
{
	return n < MIN_BLOCK ? MIN_BLOCK : (n + 3u) & ~3u;
}

static uint8_t *host(const struct classic_zone *z, uint32_t a)
{
	return cg_host(z->env, a);
}

/* ---- the zone's lock (classic_zone.h) ---- */

/* Taken and let go of several times in every trap of the Memory Manager, nearly always by the one thread there is */
#ifdef __APPLE__
static os_unfair_lock zone_mutex = OS_UNFAIR_LOCK_INIT;
#define ZONE_MUTEX_LOCK() os_unfair_lock_lock(&zone_mutex)
#define ZONE_MUTEX_UNLOCK() os_unfair_lock_unlock(&zone_mutex)
#else  /* the host tests */
static pthread_mutex_t zone_mutex = PTHREAD_MUTEX_INITIALIZER;
#define ZONE_MUTEX_LOCK() pthread_mutex_lock(&zone_mutex)
#define ZONE_MUTEX_UNLOCK() pthread_mutex_unlock(&zone_mutex)
#endif
/* the holder, 0 between holders: a thread reads its own identity there exactly while it holds the lock */
static pthread_t zone_owner;
static unsigned zone_depth;  /* the holder's */

/* The purged blocks whose warning is still to be given, oldest first */
static struct classic_zone_warning *owed, **owed_end = &owed;

int classic_zone_held_here(void)
{
	return pthread_equal(__atomic_load_n(&zone_owner, __ATOMIC_RELAXED), pthread_self());
}

struct classic_zone_lock classic_zone_lock(const struct classic_zone *z)
{
	if (z == NULL)
		return (struct classic_zone_lock){ 0 };
	if (!classic_zone_held_here()) {
		ZONE_MUTEX_LOCK();
		__atomic_store_n(&zone_owner, pthread_self(), __ATOMIC_RELAXED);
	}
	zone_depth++;
	return (struct classic_zone_lock){ 1 };
}

void classic_zone_unlock(struct classic_zone_lock *lock)
{
	if (!lock->held || --zone_depth != 0)
		return;
	__atomic_store_n(&zone_owner, (pthread_t)0, __ATOMIC_RELAXED);
	ZONE_MUTEX_UNLOCK();
}

struct classic_zone_warning *classic_zone_take_warning(void)
{
	struct classic_zone_warning *w;

	CLASSIC_ZONE_NOT_HELD();  /* the lock does not nest: classic_zone_lock() alone counts a holder's calls */
	ZONE_MUTEX_LOCK();
	w = owed;
	if (w != NULL && (owed = w->next) == NULL)
		owed_end = &owed;
	ZONE_MUTEX_UNLOCK();
	return w;
}

int classic_zone_warnings_pending(void)
{
	return __atomic_load_n(&owed, __ATOMIC_ACQUIRE) != NULL;
}

/* ---- block headers ---- */

/* The bytes of the header in front of each block's contents (Inside Macintosh: Memory, "Block Headers"). The addresses and sizes of the
   table are those of the contents, so the next block's address is addr + size + header_bytes. */
static uint32_t header_bytes(const struct classic_zone *z)
{
	return z->env->addr_mask != 0 ? 8u : 12u;
}

static struct classic_zone_master *slot_of(const struct classic_zone *z, uint32_t h);

/* Writes the header of the block at index i. The table is what the zone works on: a header that the program overwrote is not read. */
static void refresh(const struct classic_zone *z, size_t i);
static struct classic_zone_block *block_at(const struct classic_zone *z, size_t i);

static void put_header(const struct classic_zone *z, size_t i)
{
	/* every change of a block ends here, so the tree learns of it here */
	refresh(z, i);
	static const uint8_t tags[] = { [K_FREE] = 0x00, [K_PTR] = 0x40, [K_HANDLE] = 0x80 };
	const struct classic_zone_block *b = block_at(z, i);
	const uint32_t head = header_bytes(z), zone = z->record != 0 ? z->record : z->base;
	uint8_t *p = host(z, b->addr - head);
	uint32_t correction = b->kind == K_FREE ? 0 : b->size - b->req, physical = b->size + head;

	if (z->env->addr_mask != 0) {
		classic_put32(p, (uint32_t)(tags[b->kind] | (correction & 0x0Fu)) << 24 | (physical & 0x00FFFFFFu));
	} else {
		const struct classic_zone_master *s = b->kind == K_HANDLE ? slot_of(z, b->master) : NULL;

		p[0] = tags[b->kind];
		p[1] = s != NULL ? s->flags : 0;
		p[2] = 0;
		p[3] = (uint8_t)correction;
		classic_put32(p + 4, physical);
	}
	if (b->kind != K_FREE)  /* the last long word of a free block's header is undefined */
		classic_put32(p + head - 4, b->kind == K_HANDLE ? b->master - zone : zone);
}

/* ---- the table of blocks ---- */

/* The blocks in address order, in a treap whose nodes count their subtree and know the largest free block and the free bytes in it:
   finding the block of an address or of a position, the first or last free block of a size, and inserting and erasing take time in the
   logarithm of the number of blocks. */
struct classic_zone_node {
	struct classic_zone_block b;
	struct classic_zone_node *left, *right;
	uint32_t priority;
	size_t count, nfree;
	uint32_t largest;
	uint64_t free_bytes;
};

static size_t count_of(const struct classic_zone_node *n)
{
	return n != NULL ? n->count : 0;
}

/* recomputes what a node knows from its block and its children */
static void pull(struct classic_zone_node *n)
{
	const struct classic_zone_node *child[2] = { n->left, n->right };
	const int is_free = n->b.kind == K_FREE;
	int c;

	n->count = 1;
	n->nfree = is_free;
	n->largest = is_free ? n->b.size : 0;
	n->free_bytes = is_free ? n->b.size : 0;
	for (c = 0; c < 2; c++)
		if (child[c] != NULL) {
			n->count += child[c]->count;
			n->nfree += child[c]->nfree;
			n->free_bytes += child[c]->free_bytes;
			if (child[c]->largest > n->largest)
				n->largest = child[c]->largest;
		}
}

/* the block at position i, which is below the count */
static struct classic_zone_block *block_at(const struct classic_zone *z, size_t i)
{
	struct classic_zone_node *n = z->root;

	for (;;) {
		const size_t before = count_of(n->left);

		if (i < before) {
			n = n->left;
		} else if (i > before) {
			i -= before + 1;
			n = n->right;
		} else {
			return &n->b;
		}
	}
}

/* the block at position i has changed: what its node and the nodes above it know follows */
static void refresh_below(struct classic_zone_node *n, size_t i)
{
	const size_t before = count_of(n->left);

	if (i < before)
		refresh_below(n->left, i);
	else if (i > before)
		refresh_below(n->right, i - before - 1);
	pull(n);
}

static void refresh(const struct classic_zone *z, size_t i)
{
	refresh_below(z->root, i);
}

/* the first i blocks of n go to *left, the others to *right */
static void split(struct classic_zone_node *n, size_t i, struct classic_zone_node **left, struct classic_zone_node **right)
{
	if (n == NULL) {
		*left = *right = NULL;
		return;
	}
	if (count_of(n->left) < i) {
		split(n->right, i - count_of(n->left) - 1, &n->right, right);
		*left = n;
	} else {
		split(n->left, i, left, &n->left);
		*right = n;
	}
	pull(n);
}

static struct classic_zone_node *join(struct classic_zone_node *left, struct classic_zone_node *right)
{
	if (left == NULL)
		return right;
	if (right == NULL)
		return left;
	if (left->priority >= right->priority) {
		left->right = join(left->right, right);
		pull(left);
		return left;
	}
	right->left = join(left, right->left);
	pull(right);
	return right;
}

static int insert_at(struct classic_zone *z, size_t i, struct classic_zone_block b)
{
	struct classic_zone_node *n = calloc(1, sizeof *n), *left, *right;

	if (n == NULL)
		return 0;
	n->b = b;
	/* xorshift: the priorities only have to be unrelated to the order of the calls */
	z->random ^= z->random << 13;
	z->random ^= z->random >> 17;
	z->random ^= z->random << 5;
	n->priority = z->random;
	pull(n);
	split(z->root, i, &left, &right);
	z->root = join(join(left, n), right);
	z->count++;
	return 1;
}

static void erase_at(struct classic_zone *z, size_t i)
{
	struct classic_zone_node *left, *middle, *right;

	split(z->root, i, &left, &right);
	split(right, 1, &middle, &right);
	free(middle);
	z->root = join(left, right);
	z->count--;
}

static void free_tree(struct classic_zone_node *n)
{
	if (n == NULL)
		return;
	free_tree(n->left);
	free_tree(n->right);
	free(n);
}

/* the index of the block that starts at addr, or NO_BLOCK */
static size_t find(const struct classic_zone *z, uint32_t addr)
{
	const struct classic_zone_node *n = z->root;
	size_t before = 0;

	while (n != NULL) {
		if (addr < n->b.addr) {
			n = n->left;
		} else if (addr > n->b.addr) {
			before += count_of(n->left) + 1;
			n = n->right;
		} else {
			return before + count_of(n->left);
		}
	}
	return NO_BLOCK;
}

/* the position of the first free block of at least need bytes, or with last of the highest one; NO_BLOCK if there is none */
static size_t find_free(const struct classic_zone *z, uint32_t need, int last)
{
	const struct classic_zone_node *n = z->root;
	size_t before = 0;

	while (n != NULL && n->largest >= need) {
		const struct classic_zone_node *first = last ? n->right : n->left;

		if (first != NULL && first->largest >= need) {
			if (last)
				before += count_of(n->left) + 1;
			n = first;
		} else if (n->b.kind == K_FREE && n->b.size >= need) {
			return before + count_of(n->left);
		} else if (last) {
			n = n->left;
		} else {
			before += count_of(n->left) + 1;
			n = n->right;
		}
	}
	return NO_BLOCK;
}

/* merges the free block i with the free blocks around it */
static void coalesce(struct classic_zone *z, size_t i)
{
	const uint32_t head = header_bytes(z);

	if (i + 1 < z->count && block_at(z, i)->kind == K_FREE && block_at(z, i + 1)->kind == K_FREE) {
		block_at(z, i)->size += head + block_at(z, i + 1)->size;
		erase_at(z, i + 1);
	}
	if (i > 0 && block_at(z, i - 1)->kind == K_FREE && block_at(z, i)->kind == K_FREE) {
		block_at(z, i - 1)->size += head + block_at(z, i)->size;
		erase_at(z, i--);
	}
	put_header(z, i);
}

static void free_block(struct classic_zone *z, size_t i)
{
	block_at(z, i)->kind = K_FREE;
	block_at(z, i)->req = 0;
	block_at(z, i)->master = 0;
	block_at(z, i)->owner = CLASSIC_ZONE_PROGRAM;
	coalesce(z, i);
}

/* ---- master pointers ---- */

static struct classic_zone_chunk *chunk_of(const struct classic_zone *z, uint32_t h)
{
	size_t lo = 0, hi = z->nchunks;
	struct classic_zone_chunk *c;

	/* the last chunk that starts at or below h */
	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2;

		if (z->chunks[mid].addr <= h)
			lo = mid + 1;
		else
			hi = mid;
	}
	if (lo == 0)
		return NULL;
	c = &z->chunks[lo - 1];
	if (h - c->addr >= MASTER_BYTES || ((h - c->addr) & 3u) != 0)
		return NULL;
	return c;
}

static struct classic_zone_master *slot_of(const struct classic_zone *z, uint32_t h)
{
	struct classic_zone_chunk *c = chunk_of(z, h);

	return c != NULL ? &c->m[(h - c->addr) / 4] : NULL;
}

/* A master pointer's entry in the table, or what guest memory holds for it, changes: its block is published anew. */
static void touch(const struct classic_zone *z, uint32_t h)
{
	struct classic_zone_chunk *c = chunk_of(z, h);

	if (c != NULL)
		c->changed = 1;
}

/* the master pointers carry flag bytes while they are published, in a zone of 24-bit addressing only: with 32-bit addressing the
   high byte of a master pointer is address (Inside Macintosh: Memory, "Address Mode"; the flags are in the block header there) */
static int flagged(const struct classic_zone *z)
{
	return z->published && z->env->addr_mask != 0;
}

/* the block a master pointer points at changes: the master pointer in guest memory follows at once (with its flag byte while the
   flag bytes are published) */
/* Every write of a master pointer. The program sets and clears the flag bits of its master pointers itself, maybe while another thread is
   in the Memory Manager, so nothing is written over unread: the bits it has changed since the zone last wrote the flag byte are taken into
   the table, and the word is exchanged for the new one in one piece. In a zone of 32-bit addressing the high byte is address. */
static void write_master(const struct classic_zone *z, struct classic_zone_master *s, uint32_t master, uint32_t data, int flags)
{
	const int addr24 = z->env->addr_mask != 0;
	uint8_t *p = host(z, master);
	uint32_t seen, word, value;
	const uint32_t there = classic_get32(p);

	/* most masters hold what they are to hold already, and the flag byte the zone wrote: nothing to take over, nothing to write */
	if (there == (addr24 && flags && data != 0 ? (uint32_t)s->flags << 24 | data : data) && (!addr24 || (uint8_t)(there >> 24) == s->written))
		return;
	memcpy(&seen, p, 4);
	do {
		const uint32_t v = classic_get32((const uint8_t *)&seen);

		if (addr24 && (v != 0 || s->data != 0)) {
			/* a word with another address was written whole (_BlockMove): its flag byte is what the program means */
			const uint8_t theirs = (uint8_t)(v >> 24), changed = (v & 0x00FFFFFFu) != s->data ? 0xFF : (uint8_t)(theirs ^ s->written);

			s->flags = (uint8_t)((s->flags & ~changed) | (theirs & changed));
			s->written = theirs;
		}
		value = addr24 && flags && data != 0 ? (uint32_t)s->flags << 24 | data : data;
		classic_put32((uint8_t *)&word, value);
	} while (word != seen && !__atomic_compare_exchange_n((uint32_t *)(void *)p, &seen, word, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
	s->written = addr24 ? (uint8_t)(value >> 24) : 0;
}

static void set_data(struct classic_zone *z, uint32_t master, uint32_t data)
{
	struct classic_zone_master *s = slot_of(z, master);

	write_master(z, s, master, data, flagged(z));
	s->data = data;
	touch(z, master);
}

/* the slot of a handle the program passed, or NULL with the error set */
static struct classic_zone_master *used_slot(struct classic_zone *z, uint32_t h)
{
	struct classic_zone_master *s = slot_of(z, h);

	if (!s || !s->used) {
		z->err = h == 0 ? CLASSIC_ERR_NILHANDLE : CLASSIC_ERR_MEMWZ;
		return NULL;
	}
	return s;
}

/* ---- finding room ---- */

static uint32_t largest_free(const struct classic_zone *z)
{
	return z->root != NULL ? z->root->largest : 0;
}

static int movable(const struct classic_zone *z, const struct classic_zone_block *b)
{
	const struct classic_zone_master *s;

	if (b->kind != K_HANDLE || b->master == z->pin)
		return 0;
	s = slot_of(z, b->master);
	return !z->still && s && !s->pinned && !(s->flags & CLASSIC_FLAG_LOCKED);
}

/* slides every unlocked relocatable block down over the free space before it */
static void compact_all(struct classic_zone *z)
{
	const uint32_t head = header_bytes(z);
	size_t i = 0;

	while (i + 1 < z->count) {
		struct classic_zone_block *free_b = block_at(z, i), *next = block_at(z, i + 1);

		if (free_b->kind == K_FREE && movable(z, next)) {
			struct classic_zone_block moved = *next;
			uint32_t gap = free_b->size, to = free_b->addr;

			memmove(host(z, to), host(z, moved.addr), moved.size);
			moved.addr = to;
			set_data(z, moved.master, to);
			*block_at(z, i) = moved;
			*block_at(z, i + 1) = (struct classic_zone_block){ .addr = to + moved.size + head, .size = gap, .kind = K_FREE };
			coalesce(z, i + 1);
			put_header(z, i);
		}
		i++;
	}
}

static size_t next_purgeable(const struct classic_zone *z)
{
	size_t i;

	for (i = 0; i < z->count; i++) {
		const struct classic_zone_block *b = block_at(z, i);
		const struct classic_zone_master *s;

		if (b->kind != K_HANDLE || b->master == z->pin)
			continue;
		s = slot_of(z, b->master);
		if (s && (s->flags & CLASSIC_FLAG_PURGEABLE) && !(s->flags & CLASSIC_FLAG_LOCKED))
			return i;
	}
	return NO_BLOCK;
}

/* 0 if there is no memory to keep the bytes for a warning that is due: the block stays */
static int purge_block(struct classic_zone *z, size_t i)
{
	const struct classic_zone_block *b = block_at(z, i);
	const uint32_t token = z->purge_due != NULL ? z->purge_due(z->purge_ctx, b->master) : 0;

	if (token != 0) {
		struct classic_zone_warning *w = malloc(sizeof *w + b->req);

		if (w == NULL)
			return 0;
		*w = (struct classic_zone_warning){ .master = b->master, .token = token, .size = b->req };
		memcpy(w->bytes, host(z, b->addr), b->req);
		*owed_end = w;
		owed_end = &w->next;
	}
	set_data(z, block_at(z, i)->master, 0);
	free_block(z, i);
	return 1;
}

/* a free block of need bytes exists after compaction and, if that is not enough, purging, one block at a time */
static int make_room(struct classic_zone *z, uint32_t need)
{
	size_t i;

	if (largest_free(z) >= need)
		return 1;
	compact_all(z);
	if (largest_free(z) >= need)
		return 1;
	while ((i = next_purgeable(z)) != NO_BLOCK && purge_block(z, i)) {
		if (largest_free(z) >= need)
			return 1;
	}
	compact_all(z);
	return largest_free(z) >= need;
}

/* the first free block that holds need bytes becomes a block of that kind; NO_BLOCK if none (make_room first) */
static size_t take(struct classic_zone *z, uint32_t need, uint32_t req, uint8_t kind, uint32_t master)
{
	const uint32_t head = header_bytes(z);
	size_t i;

	i = find_free(z, need, 0);
	if (i != NO_BLOCK) {
		struct classic_zone_block *b = block_at(z, i);

		if (b->size - need >= head + MIN_BLOCK) {
			struct classic_zone_block rest = { .addr = b->addr + need + head, .size = b->size - need - head, .kind = K_FREE };

			if (!insert_at(z, i + 1, rest))
				return NO_BLOCK;
			b = block_at(z, i);
			b->size = need;
			put_header(z, i + 1);
		}
		b->kind = kind;
		b->req = req;
		b->master = master;
		put_header(z, i);
		return i;
	}
	return NO_BLOCK;
}

static uint32_t alloc(struct classic_zone *z, uint32_t size, uint8_t kind, uint32_t master)
{
	uint32_t need = round_up(size);
	size_t i;

	if (!make_room(z, need) || (i = take(z, need, size, kind, master)) == NO_BLOCK) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	return block_at(z, i)->addr;
}

/* ---- zone ---- */

int classic_zone_init(struct classic_zone *z, const struct classic_glue_env *env, uint32_t base, uint32_t reserve, uint32_t size)
{
	memset(z, 0, sizeof *z);
	if (size > reserve || size < CLASSIC_ZONE_MIN || (base & 3u) || base < CLASSIC_GLUE_LOWMEM_SIZE || (uint64_t)base + reserve > UINT32_MAX)
		return 0;
	z->env = env;
	z->random = 0x9E3779B9u;
	z->base = base;
	z->reserve = reserve;
	z->size = size & ~3u;
	if (!insert_at(z, 0, (struct classic_zone_block){ .addr = base + header_bytes(z), .size = z->size - header_bytes(z), .kind = K_FREE }))
		return 0;
	put_header(z, 0);
	return 1;
}

void classic_zone_set_record(struct classic_zone *z, uint32_t record)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i;

	z->record = record;
	for (i = 0; i < z->count; i++)
		put_header(z, i);
}

void classic_zone_free(struct classic_zone *z)
{
	free_tree(z->root);
	free(z->chunks);
	memset(z, 0, sizeof *z);
}

int classic_zone_owns(const struct classic_zone *z, uint32_t address)
{
	CLASSIC_ZONE_LOCKED(z);
	return z->count != 0 && address >= z->base && address - z->base < z->reserve;
}

static int move_end(struct classic_zone *z, uint32_t size)
{
	const uint32_t head = header_bytes(z);
	size_t last = z->count - 1;

	size &= ~3u;
	z->err = 0;
	if (size > z->reserve || size < CLASSIC_ZONE_MIN)
		goto full;
	if (size >= z->size) {
		uint32_t more = size - z->size;

		/* a piece too small to be a block of its own belongs to the last block */
		if (block_at(z, last)->kind == K_FREE || more < head + MIN_BLOCK)
			block_at(z, last)->size += more;
		else if (!insert_at(z, ++last, (struct classic_zone_block){ .addr = z->base + z->size + head, .size = more - head, .kind = K_FREE }))
			goto full;
	} else {
		uint32_t cut = z->size - size, whole = block_at(z, last)->size + head;

		if (block_at(z, last)->kind != K_FREE || whole < cut || (whole == cut && last == 0))
			goto full;
		if (whole - cut >= head + MIN_BLOCK) {
			block_at(z, last)->size -= cut;
		} else {
			if (last == 0)
				goto full;
			erase_at(z, last--);
			block_at(z, last)->size += whole - cut;
		}
	}
	put_header(z, last);
	z->size = size;
	return 1;
full:
	z->err = CLASSIC_ERR_MEMFULL;
	return 0;
}

/* Gives the space that a held limit kept from the program back to the zone */
static void release_held(struct classic_zone *z)
{
	size_t i = 0;

	while (i < z->count)
		if (block_at(z, i)->owner == CLASSIC_ZONE_HELD) {
			free_block(z, i);
			i = 0;
		} else {
			i++;
		}
	z->held = 0;
}

/* Darling keeps records of its own at the top of the zone, where a zone on a Macintosh that has not grown has nothing: a program that lowers
   ApplLimit to give its stack more room must not be refused because of them (Inside Macintosh: Memory, SetApplLimit). The records cannot
   move, so the zone keeps its end and the free space above the new limit is held back from the program. The same goes for locked blocks up
   there: LoadSeg moves a code segment high (MoveHHi), which on a Macintosh is the top of a heap that has not grown to ApplLimit. Refused
   when another block of the program's own reaches above the limit. */
static int hold_above(struct classic_zone *z, uint32_t size)
{
	const uint32_t head = header_bytes(z), end = z->base + (size & ~3u);
	size_t i;

	if (size < CLASSIC_ZONE_MIN || size >= z->size)
		return 0;
	for (i = 0; i < z->count; i++)
		if (block_at(z, i)->kind != K_FREE && block_at(z, i)->owner == CLASSIC_ZONE_PROGRAM && block_at(z, i)->addr + block_at(z, i)->size > end
			&& !(block_at(z, i)->kind == K_HANDLE && (slot_of(z, block_at(z, i)->master)->flags & CLASSIC_FLAG_LOCKED)))
			return 0;
	for (i = 0; i < z->count; i++) {
		struct classic_zone_block *b = block_at(z, i);
		uint32_t top = b->addr + b->size;

		if (b->kind != K_FREE || top <= end)
			continue;
		if (end >= b->addr + MIN_BLOCK && top >= end + head + MIN_BLOCK) {
			struct classic_zone_block upper = { .addr = end + head, .size = top - end - head, .kind = K_FREE };

			if (!insert_at(z, i + 1, upper))
				return 0;
			block_at(z, i)->size = end - block_at(z, i)->addr;
			put_header(z, i);
			put_header(z, ++i);
			b = block_at(z, i);
		} else if (b->addr < end) {
			continue;  /* too little of the block is above the limit to matter */
		}
		b->kind = K_PTR;
		b->req = b->size;
		b->owner = CLASSIC_ZONE_HELD;
		put_header(z, i);
	}
	z->held = size;
	return 1;
}

int classic_zone_resize(struct classic_zone *z, uint32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	const uint32_t was_held = z->held;

	release_held(z);
	if (move_end(z, size))
		return 1;
	if (size <= z->reserve && hold_above(z, size)) {
		z->err = 0;
		return 1;
	}
	if (was_held)
		(void)hold_above(z, was_held);
	z->err = CLASSIC_ERR_MEMFULL;
	return 0;
}

/* ---- master pointers, handles ---- */

void classic_zone_more_masters(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	uint32_t at;

	z->err = 0;
	at = alloc(z, MASTER_BYTES, K_PTR, 0);
	if (!at)
		return;
	if (z->nchunks == z->cap_chunks) {
		size_t cap = z->cap_chunks ? z->cap_chunks * 2 : 4;
		struct classic_zone_chunk *n = realloc(z->chunks, cap * sizeof *n);

		if (!n) {
			classic_zone_dispose_ptr(z, at);
			z->err = CLASSIC_ERR_MEMFULL;
			return;
		}
		z->chunks = n;
		z->cap_chunks = cap;
	}
	{
		size_t i = z->nchunks;

		while (i > 0 && z->chunks[i - 1].addr > at)
			i--;
		memmove(z->chunks + i + 1, z->chunks + i, (z->nchunks - i) * sizeof *z->chunks);
		memset(&z->chunks[i], 0, sizeof z->chunks[0]);
		z->chunks[i].addr = at;
		z->chunks[i].changed = 1;
		z->free_chunk = 0;
	}
	memset(host(z, at), 0, MASTER_BYTES);
	z->nchunks++;
}

/* a free master pointer, marked in use; 0 if there is none and no room for another block of them */
static uint32_t alloc_master(struct classic_zone *z)
{
	int again;

	for (again = 0; again < 2; again++) {
		size_t i;
		unsigned j;

		for (i = z->free_chunk; i < z->nchunks; i++, z->free_chunk = i)
			for (j = 0; j < CLASSIC_ZONE_MASTERS; j++)
				if (!z->chunks[i].m[j].used) {
					z->chunks[i].m[j] = (struct classic_zone_master){ .used = 1 };
					z->chunks[i].changed = 1;
					classic_put32(host(z, z->chunks[i].addr + 4u * j), 0);
					return z->chunks[i].addr + 4u * j;
				}
		if (again == 0) {
			size_t before = z->nchunks;

			classic_zone_more_masters(z);
			if (z->nchunks == before)
				return 0;
		}
	}
	return 0;
}

uint32_t classic_zone_new_ptr(struct classic_zone *z, int32_t size, int clear)
{
	CLASSIC_ZONE_LOCKED(z);
	uint32_t at;

	z->err = 0;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	at = alloc(z, (uint32_t)size, K_PTR, 0);
	if (at && clear)
		memset(host(z, at), 0, round_up((uint32_t)size));
	return at;
}

uint32_t classic_zone_new_empty_handle(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	z->err = 0;
	uint32_t m = alloc_master(z);

	if (!m)
		z->err = CLASSIC_ERR_MEMFULL;
	return m;
}

uint32_t classic_zone_new_handle(struct classic_zone *z, int32_t size, int clear)
{
	CLASSIC_ZONE_LOCKED(z);
	uint32_t master, at, saved_pin = z->pin;

	z->err = 0;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	master = alloc_master(z);
	if (!master) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	z->pin = master;
	at = alloc(z, (uint32_t)size, K_HANDLE, master);
	z->pin = saved_pin;
	if (!at) {
		slot_of(z, master)->used = 0;
		return 0;
	}
	set_data(z, master, at);
	if (clear)
		memset(host(z, at), 0, round_up((uint32_t)size));
	return master;
}

/* the highest free block that holds need bytes gives its top need bytes to a block of that kind; NO_BLOCK if none */
static size_t take_high(struct classic_zone *z, uint32_t need, uint32_t req, uint8_t kind, uint32_t master)
{
	const uint32_t head = header_bytes(z);
	size_t i = find_free(z, need, 1);

	if (i != NO_BLOCK) {
		struct classic_zone_block *b = block_at(z, i);

		if (b->size - need >= head + MIN_BLOCK) {
			struct classic_zone_block top = { .addr = b->addr + b->size - need, .size = need, .kind = kind, .req = req, .master = master,
				.owner = CLASSIC_ZONE_RECORD };

			if (!insert_at(z, i + 1, top))
				return NO_BLOCK;
			block_at(z, i)->size -= need + head;
			put_header(z, i);
			put_header(z, i + 1);
			return i + 1;
		}
		b->kind = kind;
		b->req = req;
		b->master = master;
		b->owner = CLASSIC_ZONE_RECORD;
		put_header(z, i);
		return i;
	}
	return NO_BLOCK;
}

/* alloc, with the block at the top of the highest free block that holds it */
static uint32_t alloc_high(struct classic_zone *z, uint32_t size, uint8_t kind, uint32_t master)
{
	uint32_t need = round_up(size);
	size_t i;

	if ((i = take_high(z, need, size, kind, master)) == NO_BLOCK
		&& (!make_room(z, need) || (i = take_high(z, need, size, kind, master)) == NO_BLOCK)) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	return block_at(z, i)->addr;
}

uint32_t classic_zone_new_pinned_handle(struct classic_zone *z, int32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	uint32_t master, at, saved_pin = z->pin;

	z->err = 0;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	master = alloc_master(z);
	if (!master) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	z->pin = master;
	at = alloc_high(z, (uint32_t)size, K_HANDLE, master);
	z->pin = saved_pin;
	if (!at) {
		slot_of(z, master)->used = 0;
		return 0;
	}
	set_data(z, master, at);
	memset(host(z, at), 0, round_up((uint32_t)size));
	slot_of(z, master)->pinned = 1;
	return master;
}

uint32_t classic_zone_new_ptr_high(struct classic_zone *z, int32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	uint32_t at;

	z->err = 0;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return 0;
	}
	at = alloc_high(z, (uint32_t)size, K_PTR, 0);
	if (at)
		memset(host(z, at), 0, round_up((uint32_t)size));
	return at;
}

void classic_zone_dispose_ptr(struct classic_zone *z, uint32_t p)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i = p ? find(z, p) : NO_BLOCK;

	z->err = 0;
	if (p == 0)
		return;
	if (i == NO_BLOCK || block_at(z, i)->kind != K_PTR) {
		z->err = CLASSIC_ERR_MEMWZ;
		return;
	}
	free_block(z, i);
}

void classic_zone_dispose_handle(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	if (h == 0)
		return;
	s = used_slot(z, h);
	if (!s)
		return;
	if (s->data) {
		size_t i = find(z, s->data);

		if (i != NO_BLOCK)
			free_block(z, i);
	}
	*s = (struct classic_zone_master){ 0 };
	touch(z, h);
}

int32_t classic_zone_ptr_size(struct classic_zone *z, uint32_t p)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i = find(z, p);

	z->err = 0;
	if (p == 0 || i == NO_BLOCK || block_at(z, i)->kind != K_PTR) {
		z->err = p == 0 ? CLASSIC_ERR_NILHANDLE : CLASSIC_ERR_MEMWZ;
		return -1;
	}
	return (int32_t)block_at(z, i)->req;
}

/* GUESS Z4: a purged or empty handle is 0 bytes long, without an error */
int32_t classic_zone_handle_size(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;
	size_t i;

	z->err = 0;
	s = used_slot(z, h);
	if (!s)
		return -1;
	if (!s->data)
		return 0;
	i = find(z, s->data);
	return i == NO_BLOCK ? 0 : (int32_t)block_at(z, i)->req;
}

/* gives the block at index i the size req, in place if it can (the rest of the block, or the free block after it) */
static int resize_in_place(struct classic_zone *z, size_t i, uint32_t req)
{
	const uint32_t head = header_bytes(z);
	uint32_t need = round_up(req);
	struct classic_zone_block *b = block_at(z, i);

	if (need <= b->size) {
		if (b->size - need >= head + MIN_BLOCK) {
			struct classic_zone_block rest = { .addr = b->addr + need + head, .size = b->size - need - head, .kind = K_FREE };

			if (!insert_at(z, i + 1, rest))
				return 0;
			block_at(z, i)->size = need;
			coalesce(z, i + 1);
		}
	} else if (i + 1 < z->count && block_at(z, i + 1)->kind == K_FREE && b->size + head + block_at(z, i + 1)->size >= need) {
		struct classic_zone_block *next = block_at(z, i + 1);
		uint32_t extra = need - b->size, whole = head + next->size;

		if (whole - extra >= head + MIN_BLOCK) {
			next->addr += extra;
			next->size -= extra;
			b->size = need;
			put_header(z, i + 1);
		} else {
			b->size += whole;
			erase_at(z, i + 1);
		}
	} else {
		return 0;
	}
	block_at(z, i)->req = req;
	put_header(z, i);
	return 1;
}

/* moves the relocatable blocks in the bytes above the block at start, up to start + need, to free blocks outside that range; 0 when
   a block there cannot move, the zone ends before start + need, or there is no free block for one of them */
static int clear_above(struct classic_zone *z, uint32_t start, uint32_t need)
{
	const uint32_t head = header_bytes(z);
	uint32_t end = start + need;
	size_t j = find(z, start) + 1, k;

	if (end > block_at(z, z->count - 1)->addr + block_at(z, z->count - 1)->size)
		return 0;
	for (k = j; k < z->count && block_at(z, k)->addr - head < end; k++)
		if (block_at(z, k)->kind != K_FREE && !movable(z, block_at(z, k)))
			return 0;
	for (;;) {
		struct classic_zone_block moved, dest;
		uint32_t to = 0;

		for (k = find(z, start) + 1; k < z->count && block_at(z, k)->addr - head < end && block_at(z, k)->kind == K_FREE; k++)
			;
		if (k >= z->count || block_at(z, k)->addr - head >= end)
			return 1;
		moved = *block_at(z, k);
		/* without the slack it may hold already: what its new place adds comes on top, and the header of a 24-bit zone has four bits
		   for both together */
		moved.size = round_up(moved.req);
		for (j = 0; j < z->count; j++) {
			uint32_t from;

			dest = *block_at(z, j);
			from = dest.addr;
			if (from - head >= start && from - head < end) {
				/* the part of the free block that is in the range stays free, a block of its own if there is one */
				from = end + head;
				if (from != dest.addr && from < dest.addr + head + MIN_BLOCK)
					from = dest.addr + head + MIN_BLOCK;
			}
			if (dest.kind == K_FREE && from < dest.addr + dest.size && dest.addr + dest.size - from >= moved.size) {
				to = from;
				break;
			}
		}
		if (j == z->count)
			return 0;
		if (to != dest.addr) {
			if (!insert_at(z, j + 1, (struct classic_zone_block){ .addr = to, .size = dest.addr + dest.size - to, .kind = K_FREE }))
				return 0;
			block_at(z, j)->size = to - head - dest.addr;
			put_header(z, j);
			j++;
		}
		memmove(host(z, to), host(z, moved.addr), moved.size);
		if (block_at(z, j)->size - moved.size >= head + MIN_BLOCK) {
			if (!insert_at(z, j + 1, (struct classic_zone_block){ .addr = to + moved.size + head,
				.size = block_at(z, j)->size - moved.size - head, .kind = K_FREE }))
				return 0;
			put_header(z, j + 1);
		} else {
			moved.size = block_at(z, j)->size;
		}
		moved.addr = to;
		*block_at(z, j) = moved;
		put_header(z, j);
		set_data(z, moved.master, to);
		/* the block's old place */
		for (k = find(z, start) + 1; k < z->count; k++)
			if (block_at(z, k)->kind != K_FREE && block_at(z, k)->master == moved.master && block_at(z, k)->addr != to) {
				free_block(z, k);
				break;
			}
	}
}

/* Gives the block at start, which cannot move (a pointer or a locked handle), the size req: the relocatable blocks above it are
   moved out of the way, compacting and then purging when there is no room to move them to (Inside Macintosh: Memory, SetHandleSize and
   SetPtrSize: growing fails for a nonrelocatable or a locked block above) */
static int grow_fixed(struct classic_zone *z, uint32_t start, uint32_t req)
{
	uint32_t need = round_up(req);
	size_t p;

	if (resize_in_place(z, find(z, start), req))
		return 1;
	if (req > block_at(z, z->count - 1)->addr + block_at(z, z->count - 1)->size - start)
		return 0;
	if (!clear_above(z, start, need)) {
		compact_all(z);
		while (!clear_above(z, start, need)) {
			if ((p = next_purgeable(z)) == NO_BLOCK || !purge_block(z, p))
				return 0;
			compact_all(z);
		}
	}
	return resize_in_place(z, find(z, start), req);
}

/* MoveHHi: the relocatable block of h goes up as far as it can, to the top of the zone or to just under the first nonrelocatable or
   locked block above it, and the unlocked relocatable blocks it passes slide down into the room it leaves, in their order (Inside
   Macintosh: Memory, "Introduction to Memory Management", heap fragmentation, and MoveHHi). Nothing is purged. */
void classic_zone_move_hhi(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	const uint32_t head = header_bytes(z);
	struct classic_zone_master *s;
	struct classic_zone_block self, *list;
	size_t i, k, j, n = 0;
	uint32_t top, cursor;
	uint8_t *saved;

	z->err = 0;
	s = used_slot(z, h);
	if (!s)
		return;
	if (s->data == 0) {
		z->err = CLASSIC_ERR_NILHANDLE;
		return;
	}
	if (s->flags & CLASSIC_FLAG_LOCKED) {
		z->err = CLASSIC_ERR_MEMLOCKED;
		return;
	}
	if ((i = find(z, s->data)) == NO_BLOCK || block_at(z, i)->kind != K_HANDLE || s->pinned || block_at(z, i)->master == z->pin)
		return;
	for (k = i + 1; k < z->count && (block_at(z, k)->kind == K_FREE || movable(z, block_at(z, k))); k++)
		;
	top = block_at(z, k - 1)->addr + block_at(z, k - 1)->size;
	self = *block_at(z, i);
	if (self.addr + self.size == top)
		return;  /* already as high as it can go */
	saved = malloc(self.size);
	list = malloc((k - i + 1) * sizeof *list);
	if (!saved || !list) {
		free(saved);
		free(list);
		return;
	}
	memcpy(saved, host(z, self.addr), self.size);
	cursor = self.addr;
	for (j = i + 1; j < k; j++) {
		struct classic_zone_block b = *block_at(z, j);

		if (b.kind == K_FREE)
			continue;
		memmove(host(z, cursor), host(z, b.addr), b.size);
		b.addr = cursor;
		set_data(z, b.master, cursor);
		list[n++] = b;
		cursor += b.size + head;
	}
	if (top - self.size > cursor)
		list[n++] = (struct classic_zone_block){ .addr = cursor, .size = top - self.size - cursor - head, .kind = K_FREE };
	self.addr = top - self.size;
	memcpy(host(z, self.addr), saved, self.size);
	set_data(z, self.master, self.addr);
	list[n++] = self;
	free(saved);
	/* the entries i..k-1 of the table become the n blocks of the list: the moved blocks, at most one free block, the block itself */
	while (k - i < n) {
		if (!insert_at(z, i, list[0])) {
			free(list);
			return;
		}
		k++;
	}
	while (k - i > n) {
		erase_at(z, i);
		k--;
	}
	for (j = 0; j < n; j++)
		*block_at(z, i + j) = list[j];
	free(list);
	for (j = i; j < i + n; j++)
		put_header(z, j);
	if (i > 0 && block_at(z, i)->kind == K_FREE)
		coalesce(z, i);
}

void classic_zone_set_ptr_size(struct classic_zone *z, uint32_t p, int32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i = find(z, p);

	z->err = 0;
	if (p == 0 || i == NO_BLOCK || block_at(z, i)->kind != K_PTR) {
		z->err = p == 0 ? CLASSIC_ERR_NILHANDLE : CLASSIC_ERR_MEMWZ;
		return;
	}
	if (size < 0 || !grow_fixed(z, p, (uint32_t)size))
		z->err = CLASSIC_ERR_MEMFULL;  /* a nonrelocatable block cannot move */
}

void classic_zone_reallocate_handle(struct classic_zone *z, uint32_t h, int32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;
	uint32_t at, saved_pin = z->pin;

	z->err = 0;
	s = used_slot(z, h);
	if (!s)
		return;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return;
	}
	if (s->data) {
		if (s->flags & CLASSIC_FLAG_LOCKED) {
			z->err = CLASSIC_ERR_MEMLOCKED;
			return;
		}
		classic_zone_empty_handle(z, h);
	}
	z->pin = h;
	at = alloc(z, (uint32_t)size, K_HANDLE, h);
	z->pin = saved_pin;
	if (at)
		set_data(z, h, at);
}

void classic_zone_set_handle_size(struct classic_zone *z, uint32_t h, int32_t size)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;
	size_t i;
	uint32_t at, saved_pin = z->pin;

	z->err = 0;
	s = used_slot(z, h);
	if (!s)
		return;
	if (size < 0) {
		z->err = CLASSIC_ERR_MEMFULL;
		return;
	}
	if (!s->data) {  /* an empty handle: a new block, the purge state stays */
		classic_zone_reallocate_handle(z, h, size);
		return;
	}
	i = find(z, s->data);
	if (i == NO_BLOCK) {
		z->err = CLASSIC_ERR_MEMWZ;
		return;
	}
	if (resize_in_place(z, i, (uint32_t)size))
		return;
	if (s->flags & CLASSIC_FLAG_LOCKED) {
		if (!grow_fixed(z, s->data, (uint32_t)size))
			z->err = CLASSIC_ERR_MEMLOCKED;  /* a locked block cannot move to somewhere with more room */
		return;
	}
	z->pin = h;
	/* a pinned block (one of Darling's records, classic_zone_new_pinned_handle) moves to the top of the free space, like a new one */
	at = s->pinned ? alloc_high(z, (uint32_t)size, K_HANDLE, h) : alloc(z, (uint32_t)size, K_HANDLE, h);
	z->pin = saved_pin;
	if (!at)
		return;  /* memFullErr, the handle as it was */
	s = slot_of(z, h);
	i = find(z, s->data);  /* alloc may have compacted: the old block can have moved */
	memcpy(host(z, at), host(z, s->data), block_at(z, i)->req < (uint32_t)size ? block_at(z, i)->req : (uint32_t)size);
	free_block(z, i);
	set_data(z, h, at);
}

void classic_zone_empty_handle(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	s = used_slot(z, h);
	if (!s)
		return;
	if (s->flags & CLASSIC_FLAG_LOCKED) {
		z->err = CLASSIC_ERR_MEMPUR;
		return;
	}
	if (s->data) {
		size_t i = find(z, s->data);

		if (i != NO_BLOCK)
			free_block(z, i);
		set_data(z, h, 0);
	}
}

uint32_t classic_zone_recover_handle(struct classic_zone *z, uint32_t p)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i = p ? find(z, p) : NO_BLOCK;

	z->err = 0;
	if (i == NO_BLOCK || block_at(z, i)->kind != K_HANDLE) {
		z->err = CLASSIC_ERR_MEMWZ;
		return 0;
	}
	return block_at(z, i)->master;
}

void classic_zone_pin(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	s = used_slot(z, h);
	if (s)
		s->pinned = 1;
}

/* ---- flags ---- */

/* the flags of a master pointer changed: the header of its block has them in a 32-bit zone */
static void flags_changed(struct classic_zone *z, const struct classic_zone_master *s)
{
	size_t i;

	if (z->env->addr_mask == 0 && s->data != 0 && (i = find(z, s->data)) != NO_BLOCK)
		put_header(z, i);
}

int classic_zone_get_state(struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	s = used_slot(z, h);
	return s ? s->flags : -1;
}

void classic_zone_set_state(struct classic_zone *z, uint32_t h, uint8_t flags)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	s = used_slot(z, h);
	if (s) {
		s->flags = flags;
		touch(z, h);
		flags_changed(z, s);
	}
}

void classic_zone_set_flags(struct classic_zone *z, uint32_t h, uint8_t mask, uint8_t value)
{
	CLASSIC_ZONE_LOCKED(z);
	struct classic_zone_master *s;

	z->err = 0;
	s = used_slot(z, h);
	if (s) {
		s->flags = (uint8_t)((s->flags & ~mask) | (value & mask));
		touch(z, h);
		flags_changed(z, s);
	}
}

uint32_t classic_zone_deref(const struct classic_zone *z, uint32_t h)
{
	CLASSIC_ZONE_LOCKED(z);
	const struct classic_zone_master *s = slot_of(z, h);

	return s && s->used ? s->data : 0;
}

/* ---- reports ---- */

int32_t classic_zone_free_mem(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	const uint32_t head = header_bytes(z);
	uint32_t sum;

	z->err = 0;
	sum = z->root != NULL ? (uint32_t)(z->root->free_bytes + (uint64_t)head * z->root->nfree) : 0;
	return (int32_t)(sum != 0 ? sum - head : 0);
}

int32_t classic_zone_max_block(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	z->err = 0;
	return (int32_t)largest_free(z);
}

void classic_zone_purge_space(struct classic_zone *z, int32_t *total, int32_t *contig)
{
	CLASSIC_ZONE_LOCKED(z);
	const uint32_t head = header_bytes(z);
	uint32_t sum = 0, run = 0, best = 0;
	size_t i;

	z->err = 0;
	for (i = 0; i < z->count; i++) {
		const struct classic_zone_block *b = block_at(z, i);
		const struct classic_zone_master *s = b->kind == K_HANDLE && b->master != z->pin ? slot_of(z, b->master) : NULL;

		if (b->kind == K_FREE || (s && (s->flags & CLASSIC_FLAG_PURGEABLE) && !(s->flags & CLASSIC_FLAG_LOCKED))) {
			sum += head + b->size;
			run += head + b->size;
		} else {
			if (run > best)
				best = run;
			run = 0;
		}
	}
	if (run > best)
		best = run;
	*total = (int32_t)(sum != 0 ? sum - head : 0);
	*contig = (int32_t)(best != 0 ? best - head : 0);
}

int32_t classic_zone_max_mem(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i;

	z->err = 0;
	while ((i = next_purgeable(z)) != NO_BLOCK && purge_block(z, i))
		;
	compact_all(z);
	return (int32_t)largest_free(z);
}

int32_t classic_zone_compact(struct classic_zone *z, int32_t need)
{
	CLASSIC_ZONE_LOCKED(z);
	z->err = 0;
	if (need < 0 || largest_free(z) < (uint32_t)need)
		compact_all(z);
	return (int32_t)largest_free(z);
}

int32_t classic_zone_purge(struct classic_zone *z, int32_t need)
{
	CLASSIC_ZONE_LOCKED(z);
	z->err = 0;
	make_room(z, need < 0 ? UINT32_MAX : (uint32_t)need);
	return (int32_t)largest_free(z);
}

void classic_zone_reserve(struct classic_zone *z, int32_t need)
{
	CLASSIC_ZONE_LOCKED(z);
	z->err = 0;
	if (need < 0 || !make_room(z, round_up((uint32_t)need)))
		z->err = CLASSIC_ERR_MEMFULL;
}

/* ---- the master pointers in guest memory ---- */

/* Both run around every trap. A program rarely writes a master pointer, so a block of them (contiguous in guest memory) is compared
   with what was published and gone through only where one of the two differs, or the table has changed. */

static int unwritten(const struct classic_zone_chunk *c, const uint8_t *p)
{
	uint32_t difference = 0;
	unsigned j;

	for (j = 0; j < CLASSIC_ZONE_MASTERS; j += 4) {
		uint32_t w[4];

		memcpy(w, p + 4u * j, sizeof w);
		difference |= (w[0] ^ c->shadow[j]) | (w[1] ^ c->shadow[j + 1]) | (w[2] ^ c->shadow[j + 2]) | (w[3] ^ c->shadow[j + 3]);
	}
	return difference == 0;
}

/* takes the flag bytes a block of master pointers holds and leaves the plain addresses */
static void absorb_block(const struct classic_zone *z, struct classic_zone_chunk *c)
{
	unsigned j;

	for (j = 0; j < CLASSIC_ZONE_MASTERS; j++)
		if (c->m[j].used)
			write_master(z, &c->m[j], c->addr + 4u * j, c->m[j].data, 0);
}

#ifdef CLASSIC_ZONE_CHECK
/* For the tests: the table and the block are as going through every master pointer would have left them */
static void check_absorbed(const struct classic_zone_chunk *c, const uint8_t *p, const uint8_t *before,
	const struct classic_zone_master *was, int addr24)
{
	unsigned j;

	for (j = 0; j < CLASSIC_ZONE_MASTERS; j++) {
		const struct classic_zone_master *m = &c->m[j];
		const uint32_t v = classic_get32(before + 4u * j);

		const uint8_t theirs = (uint8_t)(v >> 24);
		const uint8_t changed = !addr24 || (m->data == 0 && v == 0) ? 0
			: (v & 0x00FFFFFFu) != m->data ? 0xFF : (uint8_t)(theirs ^ was[j].written);

		if (m->used && (m->flags != (uint8_t)((was[j].flags & ~changed) | (theirs & changed)) || classic_get32(p + 4u * j) != m->data))
			abort();
	}
}

/* For the tests: a block that is not published anew has the entries it was published with */
static void check_unchanged(const struct classic_zone_chunk *c)
{
	unsigned j;

	for (j = 0; j < CLASSIC_ZONE_MASTERS; j++) {
		const struct classic_zone_master *m = &c->m[j], *was = &c->published_m[j];

		if ((m->used != was->used || (m->used && (m->data != was->data || m->flags != was->flags))))
			abort();
	}
}
#endif

void classic_zone_absorb(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	size_t i;
	unsigned k;

	/* master pointers that are not published carry no flag bytes to read: absorbing them again would clear every block's flags */
	if (!z->published)
		return;
	z->published = 0;
	for (i = 0; i < z->nchunks; i++) {
		struct classic_zone_chunk *c = &z->chunks[i];
		uint8_t *p = host(z, c->addr);
#ifdef CLASSIC_ZONE_CHECK
		uint8_t before[MASTER_BYTES];
		struct classic_zone_master was[CLASSIC_ZONE_MASTERS];

		memcpy(before, p, MASTER_BYTES);
		memcpy(was, c->m, sizeof was);
#endif
		if (!c->changed && unwritten(c, p)) {
#ifdef CLASSIC_ZONE_CHECK
			check_unchanged(c);
#endif
			/* as published: only the flag bytes are to be taken out again */
			for (k = 0; k < 2; k++) {
				uint32_t bits;

				for (bits = c->flagged[k]; bits != 0; bits &= bits - 1u) {
					const unsigned j = 32u * k + (unsigned)__builtin_ctz(bits);

					write_master(z, &c->m[j], c->addr + 4u * j, c->m[j].data, 0);
				}
			}
		} else {
			c->changed = 1;
			absorb_block(z, c);
		}
#ifdef CLASSIC_ZONE_CHECK
		check_absorbed(c, p, before, was, z->env->addr_mask != 0);
#endif
	}
}

int classic_zone_published(const struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	return z->published;
}

void classic_zone_publish(struct classic_zone *z)
{
	CLASSIC_ZONE_LOCKED(z);
	/* with 32-bit addressing a published master pointer is the plain address, which guest memory already holds: absorb wrote it, and
	   every change since was written through at once (set_data, alloc_master) */
	const int addr24 = z->env->addr_mask != 0;
	size_t i;
	unsigned j, k;

	z->published = 1;
	for (i = 0; i < z->nchunks; i++) {
		struct classic_zone_chunk *c = &z->chunks[i];
		uint8_t *p = host(z, c->addr);

		if (c->changed) {
			/* what the block is expected to hold is what is written here, not what is read back afterwards, so that a store the
			   program makes meanwhile is seen */
			memcpy(c->shadow, p, MASTER_BYTES);
			c->flagged[0] = c->flagged[1] = 0;
			c->changed = 0;
			if (addr24)
				for (j = 0; j < CLASSIC_ZONE_MASTERS; j++) {
					struct classic_zone_master *m = &c->m[j];

					if (!m->used)
						continue;
					write_master(z, m, c->addr + 4u * j, m->data, 1);
					classic_put32((uint8_t *)&c->shadow[j], (uint32_t)m->written << 24 | m->data);
					if (m->written != 0)
						c->flagged[j / 32u] |= 1u << (j % 32u);
				}
#ifdef CLASSIC_ZONE_CHECK
			memcpy(c->published_m, c->m, sizeof c->m);
#endif
		} else {
#ifdef CLASSIC_ZONE_CHECK
			check_unchanged(c);
#endif
			for (k = 0; k < 2; k++) {
				uint32_t bits;

				for (bits = c->flagged[k]; bits != 0; bits &= bits - 1u) {
					const unsigned n = 32u * k + (unsigned)__builtin_ctz(bits);
					struct classic_zone_master *m = &c->m[n];
					const uint8_t flags = m->flags;

					/* what a call copied over a master pointer (_BlockMove) stays, as for one without flags: absorb reads it */
					if ((classic_get32(p + 4u * n) & 0x00FFFFFFu) == m->data)
						write_master(z, m, c->addr + 4u * n, m->data, 1);
					if (m->flags != flags)  /* the program's own change: the block is published anew next time */
						c->changed = 1;
				}
			}
		}
	}
}
