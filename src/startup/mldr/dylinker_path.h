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

#ifndef _MLDR_DYLINKER_PATH_H_
#define _MLDR_DYLINKER_PATH_H_

#include "loader.h"

// The first root of an inherited __DARLING_SYSTEM_ROOT that dyld would accept, as a static copy.
// NULL if there is none, or if __mldr_DYLD_ROOT_PATH (explicit_root) overrides it.
const char* mldr_inherited_dylinker_root(const char* explicit_root, const char* inherited_root);

// Whether the Mach-O or universal file at `path` has a slice of `cputype`
bool mldr_file_has_arch(const char* path, uint32_t cputype);

// `name` (name_size bytes) under lr->root_path; under lr->dylinker_root instead if that is set,
// unless the file there is missing or lacks `cputype`. Static buffer.
const char* mldr_dylinker_path(const struct load_results* lr, const char* name, size_t name_size, uint32_t cputype);

#endif
