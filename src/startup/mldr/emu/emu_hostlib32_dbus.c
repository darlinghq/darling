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

// Thunks for libdbus's iterators. DBusMessageIter and DBusSignatureIter are the library's own state, which dbus.h
// declares as a struct of placeholders: the host's state (with its 64-bit pointers) does not fit the guest's struct and
// cannot be converted field by field. So the host keeps an iterator for each guest one, found by the guest's address:
// - an iterator the library fills (dbus_message_iter_init, _init_append, _recurse, _open_container, and
//   dbus_signature_iter_init, _recurse) gets the host's for its address, and the guest's bytes are stamped with that
//   address;
// - an iterator the library reads or advances is looked up by its address. One whose stamp names another address is a
//   copy, made by assignment: it gets a copy of that iterator's host state, as that state is when the copy is first
//   used. One without a stamp is a closed one (DBUS_MESSAGE_ITER_INIT_CLOSED is zeros), and gets zeros.
// The values iterators read and write have the guest's sizes and byte order: dbus_message_iter_get_basic,
// _get_fixed_array, _append_basic and _append_fixed_array convert them (a string value is a pointer). The elements of a
// fixed array that a big-endian guest reads are a converted copy, kept until the iterator reads another one.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_dlsym32.h"
#include "emu_guest_alloc32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// At least the host's sizeof(DBusMessageIter) and sizeof(DBusSignatureIter) (72 and 32 bytes on 64-bit hosts)
#define HOST_ITER_SIZE 128
#define STAMP_MAGIC 0x49425344u // "DSBI"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct slot { uint32_t guest; void* host; void* elements; }* g_slots;
static size_t g_nslots, g_used; // open addressing; g_nslots is a power of two

static struct slot* find_slot(uint32_t guest)
{
	size_t i = (guest * 2654435761u) & (g_nslots - 1);
	while (g_slots[i].guest != 0 && g_slots[i].guest != guest)
		i = (i + 1) & (g_nslots - 1);
	return &g_slots[i];
}

static bool grow(void)
{
	const size_t n = g_nslots ? g_nslots * 2 : 256;
	struct slot* old = g_slots;
	const size_t old_n = g_nslots;
	g_slots = calloc(n, sizeof(*g_slots));
	if (g_slots == NULL) {
		g_slots = old;
		return false;
	}
	g_nslots = n;
	for (size_t i = 0; i < old_n; i++)
		if (old[i].guest != 0)
			*find_slot(old[i].guest) = old[i];
	free(old);
	return true;
}

// The host iterator of the guest's at `guest`, made if there is none (with g_lock held); NULL when out of memory
static void* host_iter(uint32_t guest)
{
	if ((g_used + 1) * 2 > g_nslots && !grow())
		return NULL;
	struct slot* s = find_slot(guest);
	if (s->guest == 0) {
		void* h = calloc(1, HOST_ITER_SIZE);
		if (h == NULL)
			return NULL;
		s->guest = guest;
		s->host = h;
		g_used++;
	}
	return s->host;
}

static void* existing_iter(uint32_t guest)
{
	if (g_nslots == 0)
		return NULL;
	const struct slot* s = find_slot(guest);
	return s->guest == guest ? s->host : NULL;
}

static int stamp(uint32_t guest)
{
	const uint32_t st[2] = { STAMP_MAGIC, guest };
	return emu_copy_to_guest((void*)(uintptr_t)guest, st, sizeof(st));
}

