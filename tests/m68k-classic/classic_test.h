/* SPDX-License-Identifier: GPL-3.0-only */
/* What the host tests of the classic image builder share: the CHECK counter and a fake of the host seam
   that hands out fake guest addresses backed by heap memory. Plain C11. */
#ifndef CLASSIC_TEST_H
#define CLASSIC_TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_image.h"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

struct fake_host {
	uint32_t next;       /* the guest address of the next region */
	unsigned maps;
	unsigned fail_map;   /* the map call that fails (1-based), 0 never */
	uint32_t start;      /* the guest address of the first region, 0 for the default */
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

	f->next = f->start ? f->start : 0x20000000u;
	return h;
}

/* ---- a fixture resource map: what an application's resource fork gives the builder ---- */

#define MAX_RES 8
struct fake_res {
	struct { uint32_t type; int16_t id; const uint8_t *data; uint32_t length; } e[MAX_RES];
	unsigned n;
};

static inline int fake_res_get(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length)
{
	struct fake_res *r = ctx;
	unsigned i;

	for (i = 0; i < r->n; i++)
		if (r->e[i].type == type && r->e[i].id == id) {
			*data = r->e[i].data;
			*length = r->e[i].length;
			return 1;
		}
	return 0;
}

static inline void res_add(struct fake_res *r, uint32_t type, int16_t id, const uint8_t *data, uint32_t length)
{
	r->e[r->n].type = type; r->e[r->n].id = id; r->e[r->n].data = data; r->e[r->n].length = length;
	r->n++;
}

/* A cfrg 0 with one member per four-character architecture, each a bare 44-byte entry. */
static inline uint32_t build_cfrg(uint8_t *b, const char *const *arch, unsigned n)
{
	unsigned i;

	memset(b, 0, 32 + 44 * n);
	classic_put16(b + 0x0A, 1);
	classic_put16(b + 0x1E, (uint16_t)n);
	for (i = 0; i < n; i++) {
		memcpy(b + 32 + 44 * i, arch[i], 4);
		classic_put16(b + 32 + 44 * i + 42, 44);
	}
	return 32 + 44 * n;
}

static inline struct classic_res fake_res_seam(struct fake_res *r)
{
	struct classic_res s = { r, fake_res_get };

	return s;
}

/* ---- a whole fixture application ---- */

/* ---- a whole fixture application ---- */

struct fx {
	struct fake_host host;
	struct fake_res res;
	struct classic_res seam;
	uint8_t cfrg[256];
	struct classic_options opt;
};

static inline void fx_init(struct fx *x)
{
	memset(x, 0, sizeof *x);
	x->seam = fake_res_seam(&x->res);
	x->opt = (struct classic_options){ CLASSIC_MODEL_68030, "Fixture App", 2, &x->seam };
}

static inline enum classic_status build(struct fx *x, struct classic_image *img, struct classic_error *err)
{
	struct classic_host h = fake_host_seam(&x->host);

	return classic_build_image(&h, &x->opt, img, err);
}

/* Replaces the resource of that type and ID, or adds it. */
static inline void res_set(struct fake_res *r, uint32_t type, int16_t id, const uint8_t *data, uint32_t length)
{
	unsigned i;

	for (i = 0; i < r->n; i++)
		if (r->e[i].type == type && r->e[i].id == id) {
			r->e[i].data = data; r->e[i].length = length;
			return;
		}
	res_add(r, type, id, data, length);
}

#endif
