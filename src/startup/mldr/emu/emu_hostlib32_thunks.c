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

// Thunks for functions of the described host libraries (emu_hostlib.h) that a description cannot cover: variadic ones,
// ones whose result's type or size depends on an argument, handlers that take a va_list, and functions that take
// partly uninitialized structs.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_hostobj32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_FreeType;
extern const struct emu_hl_library emu_hl_lib_EGL;

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// Another function of the library `fn` is in
static void* sibling(const void* fn, const char* name)
{
	Dl_info info;
	if (dladdr(fn, &info) == 0 || info.dli_fname == NULL)
		return NULL;
	void* handle = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
	if (handle == NULL)
		return NULL;
	void* sym = dlsym(handle, name);
	dlclose(handle);
	return sym;
}

// png_get_rows: an array of row pointers as long as the image is high. The guest's copy is kept with the host array and
// made again when that changes.
struct rows_copy { void* host; uint32_t height, guest; };
static struct rows_copy g_rows[64];
static pthread_mutex_t g_rows_lock = PTHREAD_MUTEX_INITIALIZER;

static int thunk_png_get_rows(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[2];
	if (guest_args(st, a, 2) != 0)
		return -EFAULT;
	void** (*get_rows)(void*, void*) = (void** (*)(void*, void*))host_fn;
	uint32_t (*get_height)(void*, void*) = (uint32_t (*)(void*, void*))sibling(host_fn, "png_get_image_height");
	void** rows = get_rows((void*)(uintptr_t)a[0], (void*)(uintptr_t)a[1]);
	st->eax = 0;
	if (rows == NULL || get_height == NULL)
		return 0;
	const uint32_t height = get_height((void*)(uintptr_t)a[0], (void*)(uintptr_t)a[1]);
	pthread_mutex_lock(&g_rows_lock);
	struct rows_copy* slot = NULL;
	for (size_t i = 0; i < sizeof(g_rows) / sizeof(g_rows[0]) && slot == NULL; i++)
		if (g_rows[i].host == rows)
			slot = &g_rows[i];
	if (slot != NULL && slot->height < height) {
		(void)emu_arena32_free(slot->guest, true);
		slot->host = NULL;
	}
	if (slot == NULL || slot->host == NULL) {
		if (slot == NULL)
			for (size_t i = 0; i < sizeof(g_rows) / sizeof(g_rows[0]) && slot == NULL; i++)
				if (g_rows[i].host == NULL)
					slot = &g_rows[i];
		if (slot == NULL) { // all in use: the oldest goes
			slot = &g_rows[0];
			(void)emu_arena32_free(slot->guest, true);
		}
		slot->guest = emu_arena32_alloc(4u * (height ? height : 1), 0);
		slot->host = slot->guest ? rows : NULL;
		slot->height = height;
	}
	if (slot->host != NULL) {
		uint32_t* out = (uint32_t*)(uintptr_t)slot->guest;
		for (uint32_t i = 0; i < height; i++) {
			if ((uintptr_t)rows[i] >= EMU_GUEST32_TOP) {
				dprintf(2, "[mldr/emu32] png_get_rows: a row above 4 GiB\n");
				pthread_mutex_unlock(&g_rows_lock);
				return 0;
			}
			emu_hostlib32_store32(&out[i], (uint32_t)(uintptr_t)rows[i]);
		}
		st->eax = slot->guest;
	}
	pthread_mutex_unlock(&g_rows_lock);
	return 0;
}

// TIFFGetField and TIFFGetFieldDefaulted: what the variadic arguments point to depends on the tag. The libtiff manual
// page lists them: one value of the tag's type for most tags, a count and a pointer to an array for tags that pass
// a count, a pointer to an array (or a string) for tags with several values, and a few tags with two or three.
enum { TIFF_OUT_NONE, TIFF_OUT_SCALAR, TIFF_OUT_POINTER };
#define TIFF_CELL_UNSET 0xa5a5a5a5a5a5a5a5ull

