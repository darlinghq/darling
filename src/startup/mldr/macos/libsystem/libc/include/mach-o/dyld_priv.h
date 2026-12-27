/* SPDX-License-Identifier: GPL-3.0-only */
/* Unwind-section lookup interface for libunwind, separate from dyld.h so libunwind's own struct definition does not collide. */
#ifndef LS_MACHO_DYLD_PRIV_H
#define LS_MACHO_DYLD_PRIV_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct mach_header;
struct dyld_unwind_sections {
	const struct mach_header *mh;
	const void *dwarf_section;
	uintptr_t dwarf_section_length;
	const void *compact_unwind_section;
	uintptr_t compact_unwind_section_length;
};
typedef void (*_dyld_objc_notify_mapped)(unsigned count, const char *const paths[], const struct mach_header *const mh[]);
typedef void (*_dyld_objc_notify_init)(const char *path, const struct mach_header *mh);
typedef void (*_dyld_objc_notify_unmapped)(const char *path, const struct mach_header *mh);

#ifdef __cplusplus
extern "C" {
#endif
bool _dyld_find_unwind_sections(void *, struct dyld_unwind_sections *);
/* mapped runs at once for every loaded image with an __objc_imageinfo section, init before an image's initialisers, unmapped when it is closed */
void _dyld_objc_notify_register(_dyld_objc_notify_mapped, _dyld_objc_notify_init, _dyld_objc_notify_unmapped);
const struct mach_header *_dyld_get_dlopen_image_header(void *handle);
intptr_t _dyld_get_image_slide(const struct mach_header *);
const struct mach_header *dyld_image_header_containing_address(const void *);
const char *dyld_image_path_containing_address(const void *);
bool _dyld_is_memory_immutable(const void *, size_t);
/* there is no shared cache: NULL with *length 0, and false */
const void *_dyld_get_shared_cache_range(size_t *length);
bool dyld_shared_cache_some_image_overridden(void);
#ifdef __cplusplus
}
#endif
#endif
