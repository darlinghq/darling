/* SPDX-License-Identifier: GPL-3.0-only */
#include <pef/pef.h>

#include "pef_internal.h"

/* mainSection, initSection and termSection: -1, or an instantiated section and a position in it. */
static int section_ref_ok(const struct pef_container *c, int32_t section, uint32_t offset)
{
	struct pef_section s;

	if (section == PEF_NO_SECTION)
		return 1;
	/* a negative index other than -1 becomes a huge unsigned one and fails pef_section */
	if (pef_section(c, (unsigned)section, &s) != PEF_OK)
		return 0;
	return pef_section_is_instantiated(&s) && offset < s.total_size;
}

enum pef_status pef_loader_open(const struct pef_container *c, struct pef_loader *out)
{
	struct pef_loader l;
	struct pef_section s;
	const uint8_t *h;
	unsigned i;
	size_t after_libraries;
	uint32_t end;

	for (i = 0; i < c->section_count; i++) {
		pef_section(c, i, &s);
		if (s.kind == PEF_SECTION_LOADER)
			break;
	}
	if (i == c->section_count)
		return PEF_ERR_NO_LOADER;
	if (s.packed_size < PEF_LOADER_HEADER_SIZE)
		return PEF_ERR_LOADER_TOO_SHORT;

	l.buf = h = c->buf + s.container_offset;
	l.len = s.packed_size;
	l.main_section = (int32_t)pef_be32(h);
	l.main_offset = pef_be32(h + 4);
	l.init_section = (int32_t)pef_be32(h + 8);
	l.init_offset = pef_be32(h + 12);
	l.term_section = (int32_t)pef_be32(h + 16);
	l.term_offset = pef_be32(h + 20);
	l.library_count = pef_be32(h + 24);
	l.symbol_count = pef_be32(h + 28);
	l.reloc_section_count = pef_be32(h + 32);
	l.reloc_instr_offset = pef_be32(h + 36);
	l.strings_offset = pef_be32(h + 40);
	l.export_hash_offset = pef_be32(h + 44);
	l.export_hash_power = pef_be32(h + 48);
	l.exported_symbol_count = pef_be32(h + 52);

	if (!section_ref_ok(c, l.main_section, l.main_offset) || !section_ref_ok(c, l.init_section, l.init_offset)
		|| !section_ref_ok(c, l.term_section, l.term_offset))
		return PEF_ERR_LOADER_SECTION;

	/* The header has no offsets for the import tables: the library table follows it and the
	   symbol table follows the library table (Figure 8-6). */
	if (l.library_count > (l.len - PEF_LOADER_HEADER_SIZE) / PEF_IMPORTED_LIBRARY_SIZE)
		return PEF_ERR_LOADER_BOUNDS;
	after_libraries = PEF_LOADER_HEADER_SIZE + (size_t)l.library_count * PEF_IMPORTED_LIBRARY_SIZE;
	if (l.symbol_count > (l.len - after_libraries) / PEF_IMPORTED_SYMBOL_SIZE)
		return PEF_ERR_LOADER_BOUNDS;
	if (l.strings_offset > l.len || l.export_hash_offset > l.len)
		return PEF_ERR_LOADER_BOUNDS;
	/* The export tables follow the string table (Figure 8-6); with no exports the offset is 0. */
	l.strings_end = l.export_hash_offset > l.strings_offset ? l.export_hash_offset : (uint32_t)l.len;

	/* Find the table's last NUL once: a name is terminated iff it starts at or before it. */
	for (end = l.strings_end; end > l.strings_offset && l.buf[end - 1] != 0; end--)
		;
	l.strings_nul_end = end - l.strings_offset;

	for (i = 0; i < l.library_count; i++) {
		struct pef_import_library lib;
		enum pef_status st = pef_loader_library(&l, i, &lib);

		if (st != PEF_OK)
			return st;
	}
	for (i = 0; i < l.symbol_count; i++) {
		struct pef_import_symbol sym;
		enum pef_status st = pef_loader_symbol(&l, i, &sym);

		if (st != PEF_OK)
			return st;
	}

	*out = l;
	return PEF_OK;
}

/* A name must start inside the string table and have its NUL inside it too. */
static const char *name_at(const struct pef_loader *l, uint32_t offset)
{
	if (offset >= l->strings_nul_end)
		return NULL;
	return (const char *)(l->buf + l->strings_offset + offset);
}

enum pef_status pef_loader_library(const struct pef_loader *l, uint32_t index, struct pef_import_library *out)
{
	const uint8_t *e;
	struct pef_import_library lib;

	if (index >= l->library_count)
		return PEF_ERR_BAD_INDEX;
	e = l->buf + PEF_LOADER_HEADER_SIZE + (size_t)index * PEF_IMPORTED_LIBRARY_SIZE;
	if (e[21] != 0 || pef_be16(e + 22) != 0)
		return PEF_ERR_RESERVED_NONZERO;
	lib.name = name_at(l, pef_be32(e));
	if (lib.name == NULL)
		return PEF_ERR_LOADER_STRING;
	lib.old_imp_version = pef_be32(e + 4);
	lib.current_version = pef_be32(e + 8);
	lib.symbol_count = pef_be32(e + 12);
	lib.first_symbol = pef_be32(e + 16);
	if (lib.first_symbol > l->symbol_count || lib.symbol_count > l->symbol_count - lib.first_symbol)
		return PEF_ERR_LOADER_SYMBOL_RANGE;
	lib.init_before = (e[20] & 0x80) != 0;
	lib.weak = (e[20] & 0x40) != 0;
	*out = lib;
	return PEF_OK;
}

enum pef_status pef_loader_symbol(const struct pef_loader *l, uint32_t index, struct pef_import_symbol *out)
{
	uint32_t word;
	struct pef_import_symbol sym;

	if (index >= l->symbol_count)
		return PEF_ERR_BAD_INDEX;
	word = pef_be32(l->buf + PEF_LOADER_HEADER_SIZE + (size_t)l->library_count * PEF_IMPORTED_LIBRARY_SIZE
		+ (size_t)index * PEF_IMPORTED_SYMBOL_SIZE);
	sym.name = name_at(l, word & 0xFFFFFF);
	if (sym.name == NULL)
		return PEF_ERR_LOADER_STRING;
	sym.symbol_class = (uint8_t)((word >> 24) & 0x0F);
	sym.weak = (word & 0x80000000u) != 0;
	*out = sym;
	return PEF_OK;
}
