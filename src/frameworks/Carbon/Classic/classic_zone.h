/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The application zone of a 68K application that runs with 24-bit addressing: a Memory Manager heap of its own in one
   region of guest memory below 16 MiB, because a block above 16 MiB cannot be reached by a 24-bit address (classic_mem.h
   serves the 32-bit applications with Darling's malloc'd handles).

   Sources: Inside Macintosh volume II, "The Memory Manager" (heap zones, relocatable and nonrelocatable blocks, master
   pointers, locking, purging, compaction, MemError values) and Inside Macintosh: Memory (HGetState, HSetState and the
   attribute bits). The master pointer of a relocatable block is a long word whose low 24 bits are the block's address and
   whose high byte holds the flags: bit 7 locked, bit 6 purgeable, bit 5 resource (volume II, "Master Pointers").

   Every block has the header that Inside Macintosh: Memory describes ("Block Headers") in front of its contents: 8 bytes with 24-bit
   addressing, 12 with 32-bit, with the tag, the flags, the size correction, the physical size and the zone pointer or the relative
   handle. Applications are told not to use it, but one that indexes a table with a small negative number reads it: two pointer
   blocks of one size have the same header, for example. The zone itself works on a table on the host (in address order) and
   only writes the headers, so a program that overwrites one does no harm to the heap (GUESS Z1). A block's contents are at least 4
   bytes and a multiple of 4. Allocation is first fit; when nothing fits the zone compacts (slides unlocked
   relocatable blocks down over free space) and then purges purgeable unlocked blocks one at a time, and fails with
   memFullErr when that is not enough (GUESS Z2: the order inside the documented rules).

   The flags. The 68K sets and clears them with BSET and BCLR on the high byte of a master pointer, so the zone keeps the
   truth in a table and writes the master pointers out (classic_zone_publish) before 68K code runs and reads the flag bytes
   back (classic_zone_absorb) when a trap is entered. Between the two, the host sees a master pointer that is the address
   alone, which is what Darling's Carbon code that dereferences a handle expects. A purged or empty handle's master pointer
   is NIL, flags included, and its purgeable bit stays in the table (GUESS Z3).

   The master pointer in guest memory always holds the block's address as the zone changes it (a handle made inside a trap is
   dereferenceable by the host at once); the flag byte is added by publish and taken away by absorb.

   Addresses are guest addresses; the host pointer of one is classic_glue_env's cg_host. A function that fails leaves the
   Memory Manager error in z->err (0 when it succeeded). */
#ifndef CLASSIC_ZONE_H
#define CLASSIC_ZONE_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "classic_glue.h"

#define CLASSIC_FLAG_LOCKED 0x80u
#define CLASSIC_FLAG_PURGEABLE 0x40u
#define CLASSIC_FLAG_RESOURCE 0x20u
#define CLASSIC_FLAGS_DEFINED (CLASSIC_FLAG_LOCKED | CLASSIC_FLAG_PURGEABLE | CLASSIC_FLAG_RESOURCE)

/* MemError values (volume II, "Memory Manager Routines") */
#define CLASSIC_ERR_MEMFULL (-108)
#define CLASSIC_ERR_NILHANDLE (-109)
#define CLASSIC_ERR_MEMWZ (-111)
#define CLASSIC_ERR_MEMPUR (-112)
#define CLASSIC_ERR_MEMSC (-116)
#define CLASSIC_ERR_MEMLOCKED (-117)

#define CLASSIC_ZONE_MIN 64u  /* the least size of a zone */
#define CLASSIC_ZONE_MASTERS 64u  /* master pointers in one MoreMasters block (volume II: 64) */

struct classic_zone_block {
	uint32_t addr, size;  /* the block's contents (the header is in front of them), a multiple of 4 bytes */
	uint32_t req;         /* the size the program asked for */
	uint32_t master;      /* a relocatable block's master pointer, else 0 */
	uint8_t kind;
	uint8_t owner;        /* CLASSIC_ZONE_PROGRAM, _RECORD (alloc from the top) or _HELD (above a lowered limit) */
};
enum { CLASSIC_ZONE_PROGRAM, CLASSIC_ZONE_RECORD, CLASSIC_ZONE_HELD };

struct classic_zone_master {
	uint32_t data;  /* the block's address; 0 for a purged or empty handle */
	uint8_t flags, used;
	uint8_t written;  /* the flag byte the zone last wrote into the master pointer */
	uint8_t pinned;  /* compaction leaves the block where it is (classic_zone_pin); the program does not see it */
};

