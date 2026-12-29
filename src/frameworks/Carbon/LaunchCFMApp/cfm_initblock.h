/* SPDX-License-Identifier: GPL-3.0-only */
/* The fragment initialization block that an initialization routine receives (GUESS L1). Mac OS Runtime Architectures names
   the block (p. 1-35) and gives no layout; Inside Macintosh: PowerPC System Software, chapter 3, "Fragment Initialization
   Block", "Fragment Location Record", "Memory Location Record" and "Disk Location Record" do. Every long and every pointer
   is a uint32_t that holds a guest address, a Boolean is a uint8_t, so the structure means the same on the 64-bit host that
   tests it and in the PowerPC guest. The fill below writes big-endian bytes at the offsets of this structure and never
   through it; the structure is what keeps the offsets honest. */
#ifndef CFM_INITBLOCK_H
#define CFM_INITBLOCK_H

#include <stddef.h>
#include <stdint.h>

enum { CFM_WHERE_IN_MEMORY = 0, CFM_WHERE_ON_DISK_FLAT = 1, CFM_WHERE_ON_DISK_SEGMENTED = 2 };  /* kInMem, ... */

struct cfm_init_block {
	uint32_t context_id;     /*  0 */
	uint32_t closure_id;     /*  4 */
	uint32_t connection_id;  /*  8 */
	uint32_t where;          /* 12: the fragment locator's kind, then its union of 12 bytes */
	union {
		struct { uint32_t address, length; uint8_t in_place; } memory;       /* MemFragment */
		struct { uint32_t file_spec, offset, length; } disk;                  /* DiskFragment */
	} location;              /* 16 */
	uint32_t lib_name;       /* 28: a Pascal string, the guest address of its length byte */
	uint32_t reserved[4];    /* 32 */
};

_Static_assert(sizeof(struct cfm_init_block) == 48, "the fragment initialization block is 48 bytes");
_Static_assert(offsetof(struct cfm_init_block, where) == 12, "where is at 12");
_Static_assert(offsetof(struct cfm_init_block, location) == 16, "the location union is at 16");
_Static_assert(sizeof(((struct cfm_init_block *)0)->location) == 12, "the union is as large as a disk fragment");
_Static_assert(offsetof(struct cfm_init_block, lib_name) == 28, "lib_name is at 28");

enum {
	CFM_INIT_BLOCK_SIZE = sizeof(struct cfm_init_block),
	CFM_INIT_NAME_MAX = 255,  /* a Pascal string holds 255 bytes */
	CFM_FSSPEC_SIZE = 70,     /* Files.h: vRefNum, parID and a Str63 */
	/* what cfm_init_block_fill writes: the block and, right after it, the length byte and the bytes of the name */
	CFM_INIT_BLOCK_AREA = CFM_INIT_BLOCK_SIZE + 1 + CFM_INIT_NAME_MAX,
};

/* Writes the block for a fragment whose container is the container_length bytes at the guest address container, and
   the Pascal string of name (cut at CFM_INIT_NAME_MAX bytes) after it, into the CFM_INIT_BLOCK_AREA bytes at b, which
   is at the guest address at. The minimal block of GUESS L1: the fragment is in memory, not in place, with the ids 1. */
void cfm_init_block_fill(uint8_t *b, uint32_t at, uint32_t container, uint32_t container_length, const char *name);

/* Replace the memory locator of a filled block. file_spec is the address of an FSSpec in guest memory. */
void cfm_init_block_disk(uint8_t *b, uint32_t file_spec, uint32_t offset, uint32_t length);

#endif