static int tiff_type_size(int type)
{
	switch (type) {
	case 1: case 2: case 6: case 7: return 1;  // BYTE, ASCII, SBYTE, UNDEFINED
	case 3: case 8: return 2;                  // SHORT, SSHORT
	case 4: case 9: case 11: case 13: return 4; // LONG, SLONG, FLOAT, IFD
	case 5: case 10: return 4;                 // RATIONAL, SRATIONAL: returned as float
	case 12: case 16: case 17: case 18: return 8; // DOUBLE, LONG8, SLONG8, IFD8
	default: return 4;
	}
}

// The guest's copy of an array of `count` elements of `size` bytes that TIFFGetField returned a pointer to, in the
// guest's byte order: the library's own array is in the host's, and the library goes on using it. A big-endian guest
// gets the copy (in the arena, kept until a later call needs the slot); the host's array is given to a little-endian
// one as it is.
struct tiff_array { uint32_t guest; };
static struct tiff_array g_tiff_arrays[64];
static unsigned g_tiff_array_next;
static pthread_mutex_t g_tiff_arrays_lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t tiff_guest_array(const void* host, size_t count, size_t size)
{
	if (emu_hostlib32_guest_abi() == EMU_HL_ABI_I386 || size <= 1 || count == 0 || count > (1u << 20))
		return 0;
	pthread_mutex_lock(&g_tiff_arrays_lock);
	struct tiff_array* slot = &g_tiff_arrays[g_tiff_array_next++ % (sizeof(g_tiff_arrays) / sizeof(g_tiff_arrays[0]))];
	if (slot->guest != 0)
		(void)emu_arena32_free(slot->guest, true);
	slot->guest = emu_arena32_alloc((uint32_t)(count * size), 0);
	const uint32_t guest = slot->guest;
	if (guest != 0) {
		uint8_t* out = (uint8_t*)(uintptr_t)guest;
		const uint8_t* in = host;
		for (size_t i = 0; i < count; i++)
			for (size_t b = 0; b < size; b++)
				out[i * size + b] = in[i * size + size - 1 - b];
	}
	pthread_mutex_unlock(&g_tiff_arrays_lock);
	return guest;
}

