// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_memory_manager.h"

#include <stdlib.h>
#include <string.h>

/* Toolbox Reference 1, Memory Manager, Pointers and Handles. */
#define MASTER_BASE 0xdf0000u
#define MASTER_STRIDE 8u
#define MASTER_COUNT 8192u
#define ONE_BANK 0x10000u

struct slot {
	struct iigs_mm_block block;
	struct iigs_mm_placement limits;
	uint32_t location;
	unsigned next;
};

struct range { uint32_t lower, upper; };

struct iigs_mm {
	uint64_t generation;
	struct iigs_memory *memory;
	struct slot slots[MASTER_COUNT + 1];
	uint8_t active_ids[16][256];
	struct range available[IIGS_PAGE_COUNT / 2];
	size_t available_count;
	unsigned first, highest, free_slot;
	uint32_t oom_queue[IIGS_OOM_QUEUE_CAPACITY];
	size_t oom_count;
	bool defer_reclaim;
	uint32_t vacated; /* the end of the ordinary memory that DisposeAll has freed */
};

/* Toolbox Reference 1, Memory Manager, Apple IIGS Memory Map.
 * The memory of the Super Hi-Res screen, and that of bank 1 which is copied there, is special memory: a program can ask for it,
 * and QDStartUp takes the screen.
 */
struct region {
	uint32_t lower, upper;
	bool special;
};
static const struct region ordinary = {0x020000, MASTER_BASE, false};
static const struct region regions[] = {
	{0x000800, 0x00c000, true},
	{0x010800, 0x01c000, true},
	{0x020000, MASTER_BASE, false},
	{0xe06000, 0xe0c000, false},
	{0xe12000, 0xe1c000, true},
};

static bool page_ok(const struct iigs_mm *mm, uint32_t page);

struct iigs_mm *iigs_mm_create(struct iigs_memory *memory)
{
	if (!memory || !memory->ram)
		return NULL;
	struct iigs_mm *mm = calloc(1, sizeof(*mm));
	if (mm) {
		mm->memory = memory;
		for (size_t i = 0; i < sizeof(regions) / sizeof(*regions); ++i) {
			uint32_t page = regions[i].lower >> 8;
			while (page < regions[i].upper >> 8) {
				if (!page_ok(mm, page)) {
					++page;
					continue;
				}
				uint32_t lower = page << 8;
				while (page < regions[i].upper >> 8 && page_ok(mm, page))
					++page;
				mm->available[mm->available_count++] = (struct range){lower, page << 8};
			}
		}
		memset(memory->ram + MASTER_BASE, 0, MASTER_COUNT * MASTER_STRIDE);
	}
	return mm;
}

void iigs_mm_destroy(struct iigs_mm *mm)
{
	free(mm);
}

uint8_t *iigs_mm_ram(struct iigs_mm *mm)
{
	return mm->memory->ram;
}

/* Toolbox Reference 1, Miscellaneous Tool Set, GetNewID and Figure 14-3. */
uint16_t iigs_id_new(struct iigs_mm *mm, uint16_t tag, uint16_t *id)
{
	*id = 0;
	if ((tag & 0xf000) == 0 || (tag & 0xff) != 0)
		return 0x0301;
	for (unsigned i = 1; i < 256; ++i) {
		if (!mm->active_ids[tag >> 12][i]) {
			mm->active_ids[tag >> 12][i] = 1;
			*id = (uint16_t)(tag | i);
			return 0;
		}
	}
	return 0x030b;
}

void iigs_id_delete(struct iigs_mm *mm, uint16_t id)
{
	mm->active_ids[id >> 12][id & 0xff] = 0;
}

uint16_t iigs_id_status(const struct iigs_mm *mm, uint16_t id)
{
	return mm->active_ids[id >> 12][id & 0xff] ? 0 : 0x030b;
}

/* Toolbox Reference 1, Memory Manager: the calls that take a user ID answer an invalid one with idErr, without saying what is invalid.
 * QUIRK: only zero is invalid. An ID that the User ID Manager never gave out, such as one whose main ID is zero, owns blocks like any
 * other. Evidence: a third-party program passes another value where LEStartUp takes the ID and goes on only if the call succeeds
 * (inference tier, accepted by the maintainer). Test: unissued_id in check_memory_manager.c.
 */
