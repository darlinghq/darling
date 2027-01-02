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

#ifndef _MLDR_HOST_ADDRESS_H_
#define _MLDR_HOST_ADDRESS_H_

// Whether the host kernel's user address space has a given page. An arm64 kernel may offer only 39 bits of it.

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

// A page that is taken counts as there.
static inline bool host_has_address(uintptr_t address)
{
	const size_t size = (size_t)sysconf(_SC_PAGESIZE);
	void* page = mmap((void*)address, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
	if (page == MAP_FAILED)
		return errno == EEXIST;
	munmap(page, size);
	return page == (void*)address;
}

#endif