struct classic_zone_chunk {
	uint32_t addr;  /* the 64 master pointers, a nonrelocatable block of the zone */
	struct classic_zone_master m[CLASSIC_ZONE_MASTERS];
	/* The block in guest memory as it was last published: while it still holds these bytes the program has written none of them */
	uint32_t shadow[CLASSIC_ZONE_MASTERS];
	uint32_t flagged[2];  /* 24-bit: the master pointers that are published with a flag byte, one bit each */
	uint8_t changed;  /* the table differs from what was published: absorb and publish go through every master pointer */
#ifdef CLASSIC_ZONE_CHECK
	struct classic_zone_master published_m[CLASSIC_ZONE_MASTERS];
#endif
};

struct classic_zone_warning {
	struct classic_zone_warning *next;
	uint32_t master, token, size;
	uint8_t bytes[];
};

struct classic_zone {
	const struct classic_glue_env *env;
	uint32_t base, size, reserve;  /* the region's guest address, the part that is the zone now, the part that is mapped */
	uint32_t record;  /* the guest address of the zone record, which the block headers refer to; 0 before classic_zone_set_record: base */
	struct classic_zone_node *root;  /* the blocks (classic_zone.c) */
	size_t count;
	uint32_t random;
	struct classic_zone_chunk *chunks;
	size_t nchunks, cap_chunks;
	size_t free_chunk;  /* no chunk before this one has an unused master pointer */
	uint32_t pin;  /* a master pointer that compaction and purging leave alone (the block being grown) */
	int published;  /* the master pointers in guest memory carry their flag bytes (between publish and absorb) */
	/* NULL, or asked before a block is purged whether a warning is due for it (the Resource Manager's purge warning procedure,
	   SetResPurge): 0 if not, else a token that the warning carries. It runs under the zones' lock and may only look things up. The warning,
	   with a copy of the block's bytes, is queued (classic_zone_take_warning). */
	uint32_t (*purge_due)(void *ctx, uint32_t master);
	void *purge_ctx;
	/* set by the owner: no block moves for the sake of another (a PowerPC program's heap, where Darling's frameworks may hold a
	   dereferenced pointer over an allocation). A block still moves when its own size changes. */
	uint8_t still;
	uint32_t held;  /* the logical size, when a shrink had to leave Darling's records above it in place; else 0 */
	int16_t err;
};

/* The zones' tables are shared by all the threads of the program, so whoever reads or changes them holds the zones' lock: every function
   below that takes a zone does so itself, and a caller that needs the zone to stay as it is between two of them does it around both. It may
   be taken again by the thread that has it, and NULL has nothing to take.

   The lock is a leaf: whoever holds it takes no other lock and calls nothing that does (the engine's, the Resource Manager's and the other
   frameworks', logging). A thread may take it with any of those held. */
struct classic_zone_lock {
	int held;
};

struct classic_zone_lock classic_zone_lock(const struct classic_zone *z);
void classic_zone_unlock(struct classic_zone_lock *lock);
/* whether the calling thread holds it */
int classic_zone_held_here(void);

/* The oldest queued purge warning, which is the caller's to free, or NULL; and whether there is one */
struct classic_zone_warning *classic_zone_take_warning(void);
int classic_zone_warnings_pending(void);

/* The checking build stops where a lock or a framework is entered with the zones' lock held */
#ifdef CLASSIC_ZONE_CHECK
#define CLASSIC_ZONE_NOT_HELD() do { if (classic_zone_held_here()) abort(); } while (0)
#else
#define CLASSIC_ZONE_NOT_HELD() ((void)0)
#endif

/* Holds the lock until the end of the enclosing block */
#define CLASSIC_ZONE_LOCKED(z) \
	struct classic_zone_lock zone_held __attribute__((cleanup(classic_zone_unlock), unused)) = classic_zone_lock(z)

/* The zone is the size bytes at guest address base of the reserve mapped there (size <= reserve). 1 on success. */
int classic_zone_init(struct classic_zone *z, const struct classic_glue_env *env, uint32_t base, uint32_t reserve, uint32_t size);
void classic_zone_free(struct classic_zone *z);
/* The zone record is at this guest address: the zone pointers and relative handles of the block headers are for it */
void classic_zone_set_record(struct classic_zone *z, uint32_t record);
/* Moves the end of the zone within the reserve (SetApplLimit). 0, with memFullErr, if blocks are above the new end. */
int classic_zone_resize(struct classic_zone *z, uint32_t size);
int classic_zone_owns(const struct classic_zone *z, uint32_t address);

