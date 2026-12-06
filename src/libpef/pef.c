/* SPDX-License-Identifier: GPL-3.0-only */
#include <pef/pef.h>

#include "pef_internal.h"

#define TAG(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

const char *pef_status_string(enum pef_status status)
{
	switch (status) {
	case PEF_OK: return "ok";
	case PEF_ERR_TOO_SHORT: return "container shorter than its header";
	case PEF_ERR_BAD_TAG1: return "tag1 is not 'Joy!'";
	case PEF_ERR_BAD_TAG2: return "tag2 is not 'peff'";
	case PEF_ERR_BAD_ARCHITECTURE: return "architecture is neither 'pwpc' nor 'm68k'";
	case PEF_ERR_BAD_VERSION: return "unsupported format version";
	case PEF_ERR_SECTION_TABLE_BOUNDS: return "section header table exceeds the container";
	case PEF_ERR_SECTION_CONTENTS_BOUNDS: return "section contents exceed the container";
	case PEF_ERR_RESERVED_NONZERO: return "reservedA is not 0";
	case PEF_ERR_BAD_SECTION_KIND: return "unknown section kind";
	case PEF_ERR_SECTION_ORDER: return "instantiated section header follows a non-instantiated one";
	case PEF_ERR_MULTIPLE_LOADER: return "more than one loader section";
	case PEF_ERR_INST_COUNT: return "instSectionCount does not match the instantiated sections";
	case PEF_ERR_BAD_SIZES: return "section sizes are inconsistent";
	case PEF_ERR_READONLY_ZERO_FILL: return "read-only section has a zero-initialized extension";
	case PEF_ERR_BAD_INDEX: return "section index out of range";
	case PEF_ERR_PIDATA_TRUNCATED: return "pattern data ends inside an instruction";
	case PEF_ERR_PIDATA_OVERRUN: return "pattern data expands past the section";
	case PEF_ERR_PIDATA_SHORT: return "pattern data expands to less than the section";
	case PEF_ERR_PIDATA_OPCODE: return "reserved pattern-initialization opcode";
	case PEF_ERR_PIDATA_ARGUMENT: return "pattern argument longer than 5 bytes";
	case PEF_ERR_NO_LOADER: return "no loader section";
	case PEF_ERR_LOADER_TOO_SHORT: return "loader section shorter than the loader header";
	case PEF_ERR_LOADER_BOUNDS: return "loader table or offset exceeds the loader section";
	case PEF_ERR_LOADER_SECTION: return "main, init or term does not name a position in an instantiated section";
	case PEF_ERR_LOADER_STRING: return "name is not NUL-terminated inside the loader string table";
	case PEF_ERR_LOADER_SYMBOL_RANGE: return "imported library symbols exceed the imported symbol table";
	case PEF_ERR_RELOC_BAD_OPCODE: return "undefined relocation opcode";
	case PEF_ERR_RELOC_THIRD_PARTY: return "third-party relocation opcode";
	case PEF_ERR_RELOC_BOUNDS: return "relocation outside the section";
	case PEF_ERR_RELOC_HEADER_SECTION: return "relocation header names a section that is not instantiated";
	case PEF_ERR_RELOC_HEADER_DUPLICATE: return "two relocation headers name the same section";
	case PEF_ERR_PREPARE_BUFFER: return "missing or too small buffer";
	case PEF_ERR_PREPARE_ADDRESS: return "section or entry point outside the 32-bit guest address space";
	case PEF_ERR_IMPORT_LIBRARY: return "imported library not found";
	case PEF_ERR_IMPORT_SYMBOL: return "imported symbol not found";
	case PEF_ERR_RELOC_BAD_SECTION: return "relocation names a section that is not instantiated";
	case PEF_ERR_RELOC_BAD_IMPORT: return "relocation names an import that does not exist";
	case PEF_ERR_RELOC_TRUNCATED: return "relocation instruction cut off by the end of the stream";
	case PEF_ERR_RELOC_REPEAT_RANGE: return "repeat does not cover whole instructions inside the stream";
	case PEF_ERR_RELOC_REPEAT_NESTED: return "repeat covers another repeat";
	case PEF_ERR_RELOC_REPEAT_STALL: return "a repeat run does not move relocAddress forward";
	case PEF_ERR_EXPORT_BOUNDS: return "export table exceeds the loader section or its size limits";
	case PEF_ERR_EXPORT_CHAIN: return "export hash chain exceeds the exported symbol table";
	case PEF_ERR_EXPORT_SECTION: return "exported symbol has an invalid section or import index";
	case PEF_ERR_NOT_FOUND: return "no such export";
	}
	return "unknown status";
}