static bool id_valid(uint16_t id)
{
	return id != 0;
}

static uint32_t master(unsigned index)
{
	return MASTER_BASE + (index - 1) * MASTER_STRIDE;
}

static void mirror(struct iigs_mm *mm, unsigned index)
{
	uint8_t *bytes = mm->memory->ram + master(index);
	const struct iigs_mm_block *block = &mm->slots[index].block;
	iigs_write(bytes, 4, block->address);
	iigs_write(bytes + 4, 2, block->attrs);
	/* QUIRK: the two bytes after the attributes hold the user ID of the block's owner, and zero once the handle is disposed of.
	 * The manuals do not describe the field. Evidence: a third-party program reads it and passes it to NewHandle, which fails with
	 * $0207 if it holds nothing (inference tier, accepted under the maintainer's ruling on harmless guesses: the record is our own,
	 * so filling it changes nothing for other programs). Test: handle_owner in check_memory_manager.c.
	 */
	iigs_write(bytes + 6, 2, block->owner);
}

static uint16_t attributes(struct iigs_mm *mm, unsigned index)
{
	struct iigs_mm_block *block = &mm->slots[index].block;
	/* Toolbox Reference 1, HLock: guest code may directly set bit 15. */
	block->attrs |= (uint16_t)(iigs_read(mm->memory->ram + master(index) + 4, 2) & IIGS_MM_LOCKED);
	return block->attrs;
}

static unsigned slot_index(const struct iigs_mm *mm, uint32_t handle)
{
	if (handle < MASTER_BASE || handle >= MASTER_BASE + MASTER_COUNT * MASTER_STRIDE ||
		(handle - MASTER_BASE) % MASTER_STRIDE != 0)
		return 0;
	unsigned index = 1 + (handle - MASTER_BASE) / MASTER_STRIDE;
	return mm->slots[index].block.owner ? index : 0;
}

bool iigs_mm_info(struct iigs_mm *mm, uint32_t handle, struct iigs_mm_block *block)
{
	unsigned index = slot_index(mm, handle);
	if (!index)
		return false;
	attributes(mm, index);
	*block = mm->slots[index].block;
	return true;
}

static bool page_ok(const struct iigs_mm *mm, uint32_t page)
{
	return (mm->memory->page[page] &
		(IIGS_PAGE_IO | IIGS_PAGE_TRAP | IIGS_PAGE_READONLY | IIGS_PAGE_UNMAPPED)) == 0;
}

static uint32_t gap_fit(const struct iigs_mm *mm, const struct slot *request, const struct region *region,
	uint32_t lower, uint32_t upper)
{
	uint16_t attrs = request->block.attrs;
	uint32_t size = request->block.size;
	uint32_t alignment = request->limits.alignment;
	uint32_t bank = request->limits.bank_size;
	uint32_t location = request->location;
	if ((attrs & IIGS_MM_NO_SPECIAL) && region->special)
		return 0;
	if (lower < request->limits.lower)
		lower = request->limits.lower;
	if (upper > request->limits.upper)
		upper = request->limits.upper;
	if (attrs & IIGS_MM_BANK) {
		uint32_t base = location & 0xff0000u;
		if (lower < base)
			lower = base;
		/* A fixed-bank block must start in that bank. */
		if (lower >= base + ONE_BANK)
			return 0;
	}
	if ((attrs & IIGS_MM_PAGE) && alignment < 256)
		alignment = 256;
	if (!alignment)
		alignment = 1;
	if ((attrs & IIGS_MM_NO_CROSS) && !bank)
		bank = ONE_BANK;
	if (bank && size > bank)
		return 0;
	while (lower < upper && size <= upper - lower) {
		uint32_t start = (lower + alignment - 1) & ~(alignment - 1);
		if (attrs & IIGS_MM_ADDRESS) {
			if (start > location || location % alignment != 0)
				return 0;
			start = location;
		} else if (request->limits.bank_relative) {
			start = (lower & 0xff0000u) + location;
			if (start < lower)
				start += ONE_BANK;
			if (start % alignment != 0)
				return 0;
		}
		if (start >= upper || size > upper - start ||
			((attrs & IIGS_MM_BANK) && (start >> 16) != (location >> 16)))
			return 0;
		uint32_t end = start + size - 1;
		if (bank && start / bank != end / bank) {
			lower = (start / bank + 1) * bank;
		} else {
			uint32_t page = start >> 8;
			while (page <= (end >> 8) && page_ok(mm, page))
				++page;
			if (page > end >> 8)
				return start;
			lower = (page + 1) << 8;
		}
		if (attrs & IIGS_MM_ADDRESS)
			return 0;
	}
	return 0;
}

