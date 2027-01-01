// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Memory Manager: its calls by the manual, and a model that makes random calls and compares every block after each.
#include "iigs_test.h"

/* QUIRK: only zero is an invalid user ID (see id_valid in iigs_memory_manager.c). */
static void unissued_id(void)
{
	struct machine m = machine();
	uint32_t handle;
	CHECK(call(&m, 0x09, 0x100, 0, 0, 0, 0, &handle) == IIGS_MM_ID);
	CHECK(call(&m, 0x11, 0, 0, 0, 0, 0, NULL) == IIGS_MM_ID);
	/* A main ID of zero, which the User ID Manager never gives. */
	CHECK(call(&m, 0x09, 0x100, 0x1200, 0, 0, 0, &handle) == 0 && handle);
	CHECK(call(&m, 0x12, handle, 0, 0, 0, 0, NULL) == IIGS_MM_UNPURGEABLE);
	CHECK(call(&m, 0x19, 0, handle, 0, 0, 0, NULL) == 0);
	CHECK(call(&m, 0x0a, 0x80, 0, 0, 0, handle, NULL) == IIGS_MM_ID);
	CHECK(call(&m, 0x0a, 0x80, 0x1300, 0, 0, handle, NULL) == 0);
	CHECK(call(&m, 0x11, 0x1300, 0, 0, 0, 0, NULL) == 0);
	CHECK(call(&m, 0x18, handle, 0, 0, 0, 0, NULL) == IIGS_MM_HANDLE);
	destroy(&m);
}

/* Native code's access to the guest's memory */
static unsigned shadowed;
static void count_shadow(void *context, uint32_t address, uint8_t value)
{
	const struct iigs_memory *memory = context;
	CHECK(memory->ram[address] == value);
	++shadowed;
}

static void guest_contract(void)
{
	struct machine m = machine();
	uint8_t bytes[16];
	memset(bytes, 0x5a, sizeof(bytes));
	m.memory->context = m.memory;
	m.memory->shadow_write = count_shadow;
	m.memory->page[0x0301] = IIGS_PAGE_SHADOW;
	CHECK(iigs_guest_write(m.memory, 0x0300f8, bytes, 16) && shadowed == 8);
	CHECK(m.memory->ram[0x0300f8] == 0x5a && m.memory->ram[0x030107] == 0x5a && !m.memory->ram[0x030108]);
	m.memory->page[0x0301] = IIGS_PAGE_READONLY;
	CHECK(!iigs_guest_write(m.memory, 0x0300f0, bytes, 17) && m.memory->ram[0x0300f0] == 0);
	CHECK(iigs_guest_read(m.memory, 0x030100, bytes, 16));
	m.memory->page[0x0301] = IIGS_PAGE_IO;
	CHECK(!iigs_guest_read(m.memory, 0x0300f8, bytes, 16));
	CHECK(iigs_guest_read(m.memory, 0xfffff0, bytes, 16) && !iigs_guest_read(m.memory, 0xfffff1, bytes, 16));
	CHECK(!iigs_guest_read(m.memory, IIGS_RAM_SIZE, bytes, 1));
	destroy(&m);
}