static int thunk_tiff_get_field(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[6];
	if (guest_args(st, a, 6) != 0)
		return -EFAULT;
	void* tif = (void*)(uintptr_t)a[0];
	const uint32_t tag = a[1];
	int kind[4] = { TIFF_OUT_NONE, TIFF_OUT_NONE, TIFF_OUT_NONE, TIFF_OUT_NONE };
	int size[4] = { 0, 0, 0, 0 };
	// the elements a pointer output points to: their size, and how many (a fixed number, the count the first output
	// gives, or, for the colour maps, one for each value of a sample)
	enum { COUNT_NONE, COUNT_FIXED, COUNT_FIRST, COUNT_SAMPLE_VALUES };
	int elem[4] = { 0, 0, 0, 0 }, count_how[4] = { COUNT_NONE, COUNT_NONE, COUNT_NONE, COUNT_NONE };
	int fixed_count[4] = { 0, 0, 0, 0 };
	switch (tag) {
	case 320: // ColorMap: three uint16_t**
	case 301: // TransferFunction: one or three uint16_t**
		kind[0] = kind[1] = kind[2] = TIFF_OUT_POINTER;
		for (int i = 0; i < 3; i++) {
			elem[i] = 2;
			count_how[i] = COUNT_SAMPLE_VALUES;
		}
		break;
	case 297: case 321: case 336: case 530: // PageNumber, HalftoneHints, DotRange, YCbCrSubsampling: two uint16_t*
		kind[0] = kind[1] = TIFF_OUT_SCALAR;
		size[0] = size[1] = 2;
		break;
	case 339: // SampleFormat: one uint16_t, although libtiff gives its count in the file as variable
		kind[0] = TIFF_OUT_SCALAR;
		size[0] = 2;
		break;
	default: {
		const void* (*with_tag)(void*, uint32_t) = (const void* (*)(void*, uint32_t))sibling(host_fn, "TIFFFieldWithTag");
		int (*pass_count)(const void*) = (int (*)(const void*))sibling(host_fn, "TIFFFieldPassCount");
		int (*read_count)(const void*) = (int (*)(const void*))sibling(host_fn, "TIFFFieldReadCount");
		int (*data_type)(const void*) = (int (*)(const void*))sibling(host_fn, "TIFFFieldDataType");
		int (*setget_size)(const void*) = (int (*)(const void*))sibling(host_fn, "TIFFFieldSetGetSize");
		const void* field = (with_tag && pass_count && read_count && data_type) ? with_tag(tif, tag) : NULL;
		if (field == NULL) {
			st->eax = 0;
			return 0;
		}
		const int rc = read_count(field);
		const int type = data_type(field);
		int vsize = setget_size ? setget_size(field) : 0;
		if (vsize <= 0)
			vsize = tiff_type_size(type);
		if (pass_count(field)) {
			kind[0] = TIFF_OUT_SCALAR;
			size[0] = rc == -3 ? 4 : 2; // TIFF_VARIABLE2: a uint32_t count
			kind[1] = TIFF_OUT_POINTER;
			elem[1] = type == 2 ? 0 : vsize;
			count_how[1] = COUNT_FIRST;
		} else if (type == 2 || rc > 1 || rc == -1) { // ASCII, fixed arrays, TIFF_VARIABLE
			kind[0] = TIFF_OUT_POINTER;
			if (type != 2 && rc > 1) {
				elem[0] = vsize;
				count_how[0] = COUNT_FIXED;
				fixed_count[0] = rc;
			}
		} else {
			kind[0] = TIFF_OUT_SCALAR;
			size[0] = vsize;
		}
	}
	}

	uint64_t cells[4] = { TIFF_CELL_UNSET, TIFF_CELL_UNSET, TIFF_CELL_UNSET, TIFF_CELL_UNSET };
	uint64_t gp[8] = { (uint64_t)(uintptr_t)tif, tag }, fp[8] = { 0 };
	for (int i = 0; i < 4; i++)
		gp[2 + i] = (uint64_t)(uintptr_t)&cells[i];
	const struct emu_aapcs64_ret ret = emu_host_invoke(host_fn, gp, fp, NULL, 0);
	st->eax = (uint32_t)ret.x0;
	for (int i = 0; i < 4; i++) {
		if (kind[i] == TIFF_OUT_NONE || cells[i] == TIFF_CELL_UNSET || a[2 + i] == 0)
			continue;
		if (kind[i] == TIFF_OUT_SCALAR) {
			// an integer or floating-point value of size[i] bytes, in the guest's byte order
			uint8_t* out = (uint8_t*)(uintptr_t)a[2 + i];
			const uint8_t* in = (const uint8_t*)&cells[i];
			for (int b = 0; b < size[i]; b++)
				out[b] = in[emu_hostlib32_guest_abi() == EMU_HL_ABI_I386 ? b : size[i] - 1 - b];
		} else {
			uint32_t v = (uint32_t)cells[i];
			size_t count = 0;
			if (count_how[i] == COUNT_FIXED) {
				count = (size_t)fixed_count[i];
			} else if (count_how[i] == COUNT_FIRST && kind[0] == TIFF_OUT_SCALAR && cells[0] != TIFF_CELL_UNSET) {
				count = size[0] == 4 ? (uint32_t)cells[0] : (uint16_t)cells[0];
			} else if (count_how[i] == COUNT_SAMPLE_VALUES) {
				// BitsPerSample, which the colour map's length depends on
				uint64_t bps_cell = 0;
				const uint64_t bp[8] = { (uint64_t)(uintptr_t)tif, 258, (uint64_t)(uintptr_t)&bps_cell };
				const uint64_t fpz[8] = { 0 };
				(void)emu_host_invoke(host_fn, bp, fpz, NULL, 0);
				const unsigned bits = (uint16_t)bps_cell;
				count = bits > 0 && bits <= 16 ? (size_t)1 << bits : 0;
			}
			if (elem[i] > 1 && count > 0 && cells[i] != 0 && cells[i] < EMU_GUEST32_TOP) {
				const uint32_t copy = tiff_guest_array((const void*)(uintptr_t)cells[i], count, (size_t)elem[i]);
				if (copy != 0)
					v = copy;
			}
			if (cells[i] >= EMU_GUEST32_TOP) {
				// a string in the library's read-only data
				if (emu_dlsym32_intern_string((const char*)(uintptr_t)cells[i], &v) != 0)
					v = 0;
			}
			emu_hostlib32_store32((void*)(uintptr_t)a[2 + i], v);
		}
	}
	return 0;
}