/* The new block's address (a handle: its master pointer's address), 0 with z->err set */
uint32_t classic_zone_new_ptr(struct classic_zone *z, int32_t size, int clear);
uint32_t classic_zone_new_handle(struct classic_zone *z, int32_t size, int clear);
uint32_t classic_zone_new_empty_handle(struct classic_zone *z);
void classic_zone_dispose_ptr(struct classic_zone *z, uint32_t p);
void classic_zone_dispose_handle(struct classic_zone *z, uint32_t h);
/* The size, or -1 with z->err set */
int32_t classic_zone_ptr_size(struct classic_zone *z, uint32_t p);
int32_t classic_zone_handle_size(struct classic_zone *z, uint32_t h);
void classic_zone_set_ptr_size(struct classic_zone *z, uint32_t p, int32_t size);
void classic_zone_set_handle_size(struct classic_zone *z, uint32_t h, int32_t size);
/* MoveHHi: moves the relocatable block of h as high in the zone as it can go; memLockedErr for a locked block, nilHandleErr for an
   empty handle */
void classic_zone_move_hhi(struct classic_zone *z, uint32_t h);
/* EmptyHandle: frees the block and leaves the handle NIL, purgeable bit kept; ReallocateHandle: gives an empty handle a block */
void classic_zone_empty_handle(struct classic_zone *z, uint32_t h);
void classic_zone_reallocate_handle(struct classic_zone *z, uint32_t h, int32_t size);
/* RecoverHandle: the handle of a relocatable block's address, 0 if it is none */
uint32_t classic_zone_recover_handle(struct classic_zone *z, uint32_t p);

/* Keeps compaction from moving the block of the handle h, for a handle whose block Darling's own code holds a pointer to while it works.
   It is not the lock flag: HGetState says the handle is unlocked, and the program's SetHandleSize may move it, as on a Mac, where such
   records (a TERec and its text, for one) are ordinary unlocked handles. */
void classic_zone_pin(struct classic_zone *z, uint32_t h);
/* NewHandleClear of a handle that is pinned from the start, with its block taken from the top of the highest free block that holds it, as
   blocks that stay put for a long time are kept out of the way of the program's own (Inside Macintosh: Memory, "Introduction to Memory
   Management", heap fragmentation: locked relocatable blocks at the top of the heap) */
uint32_t classic_zone_new_pinned_handle(struct classic_zone *z, int32_t size);
/* NewPtrClear with the block at the top of the highest free block that holds it, for blocks of Darling's own that the program does not see */
uint32_t classic_zone_new_ptr_high(struct classic_zone *z, int32_t size);
/* The flags byte (-1 with z->err set for a bad handle), and sets it whole, or the bits of mask to value */
int classic_zone_get_state(struct classic_zone *z, uint32_t h);
void classic_zone_set_state(struct classic_zone *z, uint32_t h, uint8_t flags);
void classic_zone_set_flags(struct classic_zone *z, uint32_t h, uint8_t mask, uint8_t value);
/* The address a handle holds now (0 for an empty one) */
uint32_t classic_zone_deref(const struct classic_zone *z, uint32_t h);

void classic_zone_more_masters(struct classic_zone *z);
/* The sizes are of block contents: the header that a free block's first new block needs is not counted. FreeMem; MaxMem (the largest block after compacting and purging everything that may be purged); CompactMem(need) and
   PurgeMem(need) return the largest contiguous free block they reach, and stop as soon as it is at least need */
int32_t classic_zone_free_mem(struct classic_zone *z);
int32_t classic_zone_max_mem(struct classic_zone *z);
/* MaxBlock: the largest free block as the zone is, with no compaction or purging. PurgeSpace: the free bytes there would be after purging every
   purgeable unlocked block, and the largest contiguous run of them (free blocks and purgeable unlocked relocatable blocks next to each other),
   nothing purged or moved. */
int32_t classic_zone_max_block(struct classic_zone *z);
void classic_zone_purge_space(struct classic_zone *z, int32_t *total, int32_t *contig);
int32_t classic_zone_compact(struct classic_zone *z, int32_t need);
int32_t classic_zone_purge(struct classic_zone *z, int32_t need);
/* ReserveMem: makes a free block of need bytes, by compacting and purging */
void classic_zone_reserve(struct classic_zone *z, int32_t need);

/* absorb: the flag bytes the 68K stored into the master pointers become the zone's flags and the master pointers become the
   plain addresses; publish: the master pointers get their flag bytes again. Both before and after every trap. */
void classic_zone_absorb(struct classic_zone *z);
void classic_zone_publish(struct classic_zone *z);
int classic_zone_published(const struct classic_zone *z);

#endif
