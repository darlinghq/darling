/* SPDX-License-Identifier: GPL-3.0-only */
/* What the host tests of the classic image builder share: the CHECK counter and a fake of the host seam
   that hands out fake guest addresses backed by heap memory. Plain C11. */
#ifndef CLASSIC_TEST_H
#define CLASSIC_TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_image.h"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

struct fake_host {
	uint32_t next;       /* the guest address of the next region */
	unsigned maps;
	unsigned fail_map;   /* the map call that fails (1-based), 0 never */
	unsigned at_top;     /* the map call (1-based) placed to end exactly at 4 GiB, 0 never */
	uint32_t skew;       /* added to every region's address: 1 makes the host return unaligned regions */
	unsigned warnings;
	char last_warning[256];
};

static inline int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake_host *f = ctx;

	if (++f->maps == f->fail_map)
		return 0;
	*host = calloc(1, length);
	*address = f->at_top == f->maps ? (uint32_t)(0x100000000ull - length) : f->next + f->skew;
	f->next += length;
	return *host != NULL;
}

static inline void fake_warn(void *ctx, const char *message)
{
	struct fake_host *f = ctx;

	f->warnings++;
	snprintf(f->last_warning, sizeof f->last_warning, "%s", message);
}

static inline struct classic_host fake_host_seam(struct fake_host *f)
{
	struct classic_host h = { f, fake_map, fake_warn };

	f->next = 0x20000000u;
	return h;
}

#endif