static uint32_t find_space(const struct iigs_mm *mm, const struct slot *request)
{
	unsigned index = mm->first;
	/* GUESS: programs dispose of all that has their ID, which can be their own code, and go on until they quit. What DisposeAll has freed is
	   therefore taken last. */
	if (mm->vacated) {
		uint32_t lower = mm->vacated;
		while (index && mm->slots[index].block.address < lower) {
			const struct slot *slot = &mm->slots[index];
			if (slot->block.address + slot->block.size > lower)
				lower = slot->block.address + slot->block.size;
			index = slot->next;
		}
		for (; index && mm->slots[index].block.address < MASTER_BASE; index = mm->slots[index].next) {
			const struct slot *slot = &mm->slots[index];
			uint32_t start = gap_fit(mm, request, &ordinary, lower, slot->block.address);
			if (start)
				return start;
			lower = slot->block.address + slot->block.size;
		}
		uint32_t start = gap_fit(mm, request, &ordinary, lower, MASTER_BASE);
		if (start)
			return start;
	}
	/* Prefer ordinary memory so unconstrained allocations leave bank zero available. */
	for (size_t pass = 0; pass < 2; ++pass) {
		index = mm->first;
		for (size_t i = 0; i < sizeof(regions) / sizeof(*regions); ++i) {
			const struct region *region = &regions[i];
			if ((size_t)region->special != pass)
				continue;
			uint32_t lower = region->lower;
			while (index && mm->slots[index].block.address < region->upper) {
				const struct slot *slot = &mm->slots[index];
				uint32_t start = gap_fit(mm, request, region, lower, slot->block.address);
				if (start)
					return start;
				uint32_t end = slot->block.address + slot->block.size;
				if (end > lower)
					lower = end;
				index = slot->next;
			}
			uint32_t start = gap_fit(mm, request, region, lower, region->upper);
			if (start)
				return start;
		}
	}
	return 0;
}

static void remove_live(struct iigs_mm *mm, unsigned index)
{
	unsigned *link = &mm->first;
	while (*link && *link != index)
		link = &mm->slots[*link].next;
	if (*link)
		*link = mm->slots[index].next;
	mm->slots[index].next = 0;
}

static void insert_live(struct iigs_mm *mm, unsigned index)
{
	unsigned *link = &mm->first;
	uint32_t address = mm->slots[index].block.address;
	while (*link && mm->slots[*link].block.address < address)
		link = &mm->slots[*link].next;
	mm->slots[index].next = *link;
	*link = index;
}

static void compact(struct iigs_mm *mm)
{
	/* Move toward each region's start; a move never overtakes a later block. */
	size_t region = 0;
	uint32_t lower = regions[0].lower;
	for (unsigned index = mm->first; index; index = mm->slots[index].next) {
		struct slot *slot = &mm->slots[index];
		uint32_t old = slot->block.address;
		while (old >= regions[region].upper) {
			++region;
			lower = regions[region].lower;
		}
		if (!(attributes(mm, index) & (IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_ADDRESS))) {
			uint32_t start = gap_fit(mm, slot, &regions[region], lower, old + slot->block.size);
			if (start && start < old) {
				memmove(mm->memory->ram + start, mm->memory->ram + old, slot->block.size);
				slot->block.address = start;
				mirror(mm, index);
			}
		}
		lower = slot->block.address + slot->block.size;
	}
}

static void empty(struct iigs_mm *mm, unsigned index)
{
	remove_live(mm, index);
	mm->slots[index].block.address = 0;
	mirror(mm, index);
}

static uint16_t purge(struct iigs_mm *mm, unsigned index)
{
	uint16_t attrs = attributes(mm, index);
	if (!mm->slots[index].block.address)
		return 0;
	if (attrs & IIGS_MM_LOCKED)
		return IIGS_MM_LOCK;
	if (!(attrs & IIGS_MM_PURGE))
		return IIGS_MM_UNPURGEABLE;
	empty(mm, index);
	return 0;
}

