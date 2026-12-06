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

#include "emu_hostlib.h"
#include <stdlib.h>
#include <string.h>

// The descriptions mldr has, generated into hostlib/gen/ (hostlib/hostlib-gen.py)
extern const struct emu_hl_library emu_hl_lib_FreeType;
extern const struct emu_hl_library emu_hl_lib_fontconfig;
extern const struct emu_hl_library emu_hl_lib_png;
extern const struct emu_hl_library emu_hl_lib_jpeg;
extern const struct emu_hl_library emu_hl_lib_gif;
extern const struct emu_hl_library emu_hl_lib_tiff;

const struct emu_hl_library* const emu_hl_libraries[] = {
	&emu_hl_lib_FreeType,
	&emu_hl_lib_fontconfig,
	&emu_hl_lib_png,
	&emu_hl_lib_jpeg,
	&emu_hl_lib_gif,
	&emu_hl_lib_tiff,
};
const size_t emu_hl_library_count = sizeof(emu_hl_libraries) / sizeof(emu_hl_libraries[0]);

static int compare_name(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_hl_func*)elem)->name);
}

const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** lib_out)
{
	if (name == NULL)
		return NULL;
	for (size_t i = 0; i < emu_hl_library_count; i++) {
		const struct emu_hl_library* lib = emu_hl_libraries[i];
		const struct emu_hl_func* f = bsearch(name, lib->funcs, lib->nfuncs, sizeof(lib->funcs[0]), compare_name);
		if (f != NULL) {
			if (lib_out)
				*lib_out = lib;
			return f;
		}
	}
	return NULL;
}
