/* SPDX-License-Identifier: GPL-3.0-only */
/* Preparing a fragment: the relocation headers table, instantiation, import resolution and the
   entry points (Mac OS Runtime Architectures, ch. 1 "Preparing a Closure" and ch. 8). */
#include <pef/pef.h>

#include <string.h>

#include "pef_internal.h"

enum pef_status pef_reloc_headers(const struct pef_container *c, const struct pef_loader *l,
	struct pef_reloc_header *headers)
{
	/* Figure 8-6: the headers table follows the imported symbol table (G32) */
	size_t table = PEF_LOADER_HEADER_SIZE + (size_t)l->library_count * PEF_IMPORTED_LIBRARY_SIZE
		+ (size_t)l->symbol_count * PEF_IMPORTED_SYMBOL_SIZE;
	/* and the relocation area runs up to the string table (G33) */
	uint64_t area = l->strings_offset > l->reloc_instr_offset ? l->strings_offset - l->reloc_instr_offset : 0;
	uint32_t i;

	memset(headers, 0, sizeof *headers * c->section_count);
	if (l->reloc_section_count > (l->len - table) / PEF_RELOC_HEADER_SIZE)
		return PEF_ERR_LOADER_BOUNDS;
	for (i = 0; i < l->reloc_section_count; i++) {
		const uint8_t *e = l->buf + table + (size_t)i * PEF_RELOC_HEADER_SIZE;
		uint32_t index = pef_be16(e);
		uint32_t count = pef_be32(e + 4);
		uint32_t first = pef_be32(e + 8);
		struct pef_section s;

		// QUIRK: the reservedA word at e + 2 is not checked, although the PEF
		// description reserves it. Fat applications shipped for PowerPC Macs carry
		// nonzero values there and ran under the Code Fragment Manager, so it cannot
		// have rejected them. Evidence: inference (tier 5), approved by the
		// maintainer; no black-box check. All classic Mac OS versions with CFM.
		// Test: test_reloc_headers "reservedA is not checked" (GUESS G34).
		if (pef_section(c, index, &s) != PEF_OK || !pef_section_is_instantiated(&s))
			return PEF_ERR_RELOC_HEADER_SECTION;
		if (headers[index].present)
			return PEF_ERR_RELOC_HEADER_DUPLICATE;
		if ((uint64_t)first + 2 * (uint64_t)count > area)
			return PEF_ERR_LOADER_BOUNDS;
		headers[index].present = 1;
		headers[index].reloc_count = count;
		headers[index].first_reloc_offset = first;
	}
	return PEF_OK;
}

enum pef_status pef_instantiate(const struct pef_container *c, uint8_t *const *hosts,
	struct pef_reloc_section *sections)
{
	uint32_t i;

	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;

		pef_section(c, i, &s);
		sections[i].default_address = s.default_address;
		sections[i].instantiated = (uint8_t)pef_section_is_instantiated(&s);
		if (!sections[i].instantiated)
			continue;
		if (s.total_size != 0 && hosts[i] == NULL)
			return PEF_ERR_PREPARE_BUFFER;
		if ((uint64_t)sections[i].address + s.total_size > (uint64_t)UINT32_MAX + 1)
			return PEF_ERR_PREPARE_ADDRESS;
	}
	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;
		const uint8_t *src;
		enum pef_status st = PEF_OK;

		pef_section(c, i, &s);
		if (!sections[i].instantiated)
			continue;
		src = c->buf + s.container_offset;
		if (s.kind == PEF_SECTION_PATTERN_DATA)
			st = pef_unpack_pidata(src, s.packed_size, hosts[i], s.unpacked_size);
		else if (s.unpacked_size != 0)
			memcpy(hosts[i], src, s.unpacked_size);
		if (st != PEF_OK)
			return st;
		if (s.total_size > s.unpacked_size)
			memset(hosts[i] + s.unpacked_size, 0, s.total_size - s.unpacked_size);
	}
	return PEF_OK;
}

static enum pef_status entry(const struct pef_reloc_section *sections, int32_t section, uint32_t offset,
	struct pef_entry *out)
{
	uint64_t address;

	out->present = 0;
	out->address = 0;
	if (section == PEF_NO_SECTION)
		return PEF_OK;
	address = (uint64_t)sections[section].address + offset;
	if (address > UINT32_MAX)
		return PEF_ERR_PREPARE_ADDRESS;
	out->present = 1;
	out->address = (uint32_t)address;
	return PEF_OK;
}

