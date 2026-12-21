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

/* A region the caller already owns for the one writable data section (unpacked or pattern) of a fragment: the host pointer
   and guest address of its first byte and its length in bytes. Its only caller is the CFM-68K application loader, whose data
   section is the A5 world and lives in the classic image (src/frameworks/Carbon/Classic/classic_cfm68k_load.c). */
struct cfm_placement {
	uint8_t *host;
	uint32_t address;
	uint32_t length;
};

/* Maps a region for every instantiated section of c with a total_size, after checking every section
   (nothing is mapped if one fails the checks). With a placement (else NULL) the one unpacked or pattern data section takes
   it instead of a mapped region of its own: CFM_ERR_PLACEMENT, naming the section, if the fragment has no such section, a
   second one, or one with a total_size over the placement's length. hosts and sections have one entry per section: for each
   mapped section hosts[i] and sections[i].address are the region, for every other one NULL and 0.
   Fails with CFM_ERR_ADDRESS if the host returns a region that is not page aligned or does not end at or
   below 4 GiB, and with CFM_ERR_MAP if it fails or hands back no host pointer. A failure leaves the regions
   mapped so far in place and hosts and sections unspecified from the failing section on; the caller exits. */
enum cfm_status cfm_map_sections(const struct pef_container *c, const struct cfm_host *host, const struct cfm_placement *placement,
	uint8_t **hosts, struct pef_reloc_section *sections, struct cfm_error *err);

/* Applies cfm_section_prot to every mapped section; sections is what cfm_map_sections filled in. Call it after
   relocation: relocations may write anywhere below a section's total_size (GUESS L10 records that the spec does
   not demand this). Each region that becomes executable is flushed (host->flush, whole region) just before it is
   protected, so that the guest fetches the stored instructions; CFM_ERR_PROTECT, naming the section, if the host
   has no flush. */
enum cfm_status cfm_protect_sections(const struct pef_container *c, const struct cfm_host *host,
	uint8_t *const *hosts, const struct pef_reloc_section *sections, struct cfm_error *err);

#endif
