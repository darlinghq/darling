/* SPDX-License-Identifier: GPL-3.0-only */
/* LINKER_SET_FOREACH over a section of the main program, as objc4 uses it for __objc_dupclass. An entry is one pointer, and arm64
 * keeps the section in __DATA_CONST. A program without the section has no entries. */
#ifndef LS_OS_LINKER_SET_H
#define LS_OS_LINKER_SET_H
#include <stdint.h>
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <mach-o/dyld_priv.h>
#include <mach-o/getsect.h>
#include <mach-o/loader.h>

static inline const void *_ls_linker_set(const char *set, uint64_t *size)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)_NSGetMachExecuteHeader();
	const uint8_t *p;
	*size = 0;
	p = (const uint8_t *)getsectdatafromheader_64(mh, "__DATA_CONST", set, size);
	if (!p) return 0;
	return p + _dyld_get_image_slide((const struct mach_header *)mh);
}

#define LINKER_SET_FOREACH(_i, _type, _set) \
	for (uint64_t _ls_k = 0, _ls_n; \
		(_ls_n = ({ uint64_t _s; _ls_linker_set(_set, &_s); _s / sizeof(void *); })), _ls_k < _ls_n \
			&& ((_i) = (_type)_ls_linker_set(_set, &_ls_n) + _ls_k, 1); _ls_k++)
#endif
