/* SPDX-License-Identifier: GPL-3.0-only */
/* Where the sections of a PEF fragment go in guest memory: one page-aligned region per section. */
#ifndef CFM_LAYOUT_H
#define CFM_LAYOUT_H

#include "cfm_host.h"
#include "cfm_status.h"

/* The length of the region for section s: total_size rounded up to whole pages, computed in 64 bits.
   CFM_ERR_ALIGNMENT if s.alignment (an exponent of 2) is above CFM_PAGE_SHIFT, CFM_ERR_TOO_BIG if the
   rounded length is above UINT32_MAX; *detail is then the alignment or the rounded length. A section
   with total_size 0 has length 0. s must be of an instantiated kind. */
enum cfm_status cfm_region_length(const struct pef_section *s, uint32_t *length, uint64_t *detail);

/* The protection a section of this kind gets once it is relocated (Table 8-1): code read and execute,
   constant read, executable data all three. Pattern and unpacked data stay as mapped, and so do the kinds
   that are not instantiated: 0 means leave it. */
unsigned cfm_section_prot(uint8_t kind);

#endif