static uint32_t accommodate(struct iigs_mm *mm, const struct slot *request, unsigned keep)
{
	uint32_t start = find_space(mm, request);
	if (start || mm->defer_reclaim)
		return start;
	/* Toolbox Reference 3, Memory Manager Update, Out-of-Memory Queue. */
	compact(mm);
	start = find_space(mm, request);
	for (unsigned level = 3; !start && level > 0; --level) {
		for (unsigned index = mm->first; index;) {
			unsigned next = mm->slots[index].next;
			if (index != keep && (attributes(mm, index) & IIGS_MM_PURGE) == level * 256)
				(void)purge(mm, index);
			index = next;
		}
		compact(mm);
		start = find_space(mm, request);
	}
	return start;
}

static bool valid_placement(uint16_t attrs, uint32_t location, struct iigs_mm_placement limits)
{
	return (!(attrs & (IIGS_MM_ADDRESS | IIGS_MM_BANK)) || location < IIGS_RAM_SIZE) &&
		limits.lower <= limits.upper && limits.upper <= IIGS_RAM_SIZE &&
		limits.alignment <= ONE_BANK && (limits.alignment & (limits.alignment - 1)) == 0 &&
		limits.bank_size <= ONE_BANK && (!limits.bank_relative || location < ONE_BANK);
}

uint16_t iigs_mm_place(struct iigs_mm *mm, uint32_t size, uint16_t id, uint16_t attrs,
	uint32_t location, struct iigs_mm_placement limits, uint32_t *handle)
{
	*handle = 0;
	if (!id_valid(id))
		return IIGS_MM_ID;
	if (!valid_placement(attrs, location, limits) || size > IIGS_RAM_SIZE)
		return IIGS_MM_MEMORY;
	unsigned index = mm->free_slot;
	if (!index) {
		if (mm->highest == MASTER_COUNT)
			return IIGS_MM_MEMORY;
		index = mm->highest + 1;
	}
	struct slot request = {
		.block = { .size = size, .owner = id, .attrs = attrs },
		.limits = limits, .location = location
	};
	if (size) {
		request.block.address = accommodate(mm, &request, 0);
		if (!request.block.address)
			return IIGS_MM_MEMORY;
	}
	if (mm->free_slot)
		mm->free_slot = mm->slots[index].next;
	else
		mm->highest = index;
	request.block.generation = ++mm->generation;
	mm->slots[index] = request;
	if (request.block.address)
		insert_live(mm, index);
	mirror(mm, index);
	*handle = master(index);
	return 0;
}

uint16_t iigs_mm_allocate(struct iigs_mm *mm, uint32_t size, uint16_t id, uint16_t attrs,
	uint32_t location, uint32_t *handle)
{
	struct iigs_mm_placement limits = { .upper = IIGS_RAM_SIZE };
	return iigs_mm_place(mm, size, id, attrs, location, limits, handle);
}

uint16_t iigs_mm_dispose(struct iigs_mm *mm, uint32_t handle)
{
	unsigned index = slot_index(mm, handle);
	if (!index)
		return IIGS_MM_HANDLE;
	if (mm->slots[index].block.address)
		remove_live(mm, index);
	mm->slots[index] = (struct slot){ .next = mm->free_slot };
	mm->free_slot = index;
	mirror(mm, index);
	return 0;
}

uint32_t iigs_mm_find_handle(const struct iigs_mm *mm, uint32_t address)
{
	for (unsigned index = mm->first; index; index = mm->slots[index].next) {
		const struct iigs_mm_block *block = &mm->slots[index].block;
		if (address < block->address)
			break;
		if (address - block->address < block->size)
			return master(index);
	}
	return 0;
}

