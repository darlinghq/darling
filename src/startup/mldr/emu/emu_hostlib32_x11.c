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

// Thunks for the X11 functions their descriptions cannot cover:
// - XOpenDisplay and XCloseDisplay: the event bases of the display's extensions are asked for (emu_hostlib_x11.c) when
//   it is opened, outside any call into the guest, and forgotten when it is closed;
// - XGetWindowProperty, XRRGetOutputProperty, XRRGetProviderProperty, XChangeProperty, XRRChangeOutputProperty and
//   XRRChangeProviderProperty (which take the same arguments as the window ones, after the display, with an output or a
//   provider for the window): Xlib's 32-bit property data is an array of longs,
//   which are 4 bytes for the guest; and the items of 16 and 32 bits are in the guest's byte order;
// - XIGetProperty and XIChangeProperty: their items of 16 and 32 bits (ints, not longs) in the guest's byte order;
// - the variadic input method functions (XCreateIC, XSetICValues, XGetICValues, XSetIMValues, XGetIMValues,
//   XVaCreateNestedList): their arguments are pairs of a name and a value whose type the name says.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_hostlib_x11.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_X11;
extern const struct emu_hl_library emu_hl_lib_XRandR;

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// A 32-bit value into guest memory, in the guest's byte order
static int put32(uint32_t guest, uint32_t v)
{
	if (guest == 0)
		return 0;
	uint32_t g;
	emu_hostlib32_store32(&g, v);
	return emu_copy_to_guest((void*)(uintptr_t)guest, &g, 4);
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

// The guest's Display brought up to date after a call the thunk made itself (its request serial changes)
static void refresh_display(void* host_display)
{
	if (host_display != NULL)
		(void)emu_hostlib32_host_object(&emu_hl_lib_X11, "struct _XDisplay", host_display);
}

static int thunk_open_display(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	void* display = ((void* (*)(const char*))host_fn)((const char*)(uintptr_t)a[0]);
	st->eax = 0;
	if (display == NULL)
		return 0;
	int (*query)(void*, const char*, int*, int*, int*) = sibling(host_fn, "XQueryExtension");
	if (query != NULL)
		emu_hl_x11_display_opened(display, query);
	st->eax = emu_hostlib32_host_object(&emu_hl_lib_X11, "struct _XDisplay", display);
	return 0;
}

static int thunk_close_display(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	emu_hl_x11_display_closed(emu_hostlib32_host_of(&emu_hl_lib_X11, a[0]));
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find("XCloseDisplay", &lib);
	if (fn == NULL)
		return -ENOSYS;
	return emu_hostlib32_call(lib, fn->type, &lib->anns[fn->ann_first], fn->ann_count, "XCloseDisplay", host_fn, st);
}

// Property data of format 32 as the guest has it: 4-byte items, in place of the host's longs, in the guest's byte
// order; and of format 16 in the guest's byte order
static void guest_items(unsigned char* data, int format, unsigned long n)
{
	for (unsigned long i = 0; i < n; i++) {
		if (format == 32) {
			long v;
			memcpy(&v, data + i * sizeof(long), sizeof(v));
			emu_hostlib32_store32(data + i * 4, (uint32_t)v);
		} else if (format == 16) {
			uint16_t v;
			memcpy(&v, data + i * 2, 2);
			emu_hostlib32_store16(data + i * 2, v);
		}
	}
}

// The results of a property read: the out arguments at a[0..4] (type, format, items, bytes after, data)
static int property_out(const uint32_t* a, unsigned long type, int format, unsigned long n, unsigned long after,
	unsigned char* data)
{
	if (data != NULL && (uintptr_t)data >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] property data above 4 GiB\n");
		return -EFAULT;
	}
	if (data != NULL && (format == 32 || format == 16))
		guest_items(data, format, n);
	if (put32(a[0], (uint32_t)type) || put32(a[1], (uint32_t)format) || put32(a[2], (uint32_t)n) ||
	    put32(a[3], (uint32_t)after) || put32(a[4], (uint32_t)(uintptr_t)data))
		return -EFAULT;
	return 0;
}

typedef int (*get_window_property_fn)(void*, unsigned long, unsigned long, long, long, int, unsigned long,
	unsigned long*, int*, unsigned long*, unsigned long*, unsigned char**);