// TIFFSetWarningHandler: the handler takes a va_list, which differs between the ABIs. The host gets a handler that
// formats the message and calls the guest's with "%s" and the message.
static uint32_t g_tiff_warning_guest;

static void tiff_warning_bridge(const char* module, const char* fmt, va_list ap)
{
	const uint32_t handler = __atomic_load_n(&g_tiff_warning_guest, __ATOMIC_ACQUIRE);
	if (handler == 0)
		return;
	char msg[1024];
	vsnprintf(msg, sizeof(msg), fmt, ap);
	const size_t mlen = module ? strlen(module) + 1 : 0, len = strlen(msg) + 1;
	const uint32_t block = emu_arena32_alloc(8 + 3 + mlen + len, 0);
	if (block == 0)
		return;
	uint8_t* p = (uint8_t*)(uintptr_t)block;
	const uint32_t fmt_g = block + 8, module_g = mlen ? block + 11 : 0, msg_g = block + 11 + (uint32_t)mlen;
	memcpy(p + 8, "%s", 3);
	if (mlen)
		memcpy(p + 11, module, mlen);
	memcpy(p + 11 + mlen, msg, len);
	emu_hostlib32_store32(p, msg_g); // the va_list of i386 and ppc: a pointer to the arguments
	const uint32_t args[3] = { module_g, fmt_g, block };
	(void)emu_hostlib32_invoke_guest(handler, args, 3);
	(void)emu_arena32_free(block, true);
}

static int thunk_tiff_set_warning_handler(struct emu_i386_state* st, void* host_fn)
{
	uint32_t handler;
	if (guest_args(st, &handler, 1) != 0)
		return -EFAULT;
	void* (*set)(void*) = (void* (*)(void*))host_fn;
	const uint32_t old = __atomic_exchange_n(&g_tiff_warning_guest, handler, __ATOMIC_ACQ_REL);
	void* prev = set(handler ? (void*)tiff_warning_bridge : NULL);
	// a host handler cannot be handed to the guest (its va_list is the host's): the guest gets NULL for it
	st->eax = prev == (void*)tiff_warning_bridge ? old : 0;
	return 0;
}

// FT_Get_Sfnt_Table: the type of the table depends on the tag
static int thunk_ft_get_sfnt_table(struct emu_i386_state* st, void* host_fn)
{
	static const char* const types[] = {
		"struct TT_Header_", "struct TT_MaxProfile_", "struct TT_OS2_", "struct TT_HoriHeader_",
		"struct TT_VertHeader_", "struct TT_Postscript_", "struct TT_PCLT_",
	};
	uint32_t a[2];
	if (guest_args(st, a, 2) != 0)
		return -EFAULT;
	st->eax = 0;
	if (a[1] >= sizeof(types) / sizeof(types[0]))
		return 0;
	// the guest's FT_Face is a copy: its host face first
	void* face = NULL;
	if (a[0] != 0) {
		face = emu_hostlib32_host_of(&emu_hl_lib_FreeType, a[0]);
		if (face == NULL)
			return 0;
	}
	void* (*get)(void*, int) = (void* (*)(void*, int))host_fn;
	void* table = get(face, (int)a[1]);
	st->eax = table ? emu_hostlib32_host_object(&emu_hl_lib_FreeType, types[a[1]], table) : 0;
	return 0;
}

// jpeg_CreateCompress and jpeg_CreateDecompress: the struct is uninitialized but for err and client_data, and the
// library starts by clearing the rest. The guest's is cleared the same way first, so that converting it does not follow
// whatever its pointers hold; then the call goes through its description.
static uint32_t guest_field_offset(const struct emu_hl_library* lib, const char* type, const char* field)
{
	for (size_t i = 0; i < lib->ntypes; i++) {
		const struct emu_hl_type* t = &lib->types[i];
		if (t->kind != EMU_HL_STRUCT || strcmp(emu_hl_name(lib, t->name), type) != 0)
			continue;
		for (uint32_t f = 0; f < t->count; f++)
			if (strcmp(emu_hl_name(lib, lib->fields[t->first + f].name), field) == 0)
				return lib->fields[t->first + f].offset_bits[emu_hostlib32_guest_abi()] / 8;
	}
	return UINT32_MAX;
}