// The host iterator for one the guest hands over to be read or advanced
static void* iter_in(uint32_t guest)
{
	if (guest == 0)
		return NULL;
	uint32_t st[2];
	if (emu_copy_from_guest(st, (const void*)(uintptr_t)guest, sizeof(st)) != 0)
		return NULL;
	pthread_mutex_lock(&g_lock);
	void* h = NULL;
	if (st[0] == STAMP_MAGIC && st[1] == guest)
		h = existing_iter(guest);
	if (h == NULL) {
		const void* source = st[0] == STAMP_MAGIC ? existing_iter(st[1]) : NULL;
		h = host_iter(guest);
		if (h != NULL) {
			if (source != NULL)
				memcpy(h, source, HOST_ITER_SIZE);
			else
				memset(h, 0, HOST_ITER_SIZE);
			if (source != NULL && stamp(guest) != 0)
				h = NULL;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return h;
}

// The host iterator for one the library fills
static void* iter_out(uint32_t guest)
{
	if (guest == 0)
		return NULL;
	pthread_mutex_lock(&g_lock);
	void* h = host_iter(guest);
	if (h != NULL && stamp(guest) != 0)
		h = NULL;
	pthread_mutex_unlock(&g_lock);
	return h;
}

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

// A call whose arguments are iterators and words, described by `spec`: its first character is the result (v: none,
// i: an int, p: a pointer, which must be below 4 GiB), then one per argument: M/m a message iterator read/filled, S/s a
// signature iterator read/filled (the same host table serves both), w a word passed zero-extended (pointers, unsigned
// values), n a signed int
#define MAX_ARGS 6
typedef uint64_t (*host_call_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

static int spec_call(struct emu_i386_state* st, void* host_fn, const char* spec)
{
	const size_t n = strlen(spec) - 1;
	uint32_t a[MAX_ARGS] = { 0 };
	uint64_t h[MAX_ARGS] = { 0 };
	if (n > MAX_ARGS || guest_args(st, a, n) != 0)
		return -EFAULT;
	for (size_t i = 0; i < n; i++) {
		const char k = spec[1 + i];
		if (k == 'M' || k == 'S' || k == 'm' || k == 's') {
			void* it = (k == 'M' || k == 'S') ? iter_in(a[i]) : iter_out(a[i]);
			if (it == NULL && a[i] != 0)
				return -ENOMEM;
			h[i] = (uint64_t)(uintptr_t)it;
		} else if (k == 'n') {
			h[i] = (uint64_t)(int64_t)(int32_t)a[i];
		} else {
			h[i] = a[i];
		}
	}
	const uint64_t r = ((host_call_fn)host_fn)(h[0], h[1], h[2], h[3], h[4], h[5]);
	if (spec[0] == 'p' && r >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] a dbus iterator function returned a pointer above 4 GiB\n");
		return -EFAULT;
	}
	st->eax = spec[0] == 'v' ? 0 : (uint32_t)r;
	return 0;
}

#define SPEC_THUNK(fn, spec) \
	static int thunk_##fn(struct emu_i386_state* st, void* host_fn) { return spec_call(st, host_fn, spec); }

SPEC_THUNK(iter_init, "iwm")                  // dbus_bool_t (DBusMessage*, DBusMessageIter*)
SPEC_THUNK(iter_init_append, "vwm")           // void (DBusMessage*, DBusMessageIter*)
SPEC_THUNK(iter_out_only, "vm")               // void (DBusMessageIter*): init_closed
SPEC_THUNK(iter_in_int, "iM")                 // has_next, next, get_arg_type, get_element_type, get_element_count,
                                              // get_array_len
SPEC_THUNK(iter_in_ptr, "pM")                 // get_signature (a string the caller frees with dbus_free)
SPEC_THUNK(iter_recurse, "vMm")               // void (DBusMessageIter*, DBusMessageIter* sub)
SPEC_THUNK(iter_open_container, "iMnwm")      // dbus_bool_t (DBusMessageIter*, int, const char*, DBusMessageIter*)
SPEC_THUNK(iter_close_container, "iMM")       // dbus_bool_t (DBusMessageIter*, DBusMessageIter*)
SPEC_THUNK(iter_abandon_container, "vMM")     // void (DBusMessageIter*, DBusMessageIter*), and _if_open
SPEC_THUNK(sig_init, "vsw")                   // void (DBusSignatureIter*, const char*)
SPEC_THUNK(sig_in_int, "iS")                  // get_current_type, get_element_type, next
SPEC_THUNK(sig_in_ptr, "pS")                  // get_signature
SPEC_THUNK(sig_recurse, "vSs")                // void (const DBusSignatureIter*, DBusSignatureIter*)

// dbus-protocol.h's type codes
enum {
	TYPE_BYTE = 'y', TYPE_BOOLEAN = 'b', TYPE_INT16 = 'n', TYPE_UINT16 = 'q', TYPE_INT32 = 'i', TYPE_UINT32 = 'u',
	TYPE_INT64 = 'x', TYPE_UINT64 = 't', TYPE_DOUBLE = 'd', TYPE_STRING = 's', TYPE_OBJECT_PATH = 'o',
	TYPE_SIGNATURE = 'g', TYPE_UNIX_FD = 'h',
};

static bool is_string_type(int type)
{
	return type == TYPE_STRING || type == TYPE_OBJECT_PATH || type == TYPE_SIGNATURE;
}

// The guest's size of a basic value; 0 for another type
static size_t basic_size(int type)
{
	switch (type) {
	case TYPE_BYTE: return 1;
	case TYPE_INT16: case TYPE_UINT16: return 2;
	case TYPE_BOOLEAN: case TYPE_INT32: case TYPE_UINT32: case TYPE_UNIX_FD: return 4;
	case TYPE_INT64: case TYPE_UINT64: case TYPE_DOUBLE: return 8;
	case TYPE_STRING: case TYPE_OBJECT_PATH: case TYPE_SIGNATURE: return 4; // a pointer
	default: return 0;
	}
}

static bool guest_be(void)
{
	return emu_hostlib32_guest_abi() != EMU_HL_ABI_I386;
}

// A value of `size` bytes between the host's byte order and the guest's
static void to_guest_order(unsigned char* v, size_t size)
{
	if (!guest_be())
		return;
	for (size_t i = 0; i < size / 2; i++) {
		const unsigned char t = v[i];
		v[i] = v[size - 1 - i];
		v[size - 1 - i] = t;
	}
}

static int put_word(uint32_t guest, uint32_t value)
{
	uint32_t w;
	emu_hostlib32_store32(&w, value);
	return emu_copy_to_guest((void*)(uintptr_t)guest, &w, 4);
}

static int get_word(uint32_t guest, uint32_t* value)
{
	uint32_t w;
	if (emu_copy_from_guest(&w, (const void*)(uintptr_t)guest, 4) != 0)
		return -1;
	*value = emu_hostlib32_load32(&w);
	return 0;
}

// A copy of n elements of `size` bytes in the other byte order; NULL when out of memory or above 4 GiB
static void* swapped_elements(const void* elements, size_t size, int n)
{
	if (n <= 0)
		n = 0;
	unsigned char* copy = malloc((size_t)n * size + 1);
	if (copy == NULL || (uintptr_t)copy + (size_t)n * size >= EMU_GUEST32_TOP) {
		free(copy);
		return NULL;
	}
	memcpy(copy, elements, (size_t)n * size);
	for (int i = 0; i < n; i++)
		to_guest_order(copy + (size_t)i * size, size);
	return copy;
}

// Another function of libdbus, next to `fn`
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

// void dbus_message_iter_get_basic(DBusMessageIter*, void* value)
static int thunk_iter_get_basic(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[2];
	if (guest_args(st, a, 2) != 0)
		return -EFAULT;
	void* it = iter_in(a[0]);
	int (*arg_type)(void*) = sibling(host_fn, "dbus_message_iter_get_arg_type");
	if (it == NULL || arg_type == NULL)
		return -EFAULT;
	const int type = arg_type(it);
	union { uint64_t u64; double d; const char* str; unsigned char bytes[8]; } v = { 0 };
	((void (*)(void*, void*))host_fn)(it, &v);
	st->eax = 0;
	const size_t size = basic_size(type);
	if (size == 0 || a[1] == 0)
		return 0;
	if (is_string_type(type)) {
		if ((uintptr_t)v.str >= EMU_GUEST32_TOP) {
			dprintf(2, "[mldr/emu32] a dbus string value is above 4 GiB\n");
			return -EFAULT;
		}
		return put_word(a[1], (uint32_t)(uintptr_t)v.str) ? -EFAULT : 0;
	}
	to_guest_order(v.bytes, size);
	return emu_copy_to_guest((void*)(uintptr_t)a[1], v.bytes, size) ? -EFAULT : 0;
}

// dbus_bool_t dbus_message_iter_append_basic(DBusMessageIter*, int type, const void* value)
static int thunk_iter_append_basic(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	void* it = iter_in(a[0]);
	const int type = (int)a[1];
	const size_t size = basic_size(type);
	union { uint64_t u64; const char* str; unsigned char bytes[8]; } v = { 0 };
	if (it == NULL || a[2] == 0 || size == 0) {
		st->eax = 0;
		return it == NULL ? -EFAULT : 0;
	}
	if (is_string_type(type)) {
		uint32_t p;
		if (get_word(a[2], &p) != 0)
			return -EFAULT;
		v.str = (const char*)(uintptr_t)p;
	} else if (emu_copy_from_guest(v.bytes, (const void*)(uintptr_t)a[2], size) != 0) {
		return -EFAULT;
	} else {
		to_guest_order(v.bytes, size); // and back: the same swap
	}
	st->eax = (uint32_t)((int (*)(void*, int, const void*))host_fn)(it, type, &v);
	return 0;
}

// dbus_bool_t dbus_message_iter_append_fixed_array(DBusMessageIter*, int element_type, const void* value, int n):
// value points to the pointer to the elements, whose layout is the same
static int thunk_iter_append_fixed_array(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[4];
	if (guest_args(st, a, 4) != 0)
		return -EFAULT;
	void* it = iter_in(a[0]);
	uint32_t p = 0;
	if (it == NULL || (a[2] != 0 && get_word(a[2], &p) != 0))
		return -EFAULT;
	const void* elements = (const void*)(uintptr_t)p;
	const size_t size = basic_size((int)a[1]);
	void* copy = NULL;
	if (guest_be() && size > 1 && p != 0 && (int)a[3] > 0) {
		if ((copy = swapped_elements(elements, size, (int)a[3])) == NULL)
			return -ENOMEM;
		elements = copy;
	}
	st->eax = (uint32_t)((int (*)(void*, int, const void*, int))host_fn)(it, (int)a[1], a[2] ? &elements : NULL,
		(int)a[3]);
	free(copy);
	return 0;
}

// void dbus_message_iter_get_fixed_array(DBusMessageIter*, void* value, int* n): value receives a pointer to the
// elements, in the message
static int thunk_iter_get_fixed_array(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	void* it = iter_in(a[0]);
	if (it == NULL)
		return -EFAULT;
	const void* elements = NULL;
	int n = 0;
	// the iterator is one recursed into the array: its current value is the first element
	int (*arg_type)(void*) = sibling(host_fn, "dbus_message_iter_get_arg_type");
	const size_t size = guest_be() && arg_type != NULL ? basic_size(arg_type(it)) : 0;
	((void (*)(void*, const void**, int*))host_fn)(it, &elements, &n);
	if (size > 1 && elements != NULL) {
		void* copy = swapped_elements(elements, size, n);
		if (copy == NULL)
			return -ENOMEM;
		pthread_mutex_lock(&g_lock);
		struct slot* s = g_nslots ? find_slot(a[0]) : NULL;
		if (s != NULL && s->guest == a[0]) {
			free(s->elements);
			s->elements = copy;
		}
		pthread_mutex_unlock(&g_lock);
		elements = copy;
	}
	if ((uintptr_t)elements >= EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] dbus array elements above 4 GiB\n");
		return -EFAULT;
	}
	st->eax = 0;
	if ((a[1] != 0 && put_word(a[1], (uint32_t)(uintptr_t)elements) != 0) ||
	    (a[2] != 0 && put_word(a[2], (uint32_t)n) != 0))
		return -EFAULT;
	return 0;
}

void emu_hostlib32_dbus_fork_lock(void)
{
	pthread_mutex_lock(&g_lock);
}

void emu_hostlib32_dbus_fork_unlock(bool is_child)
{
	if (is_child)
		pthread_mutex_init(&g_lock, NULL);
	else
		pthread_mutex_unlock(&g_lock);
}

// Sorted by name
const struct emu_dlsym32_thunk emu_hostlib32_dbus_thunks[] = {
	{ "dbus_message_iter_abandon_container", thunk_iter_abandon_container, true },
	{ "dbus_message_iter_abandon_container_if_open", thunk_iter_abandon_container, true },
	{ "dbus_message_iter_append_basic", thunk_iter_append_basic, true },
	{ "dbus_message_iter_append_fixed_array", thunk_iter_append_fixed_array, true },
	{ "dbus_message_iter_close_container", thunk_iter_close_container, true },
	{ "dbus_message_iter_get_arg_type", thunk_iter_in_int, true },
	{ "dbus_message_iter_get_array_len", thunk_iter_in_int, true },
	{ "dbus_message_iter_get_basic", thunk_iter_get_basic, true },
	{ "dbus_message_iter_get_element_count", thunk_iter_in_int, true },
	{ "dbus_message_iter_get_element_type", thunk_iter_in_int, true },
	{ "dbus_message_iter_get_fixed_array", thunk_iter_get_fixed_array, true },
	{ "dbus_message_iter_get_signature", thunk_iter_in_ptr, true },
	{ "dbus_message_iter_has_next", thunk_iter_in_int, true },
	{ "dbus_message_iter_init", thunk_iter_init, true },
	{ "dbus_message_iter_init_append", thunk_iter_init_append, true },
	{ "dbus_message_iter_init_closed", thunk_iter_out_only, true },
	{ "dbus_message_iter_next", thunk_iter_in_int, true },
	{ "dbus_message_iter_open_container", thunk_iter_open_container, true },
	{ "dbus_message_iter_recurse", thunk_iter_recurse, true },
	{ "dbus_signature_iter_get_current_type", thunk_sig_in_int, true },
	{ "dbus_signature_iter_get_element_type", thunk_sig_in_int, true },
	{ "dbus_signature_iter_get_signature", thunk_sig_in_ptr, true },
	{ "dbus_signature_iter_init", thunk_sig_init, true },
	{ "dbus_signature_iter_next", thunk_sig_in_int, true },
	{ "dbus_signature_iter_recurse", thunk_sig_recurse, true },
	{ NULL, NULL, false },
};
