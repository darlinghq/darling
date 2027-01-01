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

// The host-library descriptions (src/startup/mldr/emu/emu_hostlib.h) against the host's own headers: the x86_64 sizes
// and field offsets of the generated tables are what this compiler says they are, and every library's functions can be
// found by name. (The i386 columns come from the same headers parsed for i386: i386_host_libs.c uses them in a guest.)

#include <link.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include <png.h>
#include <jpeglib.h>
#include <gif_lib.h>
#include <tiffio.h>
#include <fontconfig/fontconfig.h>
#if MLDR_TEST_X11
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/XInput2.h>
#include <X11/Xcursor/Xcursor.h>
#endif
#if MLDR_TEST_DBUS
#include <dbus/dbus.h>
#endif
#include "emu/emu_hostlib.h"

static int failures;

static const struct emu_hl_type* find_type(const struct emu_hl_library* lib, const char* name)
{
	for (size_t i = 0; i < lib->ntypes; i++)
		if (strcmp(emu_hl_name(lib, lib->types[i].name), name) == 0)
			return &lib->types[i];
	return NULL;
}

static void check_type(const struct emu_hl_library* lib, const char* name, size_t size)
{
	const struct emu_hl_type* t = find_type(lib, name);
	if (t == NULL || t->size[EMU_HL_ABI_X86_64] != size) {
		printf("FAIL: %s %s: size %u, the compiler says %zu\n", lib->name, name, t ? t->size[EMU_HL_ABI_X86_64] : 0, size);
		failures++;
	}
}

static void check_field(const struct emu_hl_library* lib, const char* type, const char* field, size_t offset)
{
	const struct emu_hl_type* t = find_type(lib, type);
	for (uint32_t i = 0; t != NULL && i < t->count; i++) {
		const struct emu_hl_field* f = &lib->fields[t->first + i];
		if (strcmp(emu_hl_name(lib, f->name), field) == 0) {
			if (f->offset_bits[EMU_HL_ABI_X86_64] != offset * 8) {
				printf("FAIL: %s %s.%s: offset %u, the compiler says %zu\n", lib->name, type, field,
					f->offset_bits[EMU_HL_ABI_X86_64] / 8, offset);
				failures++;
			}
			return;
		}
	}
	printf("FAIL: %s %s.%s not described\n", lib->name, type, field);
	failures++;
}

// the i386 size, which this compiler cannot tell: a value the i386 ABI fixes
static void check_i386_size(const struct emu_hl_library* lib, const char* name, uint32_t size)
{
	const struct emu_hl_type* t = find_type(lib, name);
	if (t == NULL || t->size[EMU_HL_ABI_I386] != size) {
		printf("FAIL: %s %s: i386 size %u, expected %u\n", lib->name, name, t ? t->size[EMU_HL_ABI_I386] : 0, size);
		failures++;
	}
}

#define TYPE(lib, name, ctype) check_type(&emu_hl_lib_##lib, name, sizeof(ctype))
#define FIELD(lib, name, ctype, field) check_field(&emu_hl_lib_##lib, name, #field, offsetof(ctype, field))

#if JPEG_LIB_VERSION == 62
#define emu_hl_lib_jpeg emu_hl_lib_jpeg_62
#endif

extern const struct emu_hl_library emu_hl_lib_FreeType, emu_hl_lib_fontconfig, emu_hl_lib_png, emu_hl_lib_jpeg,
	emu_hl_lib_gif, emu_hl_lib_tiff;
#if MLDR_TEST_DBUS
extern const struct emu_hl_library emu_hl_lib_dbus;

static void check_dbus(void)
{
	TYPE(dbus, "struct DBusError", DBusError);
	FIELD(dbus, "struct DBusError", DBusError, message);
	check_i386_size(&emu_hl_lib_dbus, "struct DBusError", 16);
	// the thunks keep the host's iterators: what the guest has is only a place for them
	check_i386_size(&emu_hl_lib_dbus, "struct DBusMessageIter", 56);
}
#endif

#if MLDR_TEST_X11
extern const struct emu_hl_library emu_hl_lib_X11, emu_hl_lib_XRandR, emu_hl_lib_Xi, emu_hl_lib_Xcursor;

static void check_x11(void)
{
	// Display is opaque in Xlib.h; the description takes the layout Xlib.h gives _XPrivDisplay
	typedef __typeof__(*(_XPrivDisplay)0) priv_display;
	TYPE(X11, "struct _XDisplay", priv_display);
	FIELD(X11, "struct _XDisplay", priv_display, screens);
	FIELD(X11, "struct _XDisplay", priv_display, request);
	TYPE(X11, "union _XEvent", XEvent);
	check_i386_size(&emu_hl_lib_X11, "union _XEvent", 96); // long pad[24]
	TYPE(X11, "XKeyEvent", XKeyEvent);
	FIELD(X11, "XKeyEvent", XKeyEvent, keycode);
	TYPE(X11, "XClientMessageEvent", XClientMessageEvent);
	FIELD(X11, "XClientMessageEvent", XClientMessageEvent, data);
	TYPE(X11, "struct _XImage", XImage);
	FIELD(X11, "struct _XImage", XImage, f);
	check_i386_size(&emu_hl_lib_X11, "struct _XImage", 88);
	TYPE(X11, "Screen", Screen);
	FIELD(X11, "Screen", Screen, root_visual);
	TYPE(X11, "XWindowAttributes", XWindowAttributes);
	FIELD(X11, "XWindowAttributes", XWindowAttributes, screen);
	TYPE(X11, "union _XkbEvent", XkbEvent);
	TYPE(XRandR, "struct _XRRScreenResources", XRRScreenResources);
	FIELD(XRandR, "struct _XRRScreenResources", XRRScreenResources, outputs);
	TYPE(Xi, "XIDeviceInfo", XIDeviceInfo);
	FIELD(Xi, "XIDeviceInfo", XIDeviceInfo, classes);
	TYPE(Xcursor, "struct _XcursorImage", XcursorImage);
	FIELD(Xcursor, "struct _XcursorImage", XcursorImage, pixels);
}
#endif