static uint32_t totals(struct iigs_mm *mm, uint8_t function)
{
	/* Toolbox Reference 1, TotalMem includes the four banks of main RAM.
	 * GUESS: this machine exposes normal banks $02-$DF as installed expansion RAM.
	 */
	if (function == 0x1d)
		return 0xe20000;
	uint32_t total = 0;
	uint32_t largest = 0;
	unsigned index = mm->first;
	for (size_t i = 0; i < mm->available_count; ++i) {
		uint32_t lower = mm->available[i].lower;
		uint32_t upper = mm->available[i].upper;
		while (index && mm->slots[index].block.address < upper) {
			const struct slot *slot = &mm->slots[index];
			uint32_t stop = slot->block.address + slot->block.size;
			uint16_t attrs = attributes(mm, index);
			bool freeable = function == 0x2f && (attrs & IIGS_MM_PURGE) && !(attrs & IIGS_MM_LOCKED);
			if (!freeable && stop > lower) {
				if (slot->block.address > lower) {
					uint32_t gap = slot->block.address - lower;
					total += gap;
					if (gap > largest)
						largest = gap;
				}
				lower = stop;
			}
			if (stop > upper)
				break;
			index = slot->next;
		}
		if (upper > lower) {
			uint32_t gap = upper - lower;
			total += gap;
			if (gap > largest)
				largest = gap;
		}
	}
	return function == 0x1c ? largest : total;
}

static bool matches(uint16_t owner, uint16_t id)
{
	/* Toolbox Reference 1, Memory Manager, User IDs; IIgs TN 17. */
	uint16_t mask = (id & 0x0f00) ? 0xffff : 0xf0ff;
	return (owner & mask) == id;
}

static void change_attrs(struct iigs_mm *mm, unsigned index, uint16_t clear, uint16_t set)
{
	uint16_t old = attributes(mm, index);
	mm->slots[index].block.attrs = (uint16_t)((old & ~clear) | set);
	mirror(mm, index);
}

static uint16_t all(struct iigs_mm *mm, uint8_t function, uint16_t id, uint16_t level)
{
	if (!id_valid(id))
		return IIGS_MM_ID;
	uint16_t error = 0;
	for (unsigned index = 1; index <= mm->highest; ++index) {
		if (!matches(mm->slots[index].block.owner, id))
			continue;
		switch (function) {
		case 0x11: {
			uint32_t end = mm->slots[index].block.address + mm->slots[index].block.size;
			if (mm->slots[index].block.address >= ordinary.lower && end <= ordinary.upper && end > mm->vacated)
				mm->vacated = end;
			(void)iigs_mm_dispose(mm, master(index));
			break;
		}
		case 0x13: {
			uint16_t status = purge(mm, index);
			/* GUESS: return the first error if several blocks cannot be purged. */
			if (status && !error)
				error = status;
			break;
		}
		case 0x21: change_attrs(mm, index, 0, IIGS_MM_LOCKED); break;
		case 0x23: change_attrs(mm, index, IIGS_MM_LOCKED, 0); break;
		case 0x25: change_attrs(mm, index, IIGS_MM_PURGE, (uint16_t)((level & 3) << 8)); break;
		}
	}
	return error;
}

static uint16_t replace(struct iigs_mm *mm, unsigned index, struct slot request)
{
	if (request.block.size > IIGS_RAM_SIZE ||
		!valid_placement(request.block.attrs, request.location, request.limits))
		return IIGS_MM_MEMORY;
	if (request.block.size) {
		request.block.address = accommodate(mm, &request, index);
		if (!request.block.address)
			return IIGS_MM_MEMORY;
	}
	request.block.generation = mm->slots[index].block.generation;
	mm->slots[index] = request;
	if (request.block.address)
		insert_live(mm, index);
	mirror(mm, index);
	return 0;
}

static bool grow_in_place(struct iigs_mm *mm, const struct slot *slot, const struct slot *request)
{
	uint32_t old = slot->block.address;
	for (size_t i = 0; i < sizeof(regions) / sizeof(*regions); ++i) {
		const struct region *region = &regions[i];
		if (old < region->lower || old >= region->upper)
			continue;
		uint32_t upper = region->upper;
		if (slot->next && mm->slots[slot->next].block.address < upper)
			upper = mm->slots[slot->next].block.address;
		return gap_fit(mm, request, region, old, upper) == old;
	}
	return false;
}