static int jpeg_create(struct emu_i386_state* st, void* host_fn, const char* name, const char* type)
{
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find_provider(name, host_fn, &lib);
	if (fn == NULL)
		return -ENOSYS;
	const uint32_t err_at = guest_field_offset(lib, type, "err");
	const uint32_t data_at = guest_field_offset(lib, type, "client_data");
	uint32_t size = 0;
	for (size_t i = 0; i < lib->ntypes; i++)
		if (lib->types[i].kind == EMU_HL_STRUCT && strcmp(emu_hl_name(lib, lib->types[i].name), type) == 0)
			size = lib->types[i].size[emu_hostlib32_guest_abi()];
	if (a[0] == 0 || size == 0 || err_at == UINT32_MAX || data_at == UINT32_MAX)
		return -EINVAL;
	if (a[2] == size) { // a struct of another size: the library reports it
		uint8_t* g = (uint8_t*)(uintptr_t)a[0];
		uint32_t err, data;
		memcpy(&err, g + err_at, 4);
		memcpy(&data, g + data_at, 4);
		memset(g, 0, size);
		memcpy(g + err_at, &err, 4);
		memcpy(g + data_at, &data, 4);
	}
	return emu_hostlib32_call(lib, fn->type, &lib->anns[fn->ann_first], fn->ann_count, name, host_fn, st);
}

static int thunk_jpeg_create_compress(struct emu_i386_state* st, void* host_fn)
{
	return jpeg_create(st, host_fn, "jpeg_CreateCompress", "struct jpeg_compress_struct");
}

// jpeg_start_compress: until this call a program may change the parameters in the comp_info array, which the library
// allocates (libjpeg.txt, "Compression parameter selection").
static int thunk_jpeg_start_compress(struct emu_i386_state* st, void* host_fn)
{
	uint32_t cinfo;
	if (guest_args(st, &cinfo, 1) != 0)
		return -EFAULT;
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find_provider("jpeg_start_compress", host_fn, &lib);
	if (fn == NULL)
		return -ENOSYS;
	const uint32_t at = guest_field_offset(lib, "struct jpeg_compress_struct", "comp_info");
	uint32_t comp_info;
	if (cinfo == 0 || at == UINT32_MAX || emu_hostlib32_read_u32(cinfo + at, &comp_info) != 0)
		return -EFAULT;
	const int err = comp_info != 0 ? emu_hostlib32_push_guest_copy(lib, comp_info) : 0;
	if (err != 0)
		return err;
	return emu_hostlib32_call(lib, fn->type, &lib->anns[fn->ann_first], fn->ann_count, "jpeg_start_compress", host_fn, st);
}

static int thunk_jpeg_create_decompress(struct emu_i386_state* st, void* host_fn)
{
	return jpeg_create(st, host_fn, "jpeg_CreateDecompress", "struct jpeg_decompress_struct");
}

// EGL's device handles are pointers. One above 4 GiB is given a guest address that stands for it, which the functions
// taking a device turn back into the handle.
static uint32_t guest_egl_device(const void* device)
{
	return (uintptr_t)device < EMU_GUEST32_TOP ? (uint32_t)(uintptr_t)device
		: emu_hostlib32_host_object(&emu_hl_lib_EGL, "DarlingEGLDevice", (void*)device);
}

// eglQueryDevicesEXT: an array of device handles
static int thunk_egl_query_devices(struct emu_i386_state* st, void* host_fn)
{
	enum { kMaxDevices = 64 };
	uint32_t a[3]; // max_devices, devices, num_devices
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	unsigned (*query)(int, void**, int*) = (unsigned (*)(int, void**, int*))host_fn;
	void* devices[kMaxDevices];
	int max = (int)a[0], count = 0;
	if (a[1] != 0 && max > kMaxDevices)
		max = kMaxDevices;
	st->eax = query(max, a[1] != 0 ? devices : NULL, a[2] != 0 ? &count : NULL);
	if (st->eax == 0 || a[2] == 0)
		return 0;
	for (int i = 0; a[1] != 0 && i < count && i < max; i++)
		if (emu_hostlib32_write_u32(a[1] + 4u * (uint32_t)i, guest_egl_device(devices[i])) != 0)
			return -EFAULT;
	return emu_hostlib32_write_u32(a[2], (uint32_t)count);
}