static int thunk_get_window_property(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[12];
	if (guest_args(st, a, 12) != 0)
		return -EFAULT;
	void* display = emu_hostlib32_host_of(&emu_hl_lib_X11, a[0]);
	unsigned long type = 0, n = 0, after = 0;
	int format = 0;
	unsigned char* data = NULL;
	const int r = ((get_window_property_fn)host_fn)(display, a[1], a[2], (int32_t)a[3], (int32_t)a[4], (int)a[5], a[6],
		&type, &format, &n, &after, &data);
	refresh_display(display);
	st->eax = (uint32_t)r;
	return property_out(&a[7], type, format, n, after, data);
}

typedef int (*get_output_property_fn)(void*, unsigned long, unsigned long, long, long, int, int, unsigned long,
	unsigned long*, int*, unsigned long*, unsigned long*, unsigned char**);

static int thunk_rr_get_output_property(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[13];
	if (guest_args(st, a, 13) != 0)
		return -EFAULT;
	void* display = emu_hostlib32_host_of(&emu_hl_lib_X11, a[0]);
	unsigned long type = 0, n = 0, after = 0;
	int format = 0;
	unsigned char* data = NULL;
	const int r = ((get_output_property_fn)host_fn)(display, a[1], a[2], (int32_t)a[3], (int32_t)a[4], (int)a[5],
		(int)a[6], a[7], &type, &format, &n, &after, &data);
	refresh_display(display);
	st->eax = (uint32_t)r;
	return property_out(&a[8], type, format, n, after, data);
}

typedef int (*change_property_fn)(void*, unsigned long, unsigned long, unsigned long, int, int, const unsigned char*,
	int);

static int thunk_change_property(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[8];
	if (guest_args(st, a, 8) != 0)
		return -EFAULT;
	void* display = emu_hostlib32_host_of(&emu_hl_lib_X11, a[0]);
	const int format = (int)a[4], n = (int)a[7];
	const unsigned char* data = (const unsigned char*)(uintptr_t)a[6];
	long* wide = NULL;
	uint16_t* shorts = NULL;
	if (format == 32 && n > 0 && data != NULL) {
		wide = malloc((size_t)n * sizeof(long));
		if (wide == NULL)
			return -ENOMEM;
		for (int i = 0; i < n; i++)
			wide[i] = (int32_t)emu_hostlib32_load32(data + 4 * (size_t)i);
		data = (const unsigned char*)wide;
	} else if (format == 16 && n > 0 && data != NULL && emu_hostlib32_guest_abi() != EMU_HL_ABI_I386) {
		shorts = malloc((size_t)n * sizeof(uint16_t));
		if (shorts == NULL)
			return -ENOMEM;
		for (int i = 0; i < n; i++)
			shorts[i] = emu_hostlib32_load16(data + 2 * (size_t)i);
		data = (const unsigned char*)shorts;
	}
	st->eax = (uint32_t)((change_property_fn)host_fn)(display, a[1], a[2], a[3], format, (int)a[5], data, n);
	free(wide);
	free(shorts);
	refresh_display(display);
	return 0;
}

// Items of `format` bits in the guest's byte order, in place, if it is not the host's
static void swap_items(unsigned char* data, int format, unsigned long n)
{
	if (emu_hostlib32_guest_abi() == EMU_HL_ABI_I386 || data == NULL)
		return;
	for (unsigned long i = 0; i < n; i++) {
		if (format == 32) {
			uint32_t v;
			memcpy(&v, data + 4 * i, 4);
			v = __builtin_bswap32(v);
			memcpy(data + 4 * i, &v, 4);
		} else if (format == 16) {
			uint16_t v;
			memcpy(&v, data + 2 * i, 2);
			v = __builtin_bswap16(v);
			memcpy(data + 2 * i, &v, 2);
		}
	}
}

// Calls the function of the description `name`, with the guest's arguments
static int described_call(struct emu_i386_state* st, void* host_fn, const char* name)
{
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find(name, &lib);
	if (fn == NULL)
		return -ENOSYS;
	return emu_hostlib32_call(lib, fn->type, &lib->anns[fn->ann_first], fn->ann_count, name, host_fn, st);
}

static int thunk_xi_get_property(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[12];
	if (guest_args(st, a, 12) != 0)
		return -EFAULT;
	const int r = described_call(st, host_fn, "XIGetProperty");
	if (r < 0 || st->eax != 0 || emu_hostlib32_guest_abi() == EMU_HL_ABI_I386)
		return r;
	// the out values: the format (a[8]), the number of items (a[9]) and the data (a[11])
	const uint32_t format = a[8] ? emu_hostlib32_load32((const void*)(uintptr_t)a[8]) : 0;
	const uint32_t n = a[9] ? emu_hostlib32_load32((const void*)(uintptr_t)a[9]) : 0;
	const uint32_t data = a[11] ? emu_hostlib32_load32((const void*)(uintptr_t)a[11]) : 0;
	swap_items((unsigned char*)(uintptr_t)data, (int)format, n);
	return r;
}

