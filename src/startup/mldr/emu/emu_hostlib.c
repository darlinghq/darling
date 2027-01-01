#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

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
#include <dlfcn.h>
#include <link.h>
#include <stdlib.h>
#include <string.h>

// The descriptions mldr has, generated into hostlib/gen/ (hostlib/hostlib-gen.py)
extern const struct emu_hl_library emu_hl_lib_FreeType;
extern const struct emu_hl_library emu_hl_lib_fontconfig;
extern const struct emu_hl_library emu_hl_lib_png;
extern const struct emu_hl_library emu_hl_lib_jpeg;
extern const struct emu_hl_library emu_hl_lib_jpeg_62;
extern const struct emu_hl_library emu_hl_lib_gif;
extern const struct emu_hl_library emu_hl_lib_tiff;
extern const struct emu_hl_library emu_hl_lib_X11;
extern const struct emu_hl_library emu_hl_lib_XRandR;
extern const struct emu_hl_library emu_hl_lib_Xi;
extern const struct emu_hl_library emu_hl_lib_Xcursor;
extern const struct emu_hl_library emu_hl_lib_Xext;
extern const struct emu_hl_library emu_hl_lib_Xtst;
extern const struct emu_hl_library emu_hl_lib_xkbfile;
extern const struct emu_hl_library emu_hl_lib_EGL;
extern const struct emu_hl_library emu_hl_lib_dbus;
extern const struct emu_hl_library emu_hl_lib_wayland_client;
extern const struct emu_hl_library emu_hl_lib_wayland_cursor;
extern const struct emu_hl_library emu_hl_lib_wayland_egl;
extern const struct emu_hl_library emu_hl_lib_xkbcommon;
extern const struct emu_hl_library emu_hl_lib_pulse;
extern const struct emu_hl_library emu_hl_lib_pipewire;
extern const struct emu_hl_library emu_hl_lib_pwclient;
extern const struct emu_hl_library emu_hl_lib_ffmpeg;
extern const struct emu_hl_library emu_hl_lib_heif;
extern const struct emu_hl_library emu_hl_lib_ffmpeg_7;
extern const struct emu_hl_library emu_hl_lib_ffmpeg_6;
extern const struct emu_hl_library emu_hl_lib_ffmpeg_8;
extern const struct emu_hl_library emu_hl_lib_m68k;
extern const struct emu_hl_library emu_hl_lib_svg;
extern const struct emu_hl_library emu_hl_lib_sane;
extern const struct emu_hl_library emu_hl_lib_GL;

const struct emu_hl_library* const emu_hl_libraries[] = {
	&emu_hl_lib_FreeType,
	&emu_hl_lib_fontconfig,
	&emu_hl_lib_png,
	&emu_hl_lib_jpeg,
	&emu_hl_lib_jpeg_62,
	&emu_hl_lib_gif,
	&emu_hl_lib_tiff,
	&emu_hl_lib_X11,
	&emu_hl_lib_XRandR,
	&emu_hl_lib_Xi,
	&emu_hl_lib_Xcursor,
	&emu_hl_lib_Xext,
	&emu_hl_lib_Xtst,
	&emu_hl_lib_xkbfile,
	&emu_hl_lib_EGL,
	&emu_hl_lib_dbus,
	&emu_hl_lib_wayland_client,
	&emu_hl_lib_wayland_cursor,
	&emu_hl_lib_wayland_egl,
	&emu_hl_lib_xkbcommon,
	&emu_hl_lib_pulse,
	&emu_hl_lib_pipewire,
	&emu_hl_lib_pwclient,
	&emu_hl_lib_ffmpeg,
	&emu_hl_lib_ffmpeg_7,
	&emu_hl_lib_ffmpeg_6,
	&emu_hl_lib_ffmpeg_8,
	&emu_hl_lib_m68k,
	&emu_hl_lib_heif,
	&emu_hl_lib_svg,
	&emu_hl_lib_sane,
	&emu_hl_lib_GL,
};
const size_t emu_hl_library_count = sizeof(emu_hl_libraries) / sizeof(emu_hl_libraries[0]);

// The function `name` of lib; NULL if it has none
static const struct emu_hl_func* find_func(const struct emu_hl_library* lib, const char* name)
{
	size_t low = 0, high = lib->nfuncs;
	while (low < high) {
		const size_t mid = low + (high - low) / 2;
		const int order = strcmp(name, emu_hl_name(lib, lib->funcs[mid].name));
		if (order == 0)
			return &lib->funcs[mid];
		if (order < 0)
			high = mid;
		else
			low = mid + 1;
	}
	return NULL;
}

const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** lib_out)
{
	if (name == NULL)
		return NULL;
	for (size_t i = 0; i < emu_hl_library_count; i++) {
		const struct emu_hl_library* lib = emu_hl_libraries[i];
		const struct emu_hl_func* f = find_func(lib, name);
		if (f != NULL) {
			if (lib_out)
				*lib_out = lib;
			return f;
		}
	}
	return NULL;
}