// Whether p points into the data of this program that the loader relocates, and makes read-only afterwards
static int in_relro(struct dl_phdr_info* info, size_t size, void* p)
{
	for (int i = 0; i < info->dlpi_phnum; i++) {
		const ElfW(Phdr)* ph = &info->dlpi_phdr[i];
		if (ph->p_type == PT_GNU_RELRO && (uintptr_t)p - (info->dlpi_addr + ph->p_vaddr) < ph->p_memsz)
			return 1;
	}
	return 0;
}

// mldr is in every process. A table with pointers in it needs load-time relocations, which turn its pages into private
// memory of each process; these tables have none.
static void check_tables_are_shared(void)
{
	// the list of libraries consists of pointers: it shows that relocated data is recognised at all
	if (!dl_iterate_phdr(in_relro, (void*)emu_hl_libraries)) {
		printf("SKIP: this program has no relocated read-only data\n");
		return;
	}
	for (size_t i = 0; i < emu_hl_library_count; i++) {
		const struct emu_hl_library* lib = emu_hl_libraries[i];
		const void* const tables[] = { lib->strings, lib->types, lib->fields, lib->params, lib->anns, lib->funcs, lib->named };
		for (size_t t = 0; t < sizeof(tables) / sizeof(tables[0]); t++) {
			if (dl_iterate_phdr(in_relro, (void*)tables[t])) {
				printf("FAIL: %s: table %zu of the description has relocations\n", lib->name, t);
				failures++;
			}
		}
	}
}

int main(void)
{
	check_tables_are_shared();
	TYPE(FreeType, "struct FT_FaceRec_", FT_FaceRec);
	FIELD(FreeType, "struct FT_FaceRec_", FT_FaceRec, glyph);
	FIELD(FreeType, "struct FT_FaceRec_", FT_FaceRec, charmaps);
	FIELD(FreeType, "struct FT_FaceRec_", FT_FaceRec, size);
	TYPE(FreeType, "struct FT_GlyphSlotRec_", FT_GlyphSlotRec);
	FIELD(FreeType, "struct FT_GlyphSlotRec_", FT_GlyphSlotRec, bitmap);
	FIELD(FreeType, "struct FT_GlyphSlotRec_", FT_GlyphSlotRec, outline);
	FIELD(FreeType, "struct FT_GlyphSlotRec_", FT_GlyphSlotRec, other);
	TYPE(FreeType, "struct FT_Outline_", FT_Outline);
	TYPE(FreeType, "struct TT_OS2_", TT_OS2);
	FIELD(FreeType, "struct TT_OS2_", TT_OS2, usWeightClass);
	TYPE(jpeg, "struct jpeg_decompress_struct", struct jpeg_decompress_struct);
	FIELD(jpeg, "struct jpeg_decompress_struct", struct jpeg_decompress_struct, output_scanline);
	FIELD(jpeg, "struct jpeg_decompress_struct", struct jpeg_decompress_struct, comp_info);
	TYPE(jpeg, "struct jpeg_compress_struct", struct jpeg_compress_struct);
	FIELD(jpeg, "struct jpeg_compress_struct", struct jpeg_compress_struct, next_scanline);
	TYPE(jpeg, "struct jpeg_error_mgr", struct jpeg_error_mgr);
	FIELD(jpeg, "struct jpeg_error_mgr", struct jpeg_error_mgr, msg_code);
	TYPE(gif, "struct GifFileType", GifFileType);
	FIELD(gif, "struct GifFileType", GifFileType, SavedImages);
	FIELD(gif, "struct GifFileType", GifFileType, UserData);
	TYPE(fontconfig, "struct _FcFontSet", FcFontSet);
	FIELD(fontconfig, "struct _FcFontSet", FcFontSet, fonts);
#if MLDR_TEST_X11
	check_x11();
#endif
#if MLDR_TEST_DBUS
	check_dbus();
#endif

	static const char* const names[] = { "FT_Load_Glyph", "FcFontMatch", "png_read_png", "jpeg_read_scanlines",
		"DGifSlurp", "TIFFClientOpen",
		// libxkbcommon's compose functions (xkbcommon-compose.h), which AppKit uses for dead keys
		"xkb_compose_table_new_from_locale", "xkb_compose_state_new", "xkb_compose_state_feed",
		"xkb_compose_state_get_status", "xkb_compose_state_get_utf8" };
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		const struct emu_hl_library* lib = NULL;
		if (emu_hl_find(names[i], &lib) == NULL || lib == NULL) {
			printf("FAIL: %s not found\n", names[i]);
			failures++;
		}
	}
	if (emu_hl_find("no_such_function", NULL) != NULL) {
		printf("FAIL: found a function that does not exist\n");
		failures++;
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
