/*
This file is part of Darling.

Copyright (C) 2026 Darling Developers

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

#ifndef _MLDR_SLICE_CHOICE_H_
#define _MLDR_SLICE_CHOICE_H_

// Whether this installation can run a slice of a universal program: it needs a dynamic loader with that architecture,
// and the emulator backend's library where the architecture is emulated.

#include <stdbool.h>
#include "fat_slice.h"

#define MLDR_SLICE_ROOTS 3

struct mldr_install
{
	// the directories the program's dynamic loader is looked for in, in order; NULL entries are skipped
	const char* roots[MLDR_SLICE_ROOTS];
	// what is missing to emulate or run `cputype`, or NULL if nothing is
	const char* (*missing_backend)(uint32_t cputype);
};

// Whether the library is there: a path that can be read, or a name the host's dynamic loader finds
bool mldr_library_present(const char* path);

enum mldr_slice_run
{
	MLDR_SLICE_CANNOT_RUN,
	// the slice or its loader cannot be read, or the loader is in none of the roots
	MLDR_SLICE_UNSEEN,
	MLDR_SLICE_RUNS,
};

// `fd` is the universal file. `why` gets the reason when the answer is MLDR_SLICE_CANNOT_RUN.
enum mldr_slice_run mldr_slice_can_run(int fd, const struct mldr_fat_slice* slice, const struct mldr_install* install, char* why,
		size_t why_size);

// Whether the dynamic loader at `path` has architectures, but none of `cputype`; `why` then lists them
bool mldr_loader_lacks_arch(const char* path, uint32_t cputype, char* why, size_t why_size);

// NULL when an emulated x86_64 program has room in this process, or else why not. `commpage` is where its comm page
// goes, near the top of a 47-bit address space.
const char* mldr_x86_64_no_address_space(uintptr_t commpage);

// For a host that cannot run x86_64: the caller's architecture preferences `prefs` without it, in `out`, when the
// caller accepts something else (CPU_TYPE_ANY, or a listed architecture that the file has). Returns false and leaves
// `out` alone when x86_64 is not listed or is all the caller accepts, so that the refusal names it.
bool mldr_prefs_without_x86_64(const uint8_t* header, size_t length, uint64_t file_size, const uint32_t prefs[4],
		uint32_t out[4]);

// "ppc", "i386", "x86_64" or "arm64"
const char* mldr_arch_name(uint32_t cputype);

#endif
