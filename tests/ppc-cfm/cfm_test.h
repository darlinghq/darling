/* SPDX-License-Identifier: GPL-3.0-only */
/* What the host tests of LaunchCFMApp's core share: the CHECK counter, a container builder for arbitrary
   section tables, and a fake of the host seam. Plain C11. */
#ifndef CFM_TEST_H
#define CFM_TEST_H

#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#include "cfm_host.h"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

static inline void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static inline void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

struct spec {
	uint8_t kind;
	uint32_t total, unpacked;
	uint8_t alignment;
};

/* A container of n sections (Listings 8-1 and 8-2) whose contents follow the table, unpacked bytes each
   (packed equals unpacked). Returns its length, 0 if cap is too small. Only the instantiated kinds may
   come first, as pef_open demands. */
static inline size_t build_container(uint8_t *b, size_t cap, const struct spec *specs, unsigned n)
{
	size_t at = PEF_HEADER_SIZE + (size_t)n * PEF_SECTION_HEADER_SIZE;
	unsigned i, inst = 0;

	for (i = 0; i < n; i++)
		at += specs[i].unpacked;
	if (at > cap)
		return 0;
	memset(b, 0, at);
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);
	put16(b + 32, (uint16_t)n);
	at = PEF_HEADER_SIZE + (size_t)n * PEF_SECTION_HEADER_SIZE;
	for (i = 0; i < n; i++) {
		uint8_t *s = b + PEF_HEADER_SIZE + i * PEF_SECTION_HEADER_SIZE;

		put32(s, 0xFFFFFFFFu);
		put32(s + 8, specs[i].total);
		put32(s + 12, specs[i].unpacked);
		put32(s + 16, specs[i].unpacked);
		put32(s + 20, (uint32_t)at);
		s[24] = specs[i].kind; s[25] = 1; s[26] = specs[i].alignment;
		at += specs[i].unpacked;
		inst += specs[i].kind <= 3 || specs[i].kind == 6;
	}
	put16(b + 34, (uint16_t)inst);
	return at;
}

#endif
