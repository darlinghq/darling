// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Memory Manager of the Apple IIgs (Toolbox Reference 1, chapter 12, and 3, chapter 36): blocks of the guest's memory, with
// their handles in the guest's memory too, and the user IDs of the Miscellaneous Tool Set that own them.
#ifndef IIGS_MEMORY_MANAGER_H
#define IIGS_MEMORY_MANAGER_H

#include "iigs_guest.h"

#include <stddef.h>

enum iigs_mm_attr {
	IIGS_MM_BANK = 0x0001, IIGS_MM_ADDRESS = 0x0002, IIGS_MM_PAGE = 0x0004,
	IIGS_MM_NO_SPECIAL = 0x0008, IIGS_MM_NO_CROSS = 0x0010,
	IIGS_MM_PURGE = 0x0300, IIGS_MM_FIXED = 0x4000, IIGS_MM_LOCKED = 0x8000
};

enum iigs_mm_error {
	IIGS_MM_MEMORY = 0x0201, IIGS_MM_EMPTY = 0x0202, IIGS_MM_NOT_EMPTY = 0x0203,
	IIGS_MM_LOCK = 0x0204, IIGS_MM_UNPURGEABLE = 0x0205, IIGS_MM_HANDLE = 0x0206,
	IIGS_MM_ID = 0x0207, IIGS_MM_ATTR = 0x0208
};

#define IIGS_MM_VERSION 0x0301u /* Technical Note 100 */

struct iigs_mm;
struct iigs_mm_block {
	uint32_t address, size;
	uint16_t owner, attrs;
	uint64_t generation; /* identity across a master pointer being freed and reused */
};

struct iigs_mm *iigs_mm_create(struct iigs_memory *memory);
void iigs_mm_destroy(struct iigs_mm *mm);
uint16_t iigs_id_new(struct iigs_mm *mm, uint16_t tag, uint16_t *id);
void iigs_id_delete(struct iigs_mm *mm, uint16_t id);
uint16_t iigs_id_status(const struct iigs_mm *mm, uint16_t id);
uint16_t iigs_mm_allocate(struct iigs_mm *mm, uint32_t size, uint16_t id, uint16_t attrs,
	uint32_t location, uint32_t *handle);
uint16_t iigs_mm_dispose(struct iigs_mm *mm, uint32_t handle);
bool iigs_mm_info(struct iigs_mm *mm, uint32_t handle, struct iigs_mm_block *block);
uint32_t iigs_mm_find_handle(const struct iigs_mm *mm, uint32_t address);
/* A call of the tool set: its function number (the high byte of the call's), the address it is called from, which tells MMStartUp the
 * program's ID, and up to five parameters in the order in which the manual declares them. Returns the tool error or 0.
 */
uint16_t iigs_mm_call(struct iigs_mm *mm, uint8_t function, uint32_t caller,
	const uint32_t *args, uint32_t *result);

/* Limits of a block that the attributes cannot express. The loader needs them. */
struct iigs_mm_placement {
	uint32_t alignment, bank_size, lower, upper;
	bool bank_relative;
};

uint16_t iigs_mm_place(struct iigs_mm *mm, uint32_t size, uint16_t id, uint16_t attrs,
	uint32_t location, struct iigs_mm_placement limits, uint32_t *handle);
uint8_t *iigs_mm_ram(struct iigs_mm *mm);

/* The out-of-memory queue (Toolbox Reference 3, Memory Manager Update) */
#define IIGS_OOM_QUEUE_CAPACITY 256u
size_t iigs_mm_oom_snapshot(const struct iigs_mm *mm, uint32_t *addresses);
bool iigs_mm_oom_valid(const struct iigs_mm *mm, uint32_t address);
bool iigs_mm_oom_registered(const struct iigs_mm *mm, uint32_t address);
/* The same, but without reclaim a call that needs memory does not compact or purge: it fails. */
uint16_t iigs_mm_try(struct iigs_mm *mm, uint8_t function, uint32_t caller,
	const uint32_t *args, uint32_t *result, bool reclaim);

#endif