static void memory_contract(void)
{
	struct machine m = machine();
	uint16_t other;
	CHECK(iigs_id_new(m.mm, 0x0400, &other) == 0x0301);
	CHECK(iigs_id_new(m.mm, 0x1101, &other) == 0x0301);
	CHECK(iigs_id_new(m.mm, 0x1200, &other) == 0);
	CHECK((other & 0xff) != (m.id & 0xff));
	CHECK(iigs_id_status(m.mm, (uint16_t)(other ^ 0x0b00)) == 0);
	iigs_id_delete(m.mm, (uint16_t)(other ^ 0x0500));
	CHECK(iigs_id_status(m.mm, other) == 0x030b);
	CHECK(iigs_mm_allocate(m.mm, 1, 0, 0, 0, &(uint32_t){0}) == IIGS_MM_ID);
	/* The memory of the video pages is given to a program that names the address, and to no other. */
	static const struct { uint32_t address, size; } special[] = {{0x012000, 0x8000}, {0xe12000, 0x8000}};
	for (unsigned i = 0; i < 2; ++i) {
		uint32_t handle, again;
		CHECK(iigs_mm_allocate(m.mm, special[i].size, m.id, IIGS_MM_ADDRESS | IIGS_MM_NO_SPECIAL, special[i].address, &handle));
		CHECK(!iigs_mm_allocate(m.mm, special[i].size, m.id, IIGS_MM_ADDRESS, special[i].address, &handle));
		CHECK(iigs_mm_allocate(m.mm, 0x100, m.id, IIGS_MM_ADDRESS, special[i].address + 0x1000, &again));
		CHECK(!iigs_mm_dispose(m.mm, handle));
	}

	uint32_t first, second, fixed, ptr;
	CHECK(iigs_mm_allocate(m.mm, 0x500, m.id, IIGS_MM_NO_SPECIAL, 0, &first) == 0);
	CHECK(iigs_mm_allocate(m.mm, 0x200, (uint16_t)(m.id | 0x0300),
		IIGS_MM_NO_SPECIAL | IIGS_MM_PAGE | IIGS_MM_NO_CROSS | 0x0200, 0, &second) == 0);
	CHECK(iigs_mm_allocate(m.mm, 0x100, (uint16_t)(m.id | 0x0300),
		IIGS_MM_ADDRESS | IIGS_MM_FIXED, 0x036000, &fixed) == 0);
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(m.mm, second, &block));
	uint32_t address = block.address;
	memset(m.memory->ram + address, 0x7d, block.size);
	CHECK(iigs_mm_dispose(m.mm, first) == 0);
	m.memory->ram[second + 5] |= 0x80;
	CHECK(call(&m, 0x1f, 0, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_mm_info(m.mm, second, &block) && block.address == address);
	CHECK(call(&m, 0x12, second, 0, 0, 0, 0, NULL) == IIGS_MM_LOCK);
	CHECK(call(&m, 0x22, second, 0, 0, 0, 0, NULL) == 0);
	CHECK(call(&m, 0x1f, 0, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_mm_info(m.mm, second, &block) && block.address < address);
	CHECK(m.memory->ram[block.address] == 0x7d && m.memory->ram[block.address + 0x1ff] == 0x7d);
	CHECK(call(&m, 0x1a, block.address + 1, 0, 0, 0, 0, &ptr) == 0 && ptr == second);
	CHECK(call(&m, 0x2a, second, fixed, 0x100, 0, 0, NULL) == 0);
	CHECK(m.memory->ram[0x0360ff] == 0x7d);
	CHECK(call(&m, 0x2b, 0xffffff, 0x036000, 2, 0, 0, NULL) == IIGS_MM_MEMORY);
	CHECK(call(&m, 0x13, m.id, 0, 0, 0, 0, NULL) == IIGS_MM_UNPURGEABLE);
	CHECK(iigs_mm_info(m.mm, second, &block) && !block.address && block.size == 0x200);
	CHECK(call(&m, 0x0b, second, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_mm_info(m.mm, second, &block) && block.address != 0 && block.size == 0x200);
	CHECK(call(&m, 0x11, m.id, 0, 0, 0, 0, NULL) == 0);
	CHECK(!iigs_mm_info(m.mm, second, &block) && !iigs_mm_info(m.mm, fixed, &block));
	destroy(&m);
}

/* The out-of-memory queue (Toolbox Reference 3, chapter 36): routines with a header of a link, a version and a mark */
/* QUIRK: the owner's user ID at offset 6 of the handle record (see mirror in iigs_memory_manager.c). */
static void handle_owner(void)
{
	struct machine m = machine();
	const uint8_t *ram = m.memory->ram;
	const uint16_t aux = (uint16_t)(m.id | 0x0300);
	uint32_t handle, other, copy;
	CHECK(call(&m, 0x09, 0x100, aux, 0, 0, 0, &handle) == 0);
	CHECK(iigs_read(ram + handle + 6, 2) == aux);
	/* The field read from one record is a user ID that NewHandle takes. */
	CHECK(call(&m, 0x09, 0x100, iigs_read(ram + handle + 6, 2), 0, 0, 0, &other) == 0);
	CHECK(iigs_read(ram + other + 6, 2) == aux);
	/* Changing the attributes, the size or the place keeps it. */
	CHECK(call(&m, 0x20, handle, 0, 0, 0, 0, NULL) == 0 && iigs_read(ram + handle + 6, 2) == aux);
	CHECK(call(&m, 0x22, handle, 0, 0, 0, 0, NULL) == 0);
	CHECK(call(&m, 0x19, 0x20000, handle, 0, 0, 0, NULL) == 0 && iigs_read(ram + handle + 6, 2) == aux);
	CHECK(call(&m, 0x19, 0, handle, 0, 0, 0, NULL) == 0 && iigs_read(ram + handle + 6, 2) == aux);
	/* ReAllocHandle sets the new owner. */
	CHECK(call(&m, 0x0a, 0x80, m.id, 0, 0, handle, NULL) == 0);
	CHECK(iigs_read(ram + handle + 6, 2) == m.id);
	CHECK(call(&m, 0x28, 0x030000, other, 4, 0, 0, &copy) == 0 && iigs_read(ram + other + 6, 2) == aux);
	CHECK(call(&m, 0x10, handle, 0, 0, 0, 0, NULL) == 0 && iigs_read(ram + handle + 6, 2) == 0);
	CHECK(call(&m, 0x11, aux, 0, 0, 0, 0, NULL) == 0 && iigs_read(ram + other + 6, 2) == 0);
	destroy(&m);
}

static void queue_contract(void)
{
	struct machine m = machine();
	uint8_t *ram = m.memory->ram;
	const uint32_t first = 0x026000, second = 0x026100;
	uint32_t queue[IIGS_OOM_QUEUE_CAPACITY];
	CHECK(call(&m, 0x0c, first, 0, 0, 0, 0, NULL) == 0x0381);
	iigs_write(ram + first + 6, 2, 0xa55a);
	iigs_write(ram + second + 6, 2, 0xa55a);
	CHECK(call(&m, 0x0d, first, 0, 0, 0, 0, NULL) == 0x0380);
	CHECK(call(&m, 0x0c, first, 0, 0, 0, 0, NULL) == 0);
	CHECK(call(&m, 0x0c, second, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_mm_oom_snapshot(m.mm, queue) == 2 && queue[0] == second && queue[1] == first);
	CHECK(iigs_read(ram + second, 4) == first && iigs_read(ram + first, 4) == 0);
	CHECK(call(&m, 0x0d, first, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_read(ram + second, 4) == 0);
	CHECK(iigs_mm_oom_registered(m.mm, second) && !iigs_mm_oom_registered(m.mm, first));
	CHECK(call(&m, 0x0d, second, 0, 0, 0, 0, NULL) == 0);
	CHECK(iigs_mm_oom_snapshot(m.mm, queue) == 0);

	/* A block that can be purged is in the way: without reclaim the call fails and leaves it. */
	const uint32_t address = 0x050000, size = 0x200;
	uint32_t old, handle;
	struct iigs_mm_block block;
	CHECK(iigs_mm_allocate(m.mm, size, m.id, IIGS_MM_ADDRESS | IIGS_MM_PURGE, address, &old) == 0);
	const uint32_t args[] = {size, m.id, IIGS_MM_ADDRESS, address, 0};
	CHECK(iigs_mm_try(m.mm, 0x09, 0, args, &handle, false) == IIGS_MM_MEMORY);
	CHECK(iigs_mm_info(m.mm, old, &block) && block.address == address);
	CHECK(iigs_mm_try(m.mm, 0x09, 0, args, &handle, true) == 0);
	CHECK(iigs_mm_info(m.mm, old, &block) && !block.address);
	CHECK(iigs_mm_info(m.mm, handle, &block) && block.address == address);
	destroy(&m);
}

#define MODEL_BLOCKS 24
#define MODEL_SIZE 128

struct model_block {
	uint32_t handle, size;
	uint16_t attrs, owner;
	bool live;
	uint8_t bytes[MODEL_SIZE];
};

static void model_check(struct machine *m, struct model_block *blocks, uint32_t available, uint32_t maximum)
{
	struct iigs_mm_block mm[MODEL_BLOCKS] = {0};
	uint32_t allocated = 0, purgeable = 0, high = 0x020000;
	for (unsigned i = 0; i < MODEL_BLOCKS; ++i) {
		const struct model_block *block = &blocks[i];
		if (!block->handle)
			continue;
		CHECK(iigs_mm_info(m->mm, block->handle, &mm[i]));
		CHECK(mm[i].attrs == block->attrs && mm[i].size == block->size && mm[i].owner == block->owner);
		CHECK(iigs_read(m->memory->ram + block->handle, 4) == mm[i].address);
		CHECK((mm[i].address != 0) == block->live);
		if (!block->live)
			continue;
		CHECK(memcmp(m->memory->ram + mm[i].address, block->bytes, block->size) == 0);
		if (block->attrs & IIGS_MM_PAGE)
			CHECK((mm[i].address & 255) == 0);
		CHECK(mm[i].address >> 16 == (mm[i].address + mm[i].size - 1) >> 16);
		CHECK(mm[i].address >= 0x020000);
		for (unsigned j = 0; j < i; ++j) {
			if (mm[j].address)
				CHECK(mm[i].address + mm[i].size <= mm[j].address ||
					mm[j].address + mm[j].size <= mm[i].address);
		}
		allocated += block->size;
		uint32_t end = mm[i].address + mm[i].size;
		if (end > high)
			high = end;
		if ((block->attrs & IIGS_MM_PURGE) && !(block->attrs & IIGS_MM_LOCKED))
			purgeable += block->size;
	}
	CHECK(summary(m, 0x1b) == available - allocated);
	CHECK(summary(m, 0x1c) == maximum - (high - 0x020000));
	CHECK(summary(m, 0x1d) == 0xe20000);
	CHECK(summary(m, 0x2f) == available - allocated + purgeable);
}

static void model_fill(struct machine *m, struct model_block *block, uint32_t start, uint32_t *seed)
{
	struct iigs_mm_block actual;
	CHECK(iigs_mm_info(m->mm, block->handle, &actual));
	for (uint32_t i = start; i < block->size; ++i)
		block->bytes[i] = (uint8_t)random_value(seed);
	memcpy(m->memory->ram + actual.address + start, block->bytes + start, block->size - start);
}

static void model_step(struct machine *m, struct model_block *blocks, uint32_t *seed)
{
	struct model_block *b = &blocks[random_value(seed) % MODEL_BLOCKS];
	uint32_t size = 1 + random_value(seed) % MODEL_SIZE;
	uint16_t attr = (uint16_t)(IIGS_MM_NO_SPECIAL | IIGS_MM_NO_CROSS |
		(random_value(seed) & (IIGS_MM_PAGE | IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_PURGE)));
	uint16_t owner = (uint16_t)(m->id | ((1u + random_value(seed) % 3) << 8));
	if (!b->handle) {
		CHECK(iigs_mm_allocate(m->mm, size, owner, attr, 0, &b->handle) == 0);
		b->size = size;
		b->attrs = attr;
		b->owner = owner;
		b->live = true;
		model_fill(m, b, 0, seed);
		return;
	}
	switch (random_value(seed) % 9) {
	case 0:
		CHECK(iigs_mm_dispose(m->mm, b->handle) == 0);
		CHECK(iigs_read(m->memory->ram + b->handle, 4) == 0);
		*b = (struct model_block){0};
		break;
	case 1:
		CHECK(call(m, 0x20, b->handle, 0, 0, 0, 0, NULL) == 0);
		b->attrs |= IIGS_MM_LOCKED;
		break;
	case 2:
		CHECK(call(m, 0x22, b->handle, 0, 0, 0, 0, NULL) == 0);
		b->attrs &= (uint16_t)~IIGS_MM_LOCKED;
		break;
	case 3: {
		unsigned level = random_value(seed) & 3;
		CHECK(call(m, 0x24, level, b->handle, 0, 0, 0, NULL) == 0);
		b->attrs = (uint16_t)((b->attrs & ~IIGS_MM_PURGE) | (int)(level << 8));
		break;
	}
	case 4: {
		uint16_t expected = 0;
		if (b->live && (b->attrs & IIGS_MM_LOCKED))
			expected = IIGS_MM_LOCK;
		else if (b->live && !(b->attrs & IIGS_MM_PURGE))
			expected = IIGS_MM_UNPURGEABLE;
		CHECK(call(m, 0x12, b->handle, 0, 0, 0, 0, NULL) == expected);
		if (!expected)
			b->live = false;
		break;
	}
	case 5:
		CHECK(call(m, 0x0b, b->handle, 0, 0, 0, 0, NULL) == (b->live ? IIGS_MM_NOT_EMPTY : 0));
		if (!b->live) {
			b->live = true;
			model_fill(m, b, 0, seed);
		}
		break;
	case 6: {
		uint16_t result = call(m, 0x19, size, b->handle, 0, 0, 0, NULL);
		if (!b->live) {
			CHECK(result == IIGS_MM_EMPTY);
		} else if (!result) {
			uint32_t old = b->size;
			b->size = size;
			if (size > old)
				model_fill(m, b, old, seed);
		} else {
			CHECK(result == IIGS_MM_LOCK && size > b->size &&
				(b->attrs & (IIGS_MM_LOCKED | IIGS_MM_FIXED)));
		}
		break;
	}
	case 7:
		CHECK(call(m, 0x0a, size, owner, attr, 0, b->handle, NULL) == (b->live ? IIGS_MM_NOT_EMPTY : 0));
		if (!b->live) {
			b->size = size;
			b->owner = owner;
			b->attrs = attr;
			b->live = true;
			model_fill(m, b, 0, seed);
		}
		break;
	case 8:
		CHECK(call(m, 0x1f, 0, 0, 0, 0, 0, NULL) == 0);
		break;
	}
}

static void model(unsigned seeds, unsigned calls)
{
	for (unsigned i = 0; i < seeds; ++i) {
		uint32_t seed = 0x6f3a5b11u * (i + 1);
		struct machine m = machine();
		struct model_block blocks[MODEL_BLOCKS] = {0};
		uint32_t available = summary(&m, 0x1b);
		uint32_t maximum = summary(&m, 0x1c);
		for (unsigned n = 0; n < calls; ++n) {
			model_step(&m, blocks, &seed);
			model_check(&m, blocks, available, maximum);
		}
		destroy(&m);
	}
	printf("%u seeds, %u operations per seed, %u operations total\n", seeds, calls, seeds * calls);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	if (strcmp(argv[1], "contract") == 0) {
		unissued_id();
		guest_contract();
		memory_contract();
		handle_owner();
		queue_contract();
	} else if (strcmp(argv[1], "model") == 0) {
		model(5, 1000);
	} else if (strcmp(argv[1], "model-long") == 0) {
		model(20, 20000);
	} else {
		CHECK(false);
	}
	return 0;
}