static uint16_t resize(struct iigs_mm *mm, unsigned index, uint32_t size)
{
	struct slot *slot = &mm->slots[index];
	uint32_t old_size = slot->block.size;
	if (!slot->block.address)
		return IIGS_MM_EMPTY;
	if (size <= old_size) {
		slot->block.size = size;
		if (!size)
			empty(mm, index);
		return 0;
	}
	if (size > IIGS_RAM_SIZE)
		return IIGS_MM_MEMORY;
	struct slot request = *slot;
	request.block.attrs = attributes(mm, index);
	request.block.size = size;
	if (grow_in_place(mm, slot, &request)) {
		slot->block.size = size;
		return 0;
	}
	if (request.block.attrs & (IIGS_MM_ADDRESS | IIGS_MM_FIXED | IIGS_MM_LOCKED))
		return IIGS_MM_LOCK;
	uint32_t start = accommodate(mm, &request, index);
	/* Compaction may have opened space next to the original block. */
	if (grow_in_place(mm, slot, &request)) {
		slot->block.size = size;
		return 0;
	}
	if (!start)
		return IIGS_MM_MEMORY;
	memmove(mm->memory->ram + start, mm->memory->ram + slot->block.address, old_size);
	remove_live(mm, index);
	slot->block.address = start;
	slot->block.size = size;
	insert_live(mm, index);
	mirror(mm, index);
	return 0;
}

static uint16_t copy(struct iigs_mm *mm, uint8_t function, const uint32_t *args)
{
	uint32_t address[] = {args[0], args[1]};
	for (unsigned i = 0; i < 2; ++i) {
		bool handle = i == 0 ? (function == 0x29 || function == 0x2a) :
			(function == 0x28 || function == 0x2a);
		if (handle) {
			unsigned index = slot_index(mm, address[i]);
			if (!index)
				return IIGS_MM_HANDLE;
			address[i] = mm->slots[index].block.address;
			if (!address[i])
				return IIGS_MM_EMPTY;
		}
		if (!iigs_guest_range(mm->memory, address[i], args[2], i != 0))
			return IIGS_MM_MEMORY;
	}
	return iigs_guest_write(mm->memory, address[1], mm->memory->ram + address[0], args[2])
		? 0 : IIGS_MM_MEMORY;
}

/* Toolbox Reference 3, Memory Manager Update, Out-of-Memory Queue, Figure 36-1. */
bool iigs_mm_oom_valid(const struct iigs_mm *mm, uint32_t addr)
{
	if (!iigs_range(addr, 9))
		return false;
	for (uint32_t page = addr >> 8; page <= (addr + 8) >> 8; ++page) {
		if (!page_ok(mm, page))
			return false;
	}
	return iigs_read(mm->memory->ram + addr + 4, 4) == 0xa55a0000u;
}

bool iigs_mm_oom_registered(const struct iigs_mm *mm, uint32_t address)
{
	for (size_t i = 0; i < mm->oom_count; ++i) {
		if (mm->oom_queue[i] == address)
			return true;
	}
	return false;
}

size_t iigs_mm_oom_snapshot(const struct iigs_mm *mm, uint32_t *addresses)
{
	memcpy(addresses, mm->oom_queue, mm->oom_count * sizeof(*addresses));
	return mm->oom_count;
}

static uint16_t oom_change(struct iigs_mm *mm, uint8_t function, uint32_t addr)
{
	if (!iigs_mm_oom_valid(mm, addr))
		return 0x0381;
	size_t index = 0;
	while (index < mm->oom_count && mm->oom_queue[index] != addr)
		++index;
	if (function == 0x0d) {
		if (index == mm->oom_count)
			return 0x0380;
		uint32_t next = index + 1 < mm->oom_count ? mm->oom_queue[index + 1] : 0;
		if (index && iigs_mm_oom_valid(mm, mm->oom_queue[index - 1]))
			iigs_write(mm->memory->ram + mm->oom_queue[index - 1], 4, next);
		--mm->oom_count;
		memmove(mm->oom_queue + index, mm->oom_queue + index + 1,
			(mm->oom_count - index) * sizeof(*mm->oom_queue));
		iigs_write(mm->memory->ram + addr, 4, 0);
	} else if (index == mm->oom_count) {
		/* GUESS: repeated registration leaves an existing entry in place.
		 * Bound registration to keep guest callback snapshots finite.
		 */
		if (mm->oom_count == IIGS_OOM_QUEUE_CAPACITY)
			return IIGS_MM_MEMORY;
		iigs_write(mm->memory->ram + addr, 4, mm->oom_count ? mm->oom_queue[0] : 0);
		memmove(mm->oom_queue + 1, mm->oom_queue, mm->oom_count * sizeof(*mm->oom_queue));
		mm->oom_queue[0] = addr;
		++mm->oom_count;
	}
	return 0;
}

