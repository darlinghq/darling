/* SPDX-License-Identifier: GPL-3.0-only */
/* Unwind-section lookup interface for libunwind, separate from dyld.h so libunwind's own struct definition does not collide. */
#ifndef LS_MACHO_DYLD_PRIV_H
#define LS_MACHO_DYLD_PRIV_H
#include <stdbool.h>
#include <stdint.h>
struct mach_header;
struct dyld_unwind_sections {
	const struct mach_header *mh;
	const void *dwarf_section;
	uintptr_t dwarf_section_length;
	const void *compact_unwind_section;
	uintptr_t compact_unwind_section_length;
};
#ifdef __cplusplus
extern "C" {
#endif
bool _dyld_find_unwind_sections(void *, struct dyld_unwind_sections *);
#ifdef __cplusplus
}
#endif
#endif
