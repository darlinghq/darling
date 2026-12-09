/* SPDX-License-Identifier: GPL-3.0-only */
/* R1 runtime trace metadata builder for the 68k engine: exports the generated low-memory table,
   dispatch tables, and trap-status classification in guest memory (hostlib-safe uint32 addresses).

   Sources: Multiversal defs (MIT, through tools/classic-gen) and trap-status.tsv. */
#ifndef CLASSIC_TRACE_H
#define CLASSIC_TRACE_H

#include <stdint.h>

#include "classic_image.h"

#define CLASSIC_TRACE_UNKNOWN 0u
#define CLASSIC_TRACE_TODO    1u
#define CLASSIC_TRACE_ABSENT  2u
#define CLASSIC_TRACE_CLASSIC 3u
#define CLASSIC_TRACE_DARLING 4u

#define CLASSIC_TRACE_SLOT  0u
#define CLASSIC_TRACE_EXACT 1u

struct classic_trace_tables {
	uint32_t lowmem_bitmap;
	uint32_t lowmem_bytes;
	uint32_t trap_entries;
	uint32_t trap_count;
};

/* Maps one guest region via host->map and writes the low-memory bitmap and big-endian trap descriptors into it. */
enum classic_status classic_trace_build(const struct classic_host *host, const struct classic_image *img,
	struct classic_trace_tables *out, struct classic_error *err);

#ifdef _MLDR_EMU_M68K_H_
/* Attaches Classic trap and low-memory metadata to ctx when tracing is enabled; no-op otherwise. */
static inline enum classic_status classic_trace_attach(const struct classic_host *host, const struct classic_image *img,
	m68k_ctx *ctx, struct classic_error *err)
{
	struct classic_trace_tables tables;
	enum classic_status st;

	if (!m68k_trace_enabled(ctx))
		return CLASSIC_OK;
	st = classic_trace_build(host, img, &tables, err);
	if (st != CLASSIC_OK)
		return st;
	m68k_trace_set_lowmem_map(ctx, tables.lowmem_bitmap, tables.lowmem_bytes);
	m68k_trace_set_traps(ctx, tables.trap_entries, tables.trap_count);
	return CLASSIC_OK;
}
#endif

#endif
