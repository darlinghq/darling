/* SPDX-License-Identifier: GPL-3.0-only */
/* The CFM library names a fragment can import from, and for each the ordered list of Darling's Mach-O images that
   provide its symbols. A name is one row; rows that share their images share a group (the classic Toolbox was split
   into several CFM libraries, Darling's Carbon is not, so AppearanceLib, WindowsLib and InterfaceLib all walk the same
   images). Only images that have a PowerPC slice are listed, so every image of a row is expected to load: when
   one does not, the library is not found (cfm_resolve.c). A framework that gets a PowerPC slice later adds its image
   here. */
#ifndef CFM_LIBMAP_H
#define CFM_LIBMAP_H

#include "cfm_host.h"

struct cfm_library_group {
	const char *const *images;  /* absolute install names, in walk order */
	unsigned image_count;       /* at least 1 */
};

/* The images behind the CFM library called name, or NULL if there are none. Exact, case-sensitive match on the whole
   name (GUESS L6), punctuation included. */
const struct cfm_library_group *cfm_library_group(const char *name);

/* The group used for a symbol lookup, including functions backed by a lazy image of CarbonLib. */
const struct cfm_library_group *cfm_symbol_group(const struct cfm_library_group *group,
	const char *library, const char *name);

/* The address of name in the first image of the group that has it, in walk order (GUESS L13): nonzero if one does */
int cfm_lookup_in_group(const struct cfm_host *host, const struct cfm_library_group *group, const char *name,
	uint32_t *address);

#endif
