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

#endif
