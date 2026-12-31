// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the tests of the Memory Manager, of the loader and of the dispatcher share
#ifndef IIGS_TEST_H
#define IIGS_TEST_H

#include "iigs_memory_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

struct machine {
	struct iigs_memory *memory;
	struct iigs_mm *mm;
	uint16_t id;
};

static inline struct machine machine(void)
{
	struct machine m = {0};
	m.memory = calloc(1, sizeof(*m.memory));
	CHECK(m.memory);
	m.memory->ram = calloc(IIGS_RAM_SIZE, 1);
	CHECK(m.memory->ram);
	m.mm = iigs_mm_create(m.memory);
	CHECK(m.mm);
	CHECK(iigs_id_new(m.mm, 0x1000, &m.id) == 0);
	return m;
}

static inline void destroy(struct machine *m)
{
	iigs_mm_destroy(m->mm);
	free(m->memory->ram);
	free(m->memory);
}

/* A Memory Manager call by its function number */
static inline uint16_t call(struct machine *m, uint8_t function, uint32_t a, uint32_t b,
	uint32_t c, uint32_t d, uint32_t e, uint32_t *result)
{
	const uint32_t args[] = {a, b, c, d, e};
	uint32_t discard;
	return iigs_mm_call(m->mm, function, 0, args, result ? result : &discard);
}

static inline uint32_t summary(struct machine *m, uint8_t function)
{
	uint32_t value;
	CHECK(call(m, function, 0, 0, 0, 0, 0, &value) == 0);
	return value;
}

static inline uint32_t random_value(uint32_t *seed)
{
	*seed ^= *seed << 13;
	*seed ^= *seed >> 17;
	*seed ^= *seed << 5;
	return *seed;
}

#endif