enum pef_status pef_entry_points(const struct pef_loader *l, const struct pef_reloc_section *sections,
	struct pef_entry_points *out)
{
	enum pef_status st = entry(sections, l->main_section, l->main_offset, &out->main);

	if (st == PEF_OK)
		st = entry(sections, l->init_section, l->init_offset, &out->init);
	if (st == PEF_OK)
		st = entry(sections, l->term_section, l->term_offset, &out->term);
	return st;
}

/* A symbol no library range claims cannot be resolved: weak ones are 0, the others fail (G37).
   Marks the claimed symbols with 1 in imports, which the resolution pass then overwrites. */
static enum pef_status check_claimed(const struct pef_loader *l, uint32_t *imports)
{
	uint32_t i, j;

	for (i = 0; i < l->library_count; i++) {
		struct pef_import_library lib;
		enum pef_status st = pef_loader_library(l, i, &lib);

		if (st != PEF_OK)
			return st;
		for (j = lib.first_symbol; j < lib.first_symbol + lib.symbol_count; j++)
			imports[j] = 1;
	}
	for (j = 0; j < l->symbol_count; j++) {
		struct pef_import_symbol sym;
		enum pef_status st;

		if (imports[j] != 0)
			continue;
		st = pef_loader_symbol(l, j, &sym);
		if (st != PEF_OK)
			return st;
		if (!sym.weak)
			return PEF_ERR_IMPORT_SYMBOL;
	}
	return PEF_OK;
}

enum pef_status pef_resolve_imports(const struct pef_loader *l, const struct pef_resolver *r,
	uint32_t *imports, uint32_t capacity)
{
	uint32_t i, j;
	enum pef_status st;

	if (capacity < l->symbol_count)
		return PEF_ERR_PREPARE_BUFFER;
	if (l->symbol_count != 0) {  /* imports may be NULL when there are none */
		memset(imports, 0, sizeof *imports * l->symbol_count);
		st = check_claimed(l, imports);
		if (st != PEF_OK)
			return st;
	}
	for (i = 0; i < l->library_count; i++) {
		struct pef_import_library lib;
		int found;

		st = pef_loader_library(l, i, &lib);
		if (st != PEF_OK)
			return st;
		found = r->find_library(r->ctx, &lib);
		if (!found && !lib.weak)
			return PEF_ERR_IMPORT_LIBRARY;
		for (j = lib.first_symbol; j < lib.first_symbol + lib.symbol_count; j++) {
			struct pef_import_symbol sym;
			uint32_t address = 0;

			st = pef_loader_symbol(l, j, &sym);
			if (st != PEF_OK)
				return st;
			if (found && !r->find_symbol(r->ctx, &lib, &sym, &address)) {
				if (!sym.weak)
					return PEF_ERR_IMPORT_SYMBOL;
				address = 0;
			}
			imports[j] = address;
		}
	}
	return PEF_OK;
}

enum pef_status pef_prepare(const struct pef_container *c, struct pef_prepare_io *io)
{
	struct pef_loader l;
	struct pef_reloc_ctx ctx;
	enum pef_status st;
	uint32_t i;

	st = pef_loader_open(c, &l);
	if (st == PEF_OK)
		st = pef_reloc_headers(c, &l, io->headers);
	if (st == PEF_OK)
		st = pef_instantiate(c, io->hosts, io->sections);
	if (st == PEF_OK)
		st = pef_resolve_imports(&l, &io->resolver, io->imports, io->import_capacity);
	if (st != PEF_OK)
		return st;
	ctx.sections = io->sections;
	ctx.section_count = c->section_count;
	ctx.imports = io->imports;
	ctx.import_count = l.symbol_count;
	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;

		if (!io->headers[i].present || io->headers[i].reloc_count == 0)
			continue;
		pef_section(c, i, &s);
		st = pef_relocate(io->hosts[i], s.total_size,
			l.buf + l.reloc_instr_offset + io->headers[i].first_reloc_offset, io->headers[i].reloc_count, &ctx);
		if (st != PEF_OK)
			return st;
	}
	return pef_entry_points(&l, io->sections, &io->entries);
}
