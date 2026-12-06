/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PEF_INTERNAL_H
#define PEF_INTERNAL_H

#include <stdint.h>

#include <pef/pef.h>

/* PEF fields are big-endian whatever the host is; read them a byte at a time. */
static inline uint16_t pef_be16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

static inline uint32_t pef_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Table 8-1: the loader and the reserved kinds are not instantiated. */
static inline int pef_is_instantiated(uint8_t kind)
{
	return kind == PEF_SECTION_CODE || kind == PEF_SECTION_UNPACKED_DATA || kind == PEF_SECTION_PATTERN_DATA
		|| kind == PEF_SECTION_CONSTANT || kind == PEF_SECTION_EXECUTABLE_DATA;
}

/* Decodes the relocation headers table of l into headers, which has one entry per section of c and
   is indexed by section number. Fails with PEF_ERR_LOADER_BOUNDS if the table or a header's blocks
   do not fit the loader section (GUESS G32, G33), PEF_ERR_RESERVED_NONZERO for a nonzero reservedA,
   PEF_ERR_RELOC_HEADER_SECTION if the header's section is not an instantiated one and
   PEF_ERR_RELOC_HEADER_DUPLICATE if two headers name the same section (GUESS G34). */
enum pef_status pef_reloc_headers(const struct pef_container *c, const struct pef_loader *l,
	struct pef_reloc_header *headers);

/* Copies, unpacks and zero-fills every instantiated section of c into its host buffer: hosts has
   one entry per section, each at least totalSize bytes for an instantiated section (NULL is fine
   for a size of 0 and for sections that are not instantiated). sections has one entry per section,
   in which the caller sets address, the guest address of host[0]; the call sets default_address
   and instantiated from the section headers. The bytes of an instantiated section end up as
   unpackedSize bytes of its contents followed by zeros up to totalSize. Fails with
   PEF_ERR_PREPARE_BUFFER for a missing buffer, PEF_ERR_PREPARE_ADDRESS if a section would run past
   the 32-bit guest address space (GUESS G35) and with the pattern data statuses of
   pef_unpack_pidata. Overlap between sections is the caller's business. On failure the buffers are
   unspecified. */
enum pef_status pef_instantiate(const struct pef_container *c, uint8_t *const *hosts,
	struct pef_reloc_section *sections);

/* Fills imports[0 .. l->symbol_count - 1], indexed by import index, with the guest address of every
   imported symbol (capacity entries available, PEF_ERR_PREPARE_BUFFER if fewer than symbol_count;
   imports may be NULL when there are none). Rules of chapters 1 and 3: a library that is not found
   fails with PEF_ERR_IMPORT_LIBRARY unless it is weak, in which case all its symbols are 0; a symbol
   that is not found in a library that was found, or that no library claims, fails with
   PEF_ERR_IMPORT_SYMBOL unless the symbol is weak, in which case it is 0. Where library ranges
   overlap the later library wins (GUESS G36, G37). */
enum pef_status pef_resolve_imports(const struct pef_loader *l, const struct pef_resolver *r,
	uint32_t *imports, uint32_t capacity);

#endif