uint16_t iigs_mm_call(struct iigs_mm *mm, uint8_t function, uint32_t caller,
	const uint32_t *args, uint32_t *result)
{
	*result = 0;
	switch (function) {
	case 0x01: case 0x05:
		memset(mm->slots, 0, sizeof(mm->slots));
		memset(mm->memory->ram + MASTER_BASE, 0, MASTER_COUNT * MASTER_STRIDE);
		mm->first = mm->highest = mm->free_slot = 0;
		mm->vacated = 0;
		mm->oom_count = 0;
		return 0;
	case 0x02: {
		unsigned index = slot_index(mm, iigs_mm_find_handle(mm, caller));
		if (!index)
			return IIGS_MM_ID;
		*result = mm->slots[index].block.owner & 0xf0ffu;
		return 0;
	}
	case 0x03: return 0;
	case 0x04:
		*result = IIGS_MM_VERSION;
		return 0;
	case 0x06: *result = 1; return 0;
	case 0x09:
		return iigs_mm_allocate(mm, args[0], (uint16_t)args[1], (uint16_t)args[2], args[3], result);
	case 0x0c: case 0x0d: return oom_change(mm, function, args[0]);
	case 0x11: case 0x13: case 0x21: case 0x23:
		return all(mm, function, (uint16_t)args[0], 0);
	case 0x25: return all(mm, function, (uint16_t)args[1], (uint16_t)args[0]);
	case 0x10: return iigs_mm_dispose(mm, args[0]);
	case 0x1a: *result = iigs_mm_find_handle(mm, args[0]); return 0;
	case 0x1b: case 0x1c: case 0x1d: case 0x2f:
		*result = totals(mm, function);
		return 0;
	case 0x1f: compact(mm); return 0;
	case 0x28: case 0x29: case 0x2a: case 0x2b:
		return copy(mm, function, args);
	}

	unsigned index = slot_index(mm, args[function == 0x0a ? 4 :
		(function == 0x19 || function == 0x24 ? 1 : 0)]);
	if (!index)
		return IIGS_MM_HANDLE;
	struct slot *slot = &mm->slots[index];
	switch (function) {
	case 0x0a:
		if (slot->block.address)
			return IIGS_MM_NOT_EMPTY;
		if (!id_valid((uint16_t)args[1]))
			return IIGS_MM_ID;
		return replace(mm, index, (struct slot){
			.block = { .size = args[0], .owner = (uint16_t)args[1], .attrs = (uint16_t)args[2] },
			.location = args[3], .limits = { .upper = IIGS_RAM_SIZE }
		});
	case 0x0b:
		if (slot->block.address)
			return IIGS_MM_NOT_EMPTY;
		if (attributes(mm, index) & (IIGS_MM_ADDRESS | IIGS_MM_BANK))
			return IIGS_MM_ATTR;
		return replace(mm, index, *slot);
	case 0x12: return purge(mm, index);
	case 0x18: *result = slot->block.size; return 0;
	case 0x19: return resize(mm, index, args[0]);
	case 0x1e: return 0;
	case 0x20: change_attrs(mm, index, 0, IIGS_MM_LOCKED); return 0;
	case 0x22: change_attrs(mm, index, IIGS_MM_LOCKED, 0); return 0;
	case 0x24: change_attrs(mm, index, IIGS_MM_PURGE, (uint16_t)((args[0] & 3) << 8)); return 0;
	default: return IIGS_MM_ATTR;
	}
}

uint16_t iigs_mm_try(struct iigs_mm *mm, uint8_t function, uint32_t caller,
	const uint32_t *args, uint32_t *result, bool reclaim)
{
	bool previous = mm->defer_reclaim;
	mm->defer_reclaim = !reclaim;
	uint16_t error = iigs_mm_call(mm, function, caller, args, result);
	mm->defer_reclaim = previous;
	return error;
}