// Read the identity of the ELF object supplying the symbol. A path may refer
// to an unversioned symlink or use a package-specific suffix.
static const char* provider_soname(const void* symbol)
{
	Dl_info info;
	struct link_map* map;
	if (!symbol || dladdr1(symbol, &info, (void**)&map, RTLD_DL_LINKMAP) == 0 || !map || !map->l_ld)
		return NULL;

	const char* strings = NULL;
	size_t size = 0;
	size_t offset = SIZE_MAX;
	for (const ElfW(Dyn)* entry = map->l_ld; entry->d_tag != DT_NULL; entry++) {
		switch (entry->d_tag) {
		case DT_STRTAB:
			// glibc generally relocates DT_STRTAB. Read-only dynamic sections
			// can retain a virtual address relative to the object.
			strings = (const char*)(entry->d_un.d_ptr < map->l_addr
				? map->l_addr + entry->d_un.d_ptr : entry->d_un.d_ptr);
			break;
		case DT_STRSZ:
			size = entry->d_un.d_val;
			break;
		case DT_SONAME:
			offset = entry->d_un.d_val;
			break;
		}
	}
	return strings && offset < size && memchr(strings + offset, 0, size - offset)
		? strings + offset : NULL;
}

static bool soname_in_group(const char* soname, const char* group)
{
	size_t length = strlen(soname);
	for (const char* start = group; *start; ) {
		size_t entry_length = strcspn(start, " ");
		if (entry_length == length && memcmp(start, soname, length) == 0)
			return true;
		start += entry_length;
		if (*start)
			start++;
	}
	return false;
}

const struct emu_hl_func* emu_hl_find_provider(const char* name, const void* symbol,
	const struct emu_hl_library** lib_out)
{
	const struct emu_hl_library* first = NULL;
	const struct emu_hl_func* fn = emu_hl_find(name, &first);
	if (!fn)
		return NULL;
	// These libraries have several incompatible descriptions with the same
	// exported function names. Match the provider, including for direct thunks.
	if (strcmp(first->name, "ffmpeg") != 0 && strcmp(first->name, "jpeg") != 0) {
		if (lib_out)
			*lib_out = first;
		return fn;
	}

	const char* soname = provider_soname(symbol);
	if (soname) {
		for (size_t i = 0; i < emu_hl_library_count; i++) {
			const struct emu_hl_library* lib = emu_hl_libraries[i];
			if (strcmp(lib->name, first->name) != 0 || !soname_in_group(soname, lib->soname))
				continue;
			fn = find_func(lib, name);
			if (fn && lib_out)
				*lib_out = lib;
			return fn;
		}
	}
	return NULL;
}

int emu_hl_type_named(const struct emu_hl_library* lib, const char* name)
{
	if (lib == NULL || name == NULL)
		return -1;
	for (size_t i = 0; i < lib->nnamed; i++)
		if (strcmp(emu_hl_name(lib, lib->named[i].name), name) == 0)
			return lib->named[i].type;
	for (size_t i = 0; i < lib->ntypes; i++)
		if (strcmp(emu_hl_name(lib, lib->types[i].name), name) == 0)
			return (int)i;
	return -1;
}

int emu_hl_field_type(const struct emu_hl_library* lib, uint16_t type, const char* field)
{
	const struct emu_hl_type* t = &lib->types[type];
	if (t->kind != EMU_HL_STRUCT && t->kind != EMU_HL_UNION)
		return -1;
	for (uint32_t i = 0; i < t->count; i++)
		if (strcmp(emu_hl_name(lib, lib->fields[t->first + i].name), field) == 0)
			return lib->fields[t->first + i].type;
	return -1;
}

// The selectors, per group of libraries
extern const struct emu_hl_selector emu_hl_selectors_x11[];

const struct emu_hl_selector* const emu_hl_selectors[] = {
	emu_hl_selectors_x11,
};
const size_t emu_hl_selector_list_count = sizeof(emu_hl_selectors) / sizeof(emu_hl_selectors[0]);

bool emu_hl_read_field(const struct emu_hl_library* lib, uint16_t type, const char* field, const uint8_t* base,
	int abi, int64_t* out)
{
	const struct emu_hl_type* t = &lib->types[type];
	if (t->kind != EMU_HL_STRUCT && t->kind != EMU_HL_UNION)
		return false;
	for (uint32_t i = 0; i < t->count; i++) {
		const struct emu_hl_field* f = &lib->fields[t->first + i];
		if (strcmp(emu_hl_name(lib, f->name), field) != 0 || f->bits != 0)
			continue;
		const struct emu_hl_type* ft = &lib->types[f->type];
		const uint8_t* p = base + f->offset_bits[abi] / 8;
		const bool is_signed = ft->kind == EMU_HL_SINT;
		if (ft->kind != EMU_HL_SINT && ft->kind != EMU_HL_UINT && ft->kind != EMU_HL_POINTER)
			return false;
		// the ppc32 ABI is big-endian
		uint8_t le[8];
		const uint32_t size = ft->size[abi];
		if (abi == EMU_HL_ABI_PPC32 && size <= 8) {
			for (uint32_t b = 0; b < size; b++)
				le[b] = p[size - 1 - b];
			p = le;
		}
		switch (size) {
		case 1: *out = is_signed ? (int64_t)*(const int8_t*)p : (int64_t)*p; return true;
		case 2: { int16_t v; memcpy(&v, p, 2); *out = is_signed ? v : (int64_t)(uint16_t)v; return true; }
		case 4: { int32_t v; memcpy(&v, p, 4); *out = is_signed ? v : (int64_t)(uint32_t)v; return true; }
		case 8: memcpy(out, p, 8); return true;
		default: return false;
		}
	}
	return false;
}
