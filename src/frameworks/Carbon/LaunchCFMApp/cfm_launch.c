/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_launch.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_layout.h"
#include "cfm_resolve.h"
#include "cfm_trace.h"

/* ---- the code of the fragments, for the vertical retrace tasks: a task may run at a point in the program's own code (cfm_launch_in_code) ---- */

/* The code sections of the PowerPC fragments in the process, as [start, end) guest addresses; a slot with end 0 is free. Readers (a
   safe point of the thread that runs the program, which may be anywhere) take no lock: a slot is published by writing start and then
   end, and freed by writing end 0, so a reader that sees an end finds the start that goes with it unless the slot was freed and
   reused between its two reads, which at worst gives the answer of the moment before or after. */
enum { CODE_RANGES = 256 };
static struct { _Atomic uint32_t start, end; } code_ranges[CODE_RANGES];
static pthread_mutex_t code_lock = PTHREAD_MUTEX_INITIALIZER;

static void code_add(uint32_t address, uint32_t length)
{
	unsigned i;

	if (length == 0 || address + length < address)
		return;
	pthread_mutex_lock(&code_lock);
	for (i = 0; i < CODE_RANGES; i++)
		if (atomic_load_explicit(&code_ranges[i].end, memory_order_relaxed) == 0) {
			atomic_store_explicit(&code_ranges[i].start, address, memory_order_relaxed);
			atomic_store_explicit(&code_ranges[i].end, address + length, memory_order_release);
			break;
		}
	pthread_mutex_unlock(&code_lock);
}

static void code_remove(uint32_t address)
{
	unsigned i;

	pthread_mutex_lock(&code_lock);
	for (i = 0; i < CODE_RANGES; i++)
		if (atomic_load_explicit(&code_ranges[i].end, memory_order_relaxed) != 0
			&& atomic_load_explicit(&code_ranges[i].start, memory_order_relaxed) == address)
			atomic_store_explicit(&code_ranges[i].end, 0, memory_order_release);
	pthread_mutex_unlock(&code_lock);
}

int cfm_launch_in_code(uint32_t address)
{
	unsigned i;

	for (i = 0; i < CODE_RANGES; i++) {
		uint32_t end = atomic_load_explicit(&code_ranges[i].end, memory_order_acquire);

		if (end != 0 && address < end && address >= atomic_load_explicit(&code_ranges[i].start, memory_order_relaxed))
			return 1;
	}
	return 0;
}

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

/* CFM_ERR_M68K_IMPORTS naming the first imported symbol and the library whose symbol range holds it (the import tables were validated
   by pef_loader_open) */
static enum cfm_status fail_first_import(struct cfm_error *err, const struct pef_loader *l)
{
	struct pef_import_library lib;
	struct pef_import_symbol sym;
	uint32_t i;

	fail(err, CFM_ERR_M68K_IMPORTS);
	if (pef_loader_symbol(l, 0, &sym) != PEF_OK)
		return CFM_ERR_M68K_IMPORTS;
	for (i = 0; i < l->library_count; i++)
		if (pef_loader_library(l, i, &lib) == PEF_OK && lib.first_symbol == 0 && lib.symbol_count != 0) {
			err->miss.reason = CFM_MISS_NO_STUB;
			err->miss.library = lib.name;
			err->miss.symbol = sym.name;
			break;
		}
	return CFM_ERR_M68K_IMPORTS;
}

/* Every entry point LaunchCFMApp calls, and every transition vector export it hands out, is an 8-byte {code, TOC/A5} pair */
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
	s->hosts = calloc((size_t)sections + 1u, sizeof *s->hosts);
	s->sections = calloc((size_t)sections + 1u, sizeof *s->sections);
	s->headers = calloc((size_t)sections + 1u, sizeof *s->headers);
	s->imports = calloc((size_t)symbols + 1u, sizeof *s->imports);
	return s->hosts && s->sections && s->headers && s->imports;
}

static void scratch_free(struct scratch *s)
{
	free(s->hosts);
	free(s->sections);
	free(s->headers);
	free(s->imports);
}