// eglQueryDisplayAttribEXT: the value is an EGLAttrib, as wide as a pointer, and for EGL_DEVICE_EXT it is one, a device
// handle.
static int thunk_egl_query_display_attrib(struct emu_i386_state* st, void* host_fn)
{
	enum { kDeviceAttrib = 0x322C };   // EGL_DEVICE_EXT
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	unsigned (*query)(void*, int, intptr_t*) = (unsigned (*)(void*, int, intptr_t*))host_fn;
	void* display = a[0] != 0 ? emu_hostlib32_host_of(&emu_hl_lib_EGL, a[0]) : NULL;
	intptr_t value = 0;
	st->eax = query(display, (int)a[1], a[2] != 0 ? &value : NULL);
	if (st->eax == 0 || a[2] == 0)
		return 0;
	uint32_t guest_value = (uint32_t)value;
	if (a[1] == kDeviceAttrib)
		guest_value = guest_egl_device((void*)value);
	return emu_hostlib32_write_u32(a[2], guest_value);
}

static const struct emu_dlsym32_thunk g_thunks[] = {
	{ "FT_Get_Sfnt_Table", thunk_ft_get_sfnt_table, true },
	{ "TIFFGetField", thunk_tiff_get_field, true },
	{ "jpeg_CreateCompress", thunk_jpeg_create_compress, true },
	{ "jpeg_CreateDecompress", thunk_jpeg_create_decompress, true },
	{ "jpeg_start_compress", thunk_jpeg_start_compress, true },
	{ "TIFFGetFieldDefaulted", thunk_tiff_get_field, true },
	{ "TIFFSetWarningHandler", thunk_tiff_set_warning_handler, true },
	{ "png_get_rows", thunk_png_get_rows, true },
	{ "eglQueryDevicesEXT", thunk_egl_query_devices, true },
	{ "eglQueryDisplayAttribEXT", thunk_egl_query_display_attrib, true },
};

extern const struct emu_dlsym32_thunk emu_hostlib32_x11_thunks[];
extern const struct emu_dlsym32_thunk emu_hostlib32_dbus_thunks[];
extern const struct emu_dlsym32_thunk emu_hostlib32_wayland_thunks[];
extern const struct emu_dlsym32_thunk emu_hostlib32_pulse_thunks[];
extern const struct emu_dlsym32_thunk emu_hostlib32_ffmpeg_thunks[];

const struct emu_dlsym32_thunk* emu_hostlib32_thunk_find(const char* name)
{
	if (name == NULL)
		return NULL;
	for (size_t i = 0; i < sizeof(g_thunks) / sizeof(g_thunks[0]); i++)
		if (strcmp(g_thunks[i].name, name) == 0)
			return &g_thunks[i];
	for (const struct emu_dlsym32_thunk* t = emu_hostlib32_x11_thunks; t->name != NULL; t++)
		if (strcmp(t->name, name) == 0)
			return t;
	for (const struct emu_dlsym32_thunk* t = emu_hostlib32_dbus_thunks; t->name != NULL; t++)
		if (strcmp(t->name, name) == 0)
			return t;
	for (const struct emu_dlsym32_thunk* t = emu_hostlib32_pulse_thunks; t->name != NULL; t++)
		if (strcmp(t->name, name) == 0)
			return t;
	for (const struct emu_dlsym32_thunk* t = emu_hostlib32_ffmpeg_thunks; t->name != NULL; t++)
		if (strcmp(t->name, name) == 0)
			return t;
	for (const struct emu_dlsym32_thunk* t = emu_hostlib32_wayland_thunks; t->name != NULL; t++)
		if (strcmp(t->name, name) == 0)
			return t;
	return NULL;
}
