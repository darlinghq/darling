/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _LS_RUNNABLE_SLICES_H_
#define _LS_RUNNABLE_SLICES_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static inline uint32_t ls_read32(const unsigned char* p, bool big)
{
	return big ? ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3]
		: ((uint32_t) p[3] << 24) | ((uint32_t) p[2] << 16) | ((uint32_t) p[1] << 8) | p[0];
}

static inline bool ls_barred_cputype(uint32_t cputype, bool no_x86_64, bool no_i386)
{
	return (cputype == 0x01000007u && no_x86_64) || (cputype == 7u && no_i386);
}

// Whether the executable that starts with `header` is a Mach-O or universal file of which every architecture is an
// Intel one that cannot run. Anything else, and anything not read far enough to tell, is false.
static inline bool ls_no_runnable_slice(const unsigned char* header, size_t length, bool no_x86_64, bool no_i386)
{
	if (length < 8)
		return false;

	const uint32_t magic = ls_read32(header, true);

	if (magic == 0xcafebabeu || magic == 0xcafebabfu)
	{
		const size_t width = magic == 0xcafebabeu ? 20 : 32;
		const uint32_t count = ls_read32(header + 4, true);

		if (count == 0 || count > (length - 8) / width)
			return false;
		for (uint32_t i = 0; i < count; i++)
		{
			if (!ls_barred_cputype(ls_read32(header + 8 + (size_t) i * width, true), no_x86_64, no_i386))
				return false;
		}
		return true;
	}

	/* a thin Intel file is little-endian: MH_MAGIC or MH_MAGIC_64 read that way */
	const uint32_t little = ls_read32(header, false);

	return (little == 0xfeedfaceu || little == 0xfeedfacfu) &&
		ls_barred_cputype(ls_read32(header + 4, false), no_x86_64, no_i386);
}

#endif