/* Notes what to unmap when the fragment goes away. Without memory for the notes the regions just stay. */
static void keep_regions(const struct pef_container *c, const struct cfm_host *host, const struct cfm_placement *placement, uint8_t *const *hosts,
	struct cfm_fragment *out)
{
	out->host = host;
	out->section_region = NULL;
	out->region_length = NULL;
	if (host->unmap == NULL)
		return;
	out->section_region = calloc((size_t)c->section_count + 1u, sizeof *out->section_region);
	out->region_length = calloc((size_t)c->section_count + 1u, sizeof *out->region_length);
	for (unsigned i = 0; out->section_region != NULL && out->region_length != NULL && i < c->section_count; i++) {
		struct pef_section s;
		uint64_t detail;

		pef_section(c, i, &s);
		if (hosts[i] == NULL || (placement != NULL && hosts[i] == placement->host))
			continue;
		if (cfm_region_length(&s, &out->region_length[i], &detail) == CFM_OK)
			out->section_region[i] = hosts[i];
	}
}

static enum cfm_status prepare(const uint8_t *file, size_t len, const struct cfm_host *host, const struct cfm_placement *placement,
	struct cfm_fragment *out, struct cfm_error *err, int need_main, void (*mapped)(void *ctx, const struct cfm_fragment *), void *ctx)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_prepare_io io;
	struct cfm_resolve r;
	struct scratch s;
	enum pef_status pst;
	enum cfm_status st;

	int can_m68k = host->runs_m68k || host->m68k_call != NULL;
	int can_ppc = !host->runs_m68k;

	memset(err, 0, sizeof *err);
	pst = pef_open(file, len, &c);
	if (pst != PEF_OK)
		return fail_pef(err, pst);
	if (c.arch == PEF_ARCH_M68K && !can_m68k)
		return fail(err, CFM_ERR_ARCH);
	if (c.arch != PEF_ARCH_M68K && !can_ppc)
		return fail(err, CFM_ERR_NOT_M68K);
	pst = pef_loader_open(&c, &l);
	if (pst != PEF_OK)
		return fail_pef(err, pst);
	/* when the host provides no 68k import stubs (m68k_stub == NULL), refuse CFM-68K imports early */
	if (c.arch == PEF_ARCH_M68K && l.symbol_count != 0 && host->m68k_stub == NULL)
		return fail_first_import(err, &l);
	if (need_main && l.main_section == PEF_NO_SECTION && c.arch != PEF_ARCH_M68K)
		return fail(err, CFM_ERR_NO_MAIN);
	if (!entry_vector_ok(&c, l.main_section, l.main_offset) || !entry_vector_ok(&c, l.init_section, l.init_offset)
		|| !entry_vector_ok(&c, l.term_section, l.term_offset))
		return fail_pef(err, PEF_ERR_LOADER_SECTION);
	if (!scratch_alloc(&s, c.section_count, l.symbol_count)) {
		scratch_free(&s);
		return fail(err, CFM_ERR_MEMORY);
	}
	st = cfm_map_sections(&c, host, placement, s.hosts, s.sections, err);
	if (st == CFM_OK) {
		out->section_address = calloc(2u * (size_t)c.section_count + 1u, sizeof *out->section_address);
		if (out->section_address == NULL)
			st = fail(err, CFM_ERR_MEMORY);
	}
	if (st == CFM_OK) {
		out->section_size = out->section_address + c.section_count;
		for (unsigned i = 0; i < c.section_count; i++) {
			struct pef_section sec;

			pef_section(&c, i, &sec);
			out->section_address[i] = s.sections[i].address;
			out->section_size[i] = sec.total_size;
		}
		keep_regions(&c, host, placement, s.hosts, out);
		out->arch = c.arch;
		out->section_count = c.section_count;
		out->loader = l;
		if (mapped != NULL)
			mapped(ctx, out);
		memset(&io, 0, sizeof io);
		memset(&r, 0, sizeof r);
		r.host = host;
		r.arch = c.arch;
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
	if (st != CFM_OK && out->section_address != NULL)
		cfm_fragment_free(out);
	if (st == CFM_OK) {
		for (unsigned i = 0; i < c.section_count; i++) {
			struct pef_section sec;

			pef_section(&c, i, &sec);
			if (s.sections[i].address != 0 && sec.total_size != 0) {
				cfm_trace_section(i, sec.kind, s.sections[i].address, sec.total_size);
				if (c.arch == PEF_ARCH_PPC && (sec.kind == PEF_SECTION_CODE || sec.kind == PEF_SECTION_EXECUTABLE_DATA))
					code_add(s.sections[i].address, sec.total_size);
			}
		}
		out->entries = io.entries;
	}
	scratch_free(&s);
	return st;
}

enum cfm_status cfm_prepare(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err)
{
	return prepare(file, len, host, NULL, out, err, 1, NULL, NULL);
}

