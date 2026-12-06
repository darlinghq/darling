/* SPDX-License-Identifier: GPL-3.0-only */
/* Section layout of a PEF fragment (Mac OS Runtime Architectures, ch. 8, Tables 8-1 and "Section
   Alignment"): GUESS L7 for the alignment, GUESS L10 for the protections. */
#include "cfm_layout.h"

enum cfm_status cfm_region_length(const struct pef_section *s, uint32_t *length, uint64_t *detail)
{
	uint64_t pages;

	*length = 0;
	if (s->total_size == 0)
		return CFM_OK;
	if (s->alignment > CFM_PAGE_SHIFT) {
		*detail = s->alignment;
		return CFM_ERR_ALIGNMENT;
	}
	pages = ((uint64_t)s->total_size + CFM_PAGE_SIZE - 1) & ~(uint64_t)(CFM_PAGE_SIZE - 1);
	if (pages > UINT32_MAX) {
		*detail = pages;
		return CFM_ERR_TOO_BIG;
	}
	*length = (uint32_t)pages;
	return CFM_OK;
}

unsigned cfm_section_prot(uint8_t kind)
{
	switch (kind) {
	case PEF_SECTION_CODE: return CFM_PROT_READ | CFM_PROT_EXEC;
	case PEF_SECTION_CONSTANT: return CFM_PROT_READ;
	case PEF_SECTION_EXECUTABLE_DATA: return CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC;
	default: return 0;
	}
}