static int thunk_xi_change_property(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[8];
	if (guest_args(st, a, 8) != 0)
		return -EFAULT;
	const int format = (int)a[4], n = (int)a[7];
	if (emu_hostlib32_guest_abi() == EMU_HL_ABI_I386 || (format != 16 && format != 32) || n <= 0 || a[6] == 0)
		return described_call(st, host_fn, "XIChangeProperty");
	// the items in the host's order, in a copy (the guest's may be read-only), which the call is given in place of them
	const size_t size = (size_t)n * (size_t)format / 8;
	unsigned char* copy = malloc(size);
	if (copy == NULL)
		return -ENOMEM;
	if ((uintptr_t)copy >= EMU_GUEST32_TOP || emu_copy_from_guest(copy, (const void*)(uintptr_t)a[6], size) != 0) {
		free(copy);
		return -EFAULT;
	}
	swap_items(copy, format, (unsigned long)n);
	const uint32_t at = st->esp + 4u + 6u * 4u, word = (uint32_t)(uintptr_t)copy;
	int r = emu_copy_to_guest((void*)(uintptr_t)at, &word, 4) != 0 ? -EFAULT : described_call(st, host_fn, "XIChangeProperty");
	(void)emu_copy_to_guest((void*)(uintptr_t)at, &a[6], 4);
	free(copy);
	return r;
}

// --- the variadic input method functions ---

#define IM_MAX_PAIRS 12

// What the value of an attribute is, by its name (Xlib.h's XN* names)
enum im_value { IM_WORD, IM_CALLBACK, IM_STYLES };

static enum im_value im_value_of(const char* name, const char** callback_type)
{
	static const struct { const char* name; const char* type; } callbacks[] = {
		{ "preeditStartCallback", "emu_XIMPreeditStartProc" },
		{ "preeditDrawCallback", "emu_XIMPreeditDrawProc" },
		{ "preeditCaretCallback", "emu_XIMPreeditCaretProc" },
		{ "preeditDoneCallback", "XIMProc" },
		{ "statusStartCallback", "XIMProc" },
		{ "statusDoneCallback", "XIMProc" },
		{ "statusDrawCallback", "XIMProc" },
		{ "geometryCallback", "XIMProc" },
		{ "destroyCallback", "XIMProc" },
		{ "preeditStateNotifyCallback", "XIMProc" },
		{ "stringConversionCallback", "XIMProc" },
	};
	for (size_t i = 0; i < sizeof(callbacks) / sizeof(callbacks[0]); i++) {
		if (strcmp(name, callbacks[i].name) == 0) {
			*callback_type = callbacks[i].type;
			return IM_CALLBACK;
		}
	}
	if (strcmp(name, "queryInputStyle") == 0)
		return IM_STYLES;
	return IM_WORD;
}

struct host_im_callback { void* client_data; void* callback; };

// The host's XIMCallback for the guest's at `guest`; Xlib keeps it for as long as the context, so it is not freed
static void* im_callback(uint32_t guest, const char* type)
{
	uint32_t g[2];
	if (guest == 0 || emu_copy_from_guest(g, (const void*)(uintptr_t)guest, sizeof(g)) != 0)
		return NULL;
	struct host_im_callback* h = malloc(sizeof(*h));
	if (h == NULL)
		return NULL;
	h->client_data = (void*)(uintptr_t)emu_hostlib32_load32(&g[0]);
	const uint32_t callback = emu_hostlib32_load32(&g[1]);
	h->callback = callback ? emu_hostlib32_host_callback(&emu_hl_lib_X11, type, callback) : NULL;
	return h;
}