enum cfm_status cfm_prepare_library(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, struct cfm_error *err)
{
	return prepare(file, len, host, NULL, out, err, 0, NULL, NULL);
}

enum cfm_status cfm_prepare_mapped(const uint8_t *file, size_t len, const struct cfm_host *host,
	struct cfm_fragment *out, void (*mapped)(void *ctx, const struct cfm_fragment *), void *ctx, struct cfm_error *err)
{
	return prepare(file, len, host, NULL, out, err, 0, mapped, ctx);
}

enum cfm_status cfm_prepare_placed(const uint8_t *file, size_t len, const struct cfm_host *host, const struct cfm_placement *placement,
	struct cfm_fragment *out, struct cfm_error *err)
{
	return prepare(file, len, host, placement, out, err, 1, NULL, NULL);
}

/* The guest address of an export that is in an instantiated section (or absolute), by the rules cfm_find_export states; a
   transition vector must be wholly inside the section, anything else must start inside it */
static int export_address(const struct cfm_fragment *f, const struct pef_export *e, uint32_t *address)
{
	if (e->kind == PEF_EXPORT_ABSOLUTE) {
		*address = e->value;
		return 1;
	}
	if (e->kind != PEF_EXPORT_IN_SECTION || e->section < 0 || (uint32_t)e->section >= f->section_count
		|| f->section_address[e->section] == 0)
		return 0;
	if (e->symbol_class == PEF_SYMBOL_TVECT ? !vector_in_section(e->value, f->section_size[e->section])
		: e->value >= f->section_size[e->section])
		return 0;
	*address = f->section_address[e->section] + e->value;
	return 1;
}

int cfm_find_export(const struct cfm_fragment *f, const char *name, uint32_t *tvect)
{
	struct pef_export e;

	return f->section_address != NULL && pef_find_export(&f->loader, name, strlen(name), &e) == PEF_OK
		&& e.kind == PEF_EXPORT_IN_SECTION && e.symbol_class == PEF_SYMBOL_TVECT && export_address(f, &e, tvect);
}

/* classes 0 to 4: the classes of PEF's export table (RT Table 8-3) are the CFragSymbolClass values FindSymbol reports (CodeFragments.h:
   kCodeCFragSymbol to kGlueCFragSymbol), so a direct data area (TOC) or glue export is found with its class and its address in its section
   (GUESS G11); a value above 4 is undefined and not found */
static int symbol_of(const struct cfm_fragment *f, const struct pef_export *e, uint32_t *address, uint8_t *symbol_class)
{
	if (e->symbol_class > PEF_SYMBOL_GLUE || !export_address(f, e, address))
		return 0;
	*symbol_class = e->symbol_class;
	return 1;
}

int cfm_find_symbol_export(const struct cfm_fragment *f, const char *name, uint32_t *address, uint8_t *symbol_class)
{
	struct pef_export e;

	return f->section_address != NULL && pef_find_export(&f->loader, name, strlen(name), &e) == PEF_OK
		&& symbol_of(f, &e, address, symbol_class);
}

uint32_t cfm_export_count(const struct cfm_fragment *f)
{
	return f->loader.exported_symbol_count;
}

int cfm_export_at(const struct cfm_fragment *f, uint32_t index, char *name, uint32_t *address, uint8_t *symbol_class)
{
	struct pef_export e;

	if (f->section_address == NULL || pef_export_symbol(&f->loader, index, &e) != PEF_OK || e.name_len >= CFM_EXPORT_NAME_MAX
		|| !symbol_of(f, &e, address, symbol_class))
		return 0;
	memcpy(name, e.name, e.name_len);
	name[e.name_len] = 0;
	return 1;
}

void cfm_fragment_free(struct cfm_fragment *f)
{
	uint32_t i;

	for (i = 0; f->section_address != NULL && i < f->section_count; i++)
		if (f->section_address[i] != 0)
			code_remove(f->section_address[i]);
	for (i = 0; f->section_address != NULL && f->section_region != NULL && f->region_length != NULL && i < f->section_count; i++)
		if (f->section_region[i] != NULL)
			f->host->unmap(f->host->ctx, f->section_region[i], f->region_length[i]);
	if (f->section_address != NULL) {
		free(f->section_region);
		free(f->region_length);
	}
	f->section_region = NULL;
	f->region_length = NULL;
	free(f->section_address);
	f->section_address = NULL;
	f->section_size = NULL;
	f->section_count = 0;
}
