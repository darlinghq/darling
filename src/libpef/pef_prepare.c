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

		if (pef_be16(e + 2) != 0)
			return PEF_ERR_RESERVED_NONZERO;
		if (pef_section(c, index, &s) != PEF_OK || !pef_is_instantiated(s.kind))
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