enum pef_status pef_section(const struct pef_container *c, unsigned index, struct pef_section *out)
{
	const uint8_t *h;

	if (index >= c->section_count)
		return PEF_ERR_BAD_INDEX;
	h = c->buf + PEF_HEADER_SIZE + (size_t)index * PEF_SECTION_HEADER_SIZE;
	out->name_offset = (int32_t)pef_be32(h);
	out->default_address = pef_be32(h + 4);
	out->total_size = pef_be32(h + 8);
	out->unpacked_size = pef_be32(h + 12);
	out->packed_size = pef_be32(h + 16);
	out->container_offset = pef_be32(h + 20);
	out->kind = h[24];
	out->share_kind = h[25];
	out->alignment = h[26];
	return PEF_OK;
}

int pef_section_is_instantiated(const struct pef_section *s)
{
	return s->kind == PEF_SECTION_CODE || s->kind == PEF_SECTION_UNPACKED_DATA
		|| s->kind == PEF_SECTION_PATTERN_DATA || s->kind == PEF_SECTION_CONSTANT
		|| s->kind == PEF_SECTION_EXECUTABLE_DATA;
}

enum pef_status pef_open(const uint8_t *buf, size_t len, struct pef_container *out)
{
	struct pef_container c;
	unsigned i, instantiated = 0, loaders = 0;
	int seen_non_instantiated = 0;
	uint32_t arch;

	if (len < PEF_HEADER_SIZE)
		return PEF_ERR_TOO_SHORT;
	if (pef_be32(buf) != TAG('J', 'o', 'y', '!'))
		return PEF_ERR_BAD_TAG1;
	if (pef_be32(buf + 4) != TAG('p', 'e', 'f', 'f'))
		return PEF_ERR_BAD_TAG2;
	arch = pef_be32(buf + 8);
	if (arch == TAG('p', 'w', 'p', 'c'))
		c.arch = PEF_ARCH_PPC;
	else if (arch == TAG('m', '6', '8', 'k'))
		c.arch = PEF_ARCH_M68K;
	else
		return PEF_ERR_BAD_ARCHITECTURE;
	c.format_version = pef_be32(buf + 12);
	if (c.format_version != 1)
		return PEF_ERR_BAD_VERSION;
	c.buf = buf;
	c.len = len;
	c.date_time_stamp = pef_be32(buf + 16);
	c.old_def_version = pef_be32(buf + 20);
	c.old_imp_version = pef_be32(buf + 24);
	c.current_version = pef_be32(buf + 28);
	c.section_count = pef_be16(buf + 32);
	c.inst_section_count = pef_be16(buf + 34);
	if (pef_be32(buf + 36) != 0)
		return PEF_ERR_RESERVED_NONZERO;

	if (PEF_HEADER_SIZE + (size_t)c.section_count * PEF_SECTION_HEADER_SIZE > len)
		return PEF_ERR_SECTION_TABLE_BOUNDS;

	for (i = 0; i < c.section_count; i++) {
		struct pef_section s;

		pef_section(&c, i, &s);
		if (buf[PEF_HEADER_SIZE + i * PEF_SECTION_HEADER_SIZE + 27] != 0)
			return PEF_ERR_RESERVED_NONZERO;
		if (s.kind > PEF_SECTION_TRACEBACK)
			return PEF_ERR_BAD_SECTION_KIND;
		if (s.container_offset > len || s.packed_size > len - s.container_offset)
			return PEF_ERR_SECTION_CONTENTS_BOUNDS;
		if (s.kind == PEF_SECTION_LOADER)
			loaders++;
		if (!pef_section_is_instantiated(&s)) {
			seen_non_instantiated = 1;
			continue;
		}
		if (seen_non_instantiated)
			return PEF_ERR_SECTION_ORDER;
		instantiated++;
		/* Listing 8-2: unpackedSize is the initialized part of totalSize; for code and unpacked
		   data packedSize is the same bytes, for pattern data it is the pattern description. */
		if (s.unpacked_size > s.total_size)
			return PEF_ERR_BAD_SIZES;
		if (s.kind != PEF_SECTION_PATTERN_DATA && s.packed_size != s.unpacked_size)
			return PEF_ERR_BAD_SIZES;
		/* Table 8-1: read-only sections cannot have zero-initialized extensions. */
		if ((s.kind == PEF_SECTION_CODE || s.kind == PEF_SECTION_CONSTANT) && s.total_size > s.unpacked_size)
			return PEF_ERR_READONLY_ZERO_FILL;
	}
	if (loaders > 1)
		return PEF_ERR_MULTIPLE_LOADER;
	if (instantiated != c.inst_section_count)
		return PEF_ERR_INST_COUNT;

	*out = c;
	return PEF_OK;
}
