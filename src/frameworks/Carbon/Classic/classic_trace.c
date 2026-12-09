/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_trace.h"

#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"

#define TRACE_ENTRY_SIZE 8u

struct measure_ctx {
	uint32_t count;
	uint32_t str_bytes;
};

static void measure_cb(void *ctx, uint16_t word, uint8_t status, uint8_t flags, const char *name)
{
	struct measure_ctx *m = ctx;

	(void)word;
	(void)status;
	(void)flags;
	m->count++;
	if (name && name[0])
		m->str_bytes += (uint32_t)strlen(name) + 1u;
}

struct fill_ctx {
	uint8_t *entries;
	uint8_t *strings;
	uint32_t str_base_addr;
	uint32_t index;
	uint32_t str_off;
};

static void fill_cb(void *ctx, uint16_t word, uint8_t status, uint8_t flags, const char *name)
{
	struct fill_ctx *f = ctx;
	uint8_t *e = f->entries + f->index * TRACE_ENTRY_SIZE;
	uint32_t name_addr = 0;

	if (name && name[0]) {
		size_t len = strlen(name) + 1u;

		memcpy(f->strings + f->str_off, name, len);
		name_addr = f->str_base_addr + f->str_off;
		f->str_off += (uint32_t)len;
	}
	classic_put16(e + 0, word);
	e[2] = status;
	e[3] = flags;
	classic_put32(e + 4, name_addr);
	f->index++;
}

enum classic_status classic_trace_build(const struct classic_host *host, const struct classic_image *img,
	struct classic_trace_tables *out, struct classic_error *err)
{
	struct measure_ctx m = { 0, 0 };
	struct fill_ctx f;
	struct classic_region r = { 0 };
	uint32_t bitmap_bytes = CLASSIC_LOWMEM_SIZE / 8u;
	uint32_t table_bytes, total_bytes;

	memset(out, 0, sizeof *out);
	if (!host || !host->map || !img || !err)
		return classic_fail(err, CLASSIC_ERR_ARG, "the host seam, image and error are required for trace tables");
	if (classic_traps_visit(measure_cb, &m, err))
		return err->status;
	if (m.count > (UINT32_MAX - bitmap_bytes) / TRACE_ENTRY_SIZE)
		return classic_fail(err, CLASSIC_ERR_HOST, "trace trap table overflows 32-bit size");
	table_bytes = m.count * TRACE_ENTRY_SIZE;
	if (m.str_bytes > UINT32_MAX - bitmap_bytes - table_bytes)
		return classic_fail(err, CLASSIC_ERR_HOST, "trace metadata size overflows 32-bit size");
	total_bytes = bitmap_bytes + table_bytes + m.str_bytes;
	if (classic_map(host, img->address_limit, total_bytes, &r, err))
		return err->status;

	classic_lowmem_bitmap(r.host);
	f.entries = r.host + bitmap_bytes;
	f.strings = f.entries + table_bytes;
	f.str_base_addr = r.address + bitmap_bytes + table_bytes;
	f.index = 0;
	f.str_off = 0;
	if (classic_traps_visit(fill_cb, &f, err))
		return err->status;

	out->lowmem_bitmap = r.address;
	out->lowmem_bytes = bitmap_bytes;
	out->trap_entries = r.address + bitmap_bytes;
	out->trap_count = m.count;
	return CLASSIC_OK;
}
