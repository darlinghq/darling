/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_launch.h"

#include <stdlib.h>
#include <string.h>

#include "cfm_layout.h"
#include "cfm_resolve.h"

static enum cfm_status fail_pef(struct cfm_error *err, enum pef_status st)
{
	memset(err, 0, sizeof *err);
	err->status = CFM_ERR_PEF;
	err->pef = st;
	return CFM_ERR_PEF;
}

static enum cfm_status fail(struct cfm_error *err, enum cfm_status st)
{
	memset(err, 0, sizeof *err);
	err->status = st;
	return st;
}

/* Every entry point LaunchCFMApp calls is an 8-byte {code, TOC/A5} transition vector */
static int vector_in_section(uint32_t offset, uint32_t total_size)
{
	return total_size >= 8u && offset <= total_size - 8u;
}

static int entry_vector_ok(const struct pef_container *c, int32_t section, uint32_t offset)
{
	struct pef_section s;

	if (section == PEF_NO_SECTION)
		return 1;
	return pef_section(c, (unsigned)section, &s) == PEF_OK && vector_in_section(offset, s.total_size);
}

/* the arrays pef_prepare works in: one entry per section, and one per imported symbol */
struct scratch {
	uint8_t **hosts;
	struct pef_reloc_section *sections;
	struct pef_reloc_header *headers;
	uint32_t *imports;
};

static int scratch_alloc(struct scratch *s, uint32_t sections, uint32_t symbols)
{
	/* calloc(0, n) may return NULL, which would look like failure */
	s->hosts = calloc(sections + 1u, sizeof *s->hosts);
	s->sections = calloc(sections + 1u, sizeof *s->sections);
	s->headers = calloc(sections + 1u, sizeof *s->headers);
	s->imports = calloc(symbols + 1u, sizeof *s->imports);
	return s->hosts && s->sections && s->headers && s->imports;
}

static void scratch_free(struct scratch *s)
{
	free(s->hosts);
	free(s->sections);
	free(s->headers);
	free(s->imports);
}

enum cfm_status cfm_prepare(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_prepare_io io;
	struct cfm_resolve r;
	struct scratch s;
	enum pef_status pst;
	enum cfm_status st;

	memset(err, 0, sizeof *err);
	pst = pef_open(file, len, &c);
	if (pst != PEF_OK)
		return fail_pef(err, pst);
	/* a host runs one architecture (cfm_host.h); choosing per fragment is task C4's */
	if (c.arch == PEF_ARCH_M68K && !host->runs_m68k)
		return fail(err, CFM_ERR_ARCH);
	if (c.arch != PEF_ARCH_M68K && host->runs_m68k)
		return fail(err, CFM_ERR_NOT_M68K);
	pst = pef_loader_open(&c, &l);
	if (pst != PEF_OK)
		return fail_pef(err, pst);
	/* the resolver hands out PowerPC transition vectors; the 68k ones, and the routines behind them, are task C4 */
	if (c.arch == PEF_ARCH_M68K && l.symbol_count != 0)
		return fail(err, CFM_ERR_M68K_IMPORTS);
	if (l.main_section == PEF_NO_SECTION)
		return fail(err, CFM_ERR_NO_MAIN);
	if (!entry_vector_ok(&c, l.main_section, l.main_offset) || !entry_vector_ok(&c, l.init_section, l.init_offset)
		|| !entry_vector_ok(&c, l.term_section, l.term_offset))
		return fail_pef(err, PEF_ERR_LOADER_SECTION);
	if (!scratch_alloc(&s, c.section_count, l.symbol_count)) {
		scratch_free(&s);
		return fail(err, CFM_ERR_MEMORY);
	}
	st = cfm_map_sections(&c, host, s.hosts, s.sections, err);
	if (st == CFM_OK) {
		memset(&io, 0, sizeof io);
		memset(&r, 0, sizeof r);
		r.host = host;
		io.hosts = s.hosts; io.sections = s.sections; io.headers = s.headers;
		io.imports = s.imports; io.import_capacity = l.symbol_count;
		cfm_resolver(&r, &io.resolver);
		pst = pef_prepare(&c, &io);
		/* a weak symbol would have hidden these two as a 0 */
		if (r.miss.reason == CFM_MISS_MEMORY || r.miss.reason == CFM_MISS_RUNTIME)
			st = fail(err, CFM_ERR_MEMORY);
		else if (pst != PEF_OK)
			st = fail_pef(err, pst);
		if (st != CFM_OK)
			err->miss = r.miss;
	}
	if (st == CFM_OK)
		st = cfm_protect_sections(&c, host, s.hosts, s.sections, err);
	if (st == CFM_OK)
		out->entries = io.entries;
	scratch_free(&s);
	return st;
}