// Calls variadic host function fn(first, name, value, ..., NULL) with the guest's pairs from guest address `pairs`.
// get: the values are where to store the attributes (the get functions). Returns the host's result.
static int im_call(struct emu_i386_state* st, void* fn, uint64_t first, uint32_t pairs, bool get, uint64_t* result)
{
	uint32_t w[2 * IM_MAX_PAIRS + 1];
	uint64_t gp[8] = { 0 }, fp[8] = { 0 }, stack[2 * IM_MAX_PAIRS + 2];
	uint64_t slots[IM_MAX_PAIRS];
	enum im_value kinds[IM_MAX_PAIRS];
	size_t n = 0, ngp = 0, nstack = 0;
	(void)st;
	memset(slots, 0, sizeof(slots));
#define PUSH(v) (*(ngp < EMU_HOST_GP_ARG_REGS ? &gp[ngp++] : &stack[nstack++]) = (v))
	PUSH(first);
	for (;; n++) {
		if (n == IM_MAX_PAIRS) {
			dprintf(2, "[mldr/emu32] input method call with more than %d attributes\n", IM_MAX_PAIRS);
			return -EINVAL;
		}
		if (emu_copy_from_guest(&w[2 * n], (const void*)(uintptr_t)(pairs + 8 * n), 4) != 0)
			return -EFAULT;
		if (w[2 * n] == 0)
			break;
		if (emu_copy_from_guest(&w[2 * n + 1], (const void*)(uintptr_t)(pairs + 8 * n + 4), 4) != 0)
			return -EFAULT;
		char name[64];
		if (emu_dlsym32_copy_cstr(w[2 * n], name, sizeof(name)) != 0)
			name[0] = 0;
		const char* cb_type = NULL;
		kinds[n] = im_value_of(name, &cb_type);
		uint64_t value = w[2 * n + 1];
		if (get) {
			value = (uint64_t)(uintptr_t)&slots[n];
		} else if (kinds[n] == IM_CALLBACK) {
			value = (uint64_t)(uintptr_t)im_callback(w[2 * n + 1], cb_type);
		}
		PUSH(w[2 * n]); // the name: the guest's string, which Xlib reads (and returns, for the first it refuses)
		PUSH(value);
	}
	PUSH(0);
#undef PUSH
	const struct emu_aapcs64_ret ret = emu_host_invoke(fn, gp, fp, stack, nstack);
	*result = ret.x0;
	if (get) {
		for (size_t i = 0; i < n; i++) {
			uint32_t v = (uint32_t)slots[i];
			if (kinds[i] == IM_STYLES && slots[i] != 0)
				v = emu_hostlib32_host_object(&emu_hl_lib_X11, "XIMStyles", (void*)(uintptr_t)slots[i]);
			if (put32(w[2 * i + 1], v) != 0)
				return -EFAULT;
		}
	}
	return 0;
}

static int im_thunk(struct emu_i386_state* st, void* host_fn, bool get, bool returns_pointer)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	uint64_t r = 0;
	const int err = im_call(st, host_fn, a[0], (uint32_t)(st->esp + 8u), get, &r);
	if (err != 0)
		return err;
	if (returns_pointer && r >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] input method call returned a pointer above 4 GiB\n");
		r = 0;
	}
	st->eax = (uint32_t)r;
	return 0;
}

static int thunk_create_ic(struct emu_i386_state* st, void* host_fn) { return im_thunk(st, host_fn, false, true); }
static int thunk_set_values(struct emu_i386_state* st, void* host_fn) { return im_thunk(st, host_fn, false, true); }
static int thunk_get_values(struct emu_i386_state* st, void* host_fn) { return im_thunk(st, host_fn, true, true); }
static int thunk_nested_list(struct emu_i386_state* st, void* host_fn) { return im_thunk(st, host_fn, false, true); }

const struct emu_dlsym32_thunk emu_hostlib32_x11_thunks[] = {
	{ "XChangeProperty", thunk_change_property, true },
	{ "XCloseDisplay", thunk_close_display, true },
	{ "XCreateIC", thunk_create_ic, true },
	{ "XGetICValues", thunk_get_values, true },
	{ "XGetIMValues", thunk_get_values, true },
	{ "XGetWindowProperty", thunk_get_window_property, true },
	{ "XIChangeProperty", thunk_xi_change_property, true },
	{ "XIGetProperty", thunk_xi_get_property, true },
	{ "XOpenDisplay", thunk_open_display, true },
	{ "XRRChangeOutputProperty", thunk_change_property, true },
	{ "XRRChangeProviderProperty", thunk_change_property, true },
	{ "XRRGetOutputProperty", thunk_rr_get_output_property, true },
	{ "XRRGetProviderProperty", thunk_rr_get_output_property, true },
	{ "XSetICValues", thunk_set_values, true },
	{ "XSetIMValues", thunk_set_values, true },
	{ "XVaCreateNestedList", thunk_nested_list, true },
	{ NULL, NULL, false },
};
