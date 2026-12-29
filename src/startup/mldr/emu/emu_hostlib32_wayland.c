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

// Thunks for the libwayland-client functions that take protocol tables and argument arrays, which the descriptions
// cannot convert: their layout follows the message signatures. A ppc guest is big-endian: every word of the guest's
// tables, argument arrays and wl_arrays that the thunks read or write is swapped. The data an array carries is the
// compositor's, in the host's byte order, and is left as it is: the guest reads it as such.
// - The guest's interfaces (struct wl_interface and the wl_message tables they point to) get host copies, made once per
//   guest interface and kept: libwayland keeps pointers to them in the proxies it makes. The strings stay the guest's.
// - wl_proxy_marshal_array_flags converts the guest's union wl_argument array (4-byte members) by the signature of the
//   request, which the host's description of the proxy's interface gives.
// - wl_proxy_add_dispatcher registers a host dispatcher that converts the event's arguments to a guest array and calls
//   the guest's dispatcher with the guest's message for the event.
// Proxies, displays and opaque handles below 4 GiB are passed as they are; those above 4 GiB (e.g. when emu_lowheap32
// is disabled for i386 under FEX on aarch64) are mapped through emu_hostlib32's opaque handle table.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_hostlib32.h"
#include "emu_hostobj32.h"
#include "emu_guest_alloc32.h"
#include "emu_x11_thunks.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_wayland_client;
extern const struct emu_hl_library emu_hl_lib_xkbcommon;

// Unwraps a guest Wayland handle/pointer without holding g_lock.
static int wl_to_host(uint32_t guest, void** out)
{
	if (guest == 0) {
		*out = NULL;
		return 0;
	}
	*out = emu_hostlib32_host_of(&emu_hl_lib_wayland_client, guest);
	return *out != NULL ? 0 : -EFAULT;
}

// Wraps a host Wayland proxy/object pointer without holding g_lock.
static int wl_to_guest(void* host, uint32_t* out)
{
	if (host == NULL) {
		*out = 0;
		return 0;
	}
	*out = emu_hostlib32_host_object(&emu_hl_lib_wayland_client, "struct wl_proxy", host);
	return *out != 0 ? 0 : -EFAULT;
}

// The protocol structs as the host has them (wayland-util.h)
struct host_message {
	const char* name;
	const char* signature;
	const struct host_interface** types;
};

struct host_interface {
	const char* name;
	int version;
	int method_count;
	const struct host_message* methods;
	int event_count;
	const struct host_message* events;
};

struct host_array {
	size_t size;
	size_t alloc;
	void* data;
};

// ... and as the guest has them
struct guest_message {
	uint32_t name;
	uint32_t signature;
	uint32_t types;
};

struct guest_interface {
	uint32_t name;
	int32_t version;
	int32_t method_count;
	uint32_t methods;
	int32_t event_count;
	uint32_t events;
};

struct guest_array {
	uint32_t size;
	uint32_t alloc;
	uint32_t data;
};

// A word of the guest's memory, as the thunks read and write it: in the guest's byte order
static inline uint32_t gw(uint32_t v)
{
	return emu_hostlib32_guest_abi() == EMU_HL_ABI_PPC32 ? __builtin_bswap32(v) : v;
}

#define MAX_ARGS 32 // more than any protocol message has (libwayland's own limit is 20)

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

// The host copies of guest interfaces
struct copy {
	uint32_t guest;
	struct host_interface* host;
};
static struct copy* g_copies;
static size_t g_ncopies, g_capcopies;

// The arguments a signature describes ("?" marks a nullable one, digits the version that added the message)
static size_t signature_args(const char* sig, char* types)
{
	size_t n = 0;
	for (; sig != NULL && *sig; sig++) {
		if ((*sig >= '0' && *sig <= '9') || *sig == '?')
			continue;
		if (n < MAX_ARGS && types != NULL)
			types[n] = *sig;
		n++;
	}
	return n;
}

static struct host_interface* copy_of(uint32_t guest);

static struct host_message* copy_messages(uint32_t guest, int32_t count)
{
	if (guest == 0 || count <= 0)
		return NULL;
	struct host_message* h = calloc((size_t)count, sizeof(*h));
	if (h == NULL)
		return NULL;
	for (int32_t i = 0; i < count; i++) {
		struct guest_message g;
		if (emu_copy_from_guest(&g, (const void*)(uintptr_t)(guest + 12u * (uint32_t)i), sizeof(g)) != 0)
			return NULL; // left allocated: the interface is unusable anyway
		g.name = gw(g.name);
		g.signature = gw(g.signature);
		g.types = gw(g.types);
		h[i].name = (const char*)(uintptr_t)g.name;
		h[i].signature = (const char*)(uintptr_t)g.signature;
		const size_t n = signature_args(h[i].signature, NULL);
		if (g.types != 0 && n > 0) {
			const struct host_interface** types = calloc(n, sizeof(*types));
			if (types == NULL)
				return NULL;
			for (size_t k = 0; k < n; k++) {
				uint32_t t = 0;
				if (emu_copy_from_guest(&t, (const void*)(uintptr_t)(g.types + 4u * (uint32_t)k), 4) != 0)
					return NULL;
				t = gw(t);
				types[k] = t ? copy_of(t) : NULL;
			}
			h[i].types = types;
		}
	}
	return h;
}

// The host copy of the guest's interface at `guest`, made if there is none (with g_lock held)
static struct host_interface* copy_of(uint32_t guest)
{
	for (size_t i = 0; i < g_ncopies; i++)
		if (g_copies[i].guest == guest)
			return g_copies[i].host;
	struct guest_interface g;
	if (emu_copy_from_guest(&g, (const void*)(uintptr_t)guest, sizeof(g)) != 0)
		return NULL;
	if (g_ncopies == g_capcopies) {
		const size_t ncap = g_capcopies ? 2 * g_capcopies : 64;
		struct copy* n = realloc(g_copies, ncap * sizeof(*n));
		if (n == NULL)
			return NULL;
		g_copies = n;
		g_capcopies = ncap;
	}
	struct host_interface* h = calloc(1, sizeof(*h));
	if (h == NULL)
		return NULL;
	g.name = gw(g.name);
	g.version = (int32_t)gw((uint32_t)g.version);
	g.method_count = (int32_t)gw((uint32_t)g.method_count);
	g.methods = gw(g.methods);
	g.event_count = (int32_t)gw((uint32_t)g.event_count);
	g.events = gw(g.events);
	// listed before its messages are copied: they may refer back to it
	g_copies[g_ncopies++] = (struct copy){ guest, h };
	h->name = (const char*)(uintptr_t)g.name;
	h->version = g.version;
	h->method_count = g.method_count;
	h->event_count = g.event_count;
	h->methods = copy_messages(g.methods, g.method_count);
	h->events = copy_messages(g.events, g.event_count);
	return h;
}

// The guest's message for a host one, when it is an event of a copied interface; 0 when it is not
static uint32_t guest_event(const struct host_message* msg)
{
	for (size_t i = 0; i < g_ncopies; i++) {
		const struct host_interface* h = g_copies[i].host;
		if (h->events != NULL && msg >= h->events && msg < h->events + h->event_count) {
			struct guest_interface g;
			if (emu_copy_from_guest(&g, (const void*)(uintptr_t)g_copies[i].guest, sizeof(g)) != 0)
				return 0;
			return gw(g.events) + 12u * (uint32_t)(msg - h->events);
		}
	}
	return 0;
}

// Another function of libwayland-client, next to `fn`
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

// The signature of request `opcode` of the proxy's interface
static const char* request_signature(const void* host_fn, void* proxy, uint32_t opcode)
{
	const struct host_interface* (*get_interface)(void*) = sibling(host_fn, "wl_proxy_get_interface");
	const struct host_interface* iface = get_interface != NULL ? get_interface(proxy) : NULL;
	if (iface == NULL) {
		// libwayland before 1.23: the interface by its name, among the guest's or the library's own
		const char* (*get_class)(void*) = sibling(host_fn, "wl_proxy_get_class");
		const char* name = get_class != NULL ? get_class(proxy) : NULL;
		for (size_t i = 0; name != NULL && iface == NULL && i < g_ncopies; i++)
			if (strcmp(g_copies[i].host->name, name) == 0)
				iface = g_copies[i].host;
		if (iface == NULL && name != NULL) {
			char sym[128];
			snprintf(sym, sizeof(sym), "%s_interface", name);
			iface = sibling(host_fn, sym);
		}
	}
	if (iface == NULL || opcode >= (uint32_t)iface->method_count || iface->methods == NULL)
		return NULL;
	return iface->methods[opcode].signature;
}

static int guest_args(const struct emu_i386_state* st, uint32_t* w, size_t n)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u * n > EMU_GUEST32_TOP || emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u * n) ? -EFAULT : 0;
}

static void forget_proxy(void* proxy);

typedef void* (*marshal_fn)(void*, uint32_t, const struct host_interface*, uint32_t, uint32_t, uint64_t*);

// struct wl_proxy* wl_proxy_marshal_array_flags(struct wl_proxy* proxy, uint32_t opcode,
//     const struct wl_interface* interface, uint32_t version, uint32_t flags, union wl_argument* args)
static int thunk_marshal_array_flags(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[6];
	if (guest_args(st, a, 6) != 0)
		return -EFAULT;
	void* proxy = NULL;
	if (wl_to_host(a[0], &proxy) != 0)
		return -EFAULT;
	pthread_mutex_lock(&g_lock);
	const char* sig = proxy != NULL ? request_signature(host_fn, proxy, a[1]) : NULL;
	const struct host_interface* iface = a[2] ? copy_of(a[2]) : NULL;
	pthread_mutex_unlock(&g_lock);
	if (sig == NULL || (a[2] != 0 && iface == NULL)) {
		dprintf(2, "[mldr/emu32] wl_proxy_marshal_array_flags: no signature or interface for request %u\n", a[1]);
		return -EINVAL;
	}
	char types[MAX_ARGS];
	const size_t n = signature_args(sig, types);
	if (n > MAX_ARGS)
		return -EINVAL;
	uint32_t w[MAX_ARGS] = { 0 };
	if (n > 0 && a[5] != 0 && emu_copy_from_guest(w, (const void*)(uintptr_t)a[5], 4 * n) != 0)
		return -EFAULT;
	for (size_t i = 0; i < n; i++)
		w[i] = gw(w[i]);
	uint64_t args[MAX_ARGS] = { 0 }; // union wl_argument is 8 bytes on 64-bit hosts
	struct host_array arrays[MAX_ARGS];
	for (size_t i = 0; i < n; i++) {
		switch (types[i]) {
		case 'i': case 'h': case 'f':
			args[i] = (uint64_t)(int64_t)(int32_t)w[i];
			break;
		case 'a': {
			struct guest_array g;
			if (w[i] == 0) {
				args[i] = 0;
				break;
			}
			if (emu_copy_from_guest(&g, (const void*)(uintptr_t)w[i], sizeof(g)) != 0)
				return -EFAULT;
			arrays[i] = (struct host_array){ gw(g.size), gw(g.alloc), (void*)(uintptr_t)gw(g.data) };
			args[i] = (uint64_t)(uintptr_t)&arrays[i];
			break;
		}
		case 'o': {
			void* obj = NULL;
			if (wl_to_host(w[i], &obj) != 0)
				return -EFAULT;
			args[i] = (uint64_t)(uintptr_t)obj;
			break;
		}
		default: // u, n, and string pointers (s), which are the guest's or below 4 GiB
			args[i] = w[i];
		}
	}
	void* r = ((marshal_fn)host_fn)(proxy, a[1], iface, a[3], a[4], n ? args : NULL);
	if (a[4] & 1) // WL_MARSHAL_FLAG_DESTROY: the proxy is gone
		forget_proxy(proxy);
	uint32_t gr = 0;
	if (wl_to_guest(r, &gr) != 0) {
		dprintf(2, "[mldr/emu32] wl_proxy_marshal_array_flags: failed to wrap proxy above 4 GiB\n");
		return -EFAULT;
	}
	st->eax = gr;
	return 0;
}

// What a guest dispatcher was registered with
struct dispatch {
	uint32_t fn;
	uint32_t data;
};

static int host_dispatch(const void* user, void* target, uint32_t opcode, const struct host_message* msg,
	uint64_t* args)
{
	const struct dispatch* d = user;
	char types[MAX_ARGS];
	const size_t n = signature_args(msg->signature, types);
	if (n > MAX_ARGS)
		return -1;
	// the guest's argument array, and room for the arrays and strings it may point to
	size_t extra = 0;
	for (size_t i = 0; i < n; i++) {
		if (types[i] == 'a' && args[i] != 0)
			extra += sizeof(struct guest_array) + ((uintptr_t)((struct host_array*)(uintptr_t)args[i])->data >=
				EMU_GUEST32_TOP ? ((struct host_array*)(uintptr_t)args[i])->size + 4 : 0);
		else if (types[i] == 's' && args[i] >= EMU_GUEST32_TOP)
			extra += strlen((const char*)(uintptr_t)args[i]) + 4;
	}
	const uint32_t block = emu_arena32_alloc(4 * (n ? n : 1) + extra, 0);
	if (block == 0)
		return -1;
	uint32_t w[MAX_ARGS];
	uint32_t next = block + 4 * (uint32_t)(n ? n : 1);
	int failed = 0;
	for (size_t i = 0; i < n && !failed; i++) {
		const uint64_t v = args[i];
		switch (types[i]) {
		case 'a': {
			const struct host_array* h = (const struct host_array*)(uintptr_t)v;
			if (h == NULL) {
				w[i] = 0;
				break;
			}
			const uint32_t at = next;
			next += sizeof(struct guest_array);
			struct guest_array g = { (uint32_t)h->size, (uint32_t)h->size, (uint32_t)(uintptr_t)h->data };
			if ((uintptr_t)h->data >= EMU_GUEST32_TOP) {
				g.data = next;
				failed |= emu_copy_to_guest((void*)(uintptr_t)next, h->data, h->size) != 0;
				next += (uint32_t)h->size + 4;
			}
			g.size = gw(g.size);
			g.alloc = gw(g.alloc);
			g.data = gw(g.data);
			failed |= emu_copy_to_guest((void*)(uintptr_t)at, &g, sizeof(g)) != 0;
			w[i] = at;
			break;
		}
		case 's':
			if (v >= EMU_GUEST32_TOP) {
				const size_t len = strlen((const char*)(uintptr_t)v) + 1;
				failed |= emu_copy_to_guest((void*)(uintptr_t)next, (const void*)(uintptr_t)v, len) != 0;
				w[i] = next;
				next += (uint32_t)len + 3;
			} else {
				w[i] = (uint32_t)v;
			}
			break;
		case 'o': case 'n': {
			uint32_t go = 0;
			if (wl_to_guest((void*)(uintptr_t)v, &go) != 0) {
				dprintf(2, "[mldr/emu32] a Wayland event with an object above 4 GiB could not be wrapped\n");
				failed = 1;
			}
			w[i] = go;
			break;
		}
		default:
			w[i] = (uint32_t)v;
		}
	}
	if (!failed && n > 0) {
		for (size_t i = 0; i < n; i++)
			w[i] = gw(w[i]);
		failed = emu_copy_to_guest((void*)(uintptr_t)block, w, 4 * n) != 0;
	}
	int r = -1;
	if (!failed) {
		uint32_t gtarget = 0;
		if (wl_to_guest(target, &gtarget) == 0) {
			pthread_mutex_lock(&g_lock);
			const uint32_t guest_msg = guest_event(msg);
			pthread_mutex_unlock(&g_lock);
			const uint32_t cb[5] = { d->data, gtarget, opcode, guest_msg, block };
			r = (int)emu_hostlib32_invoke_guest(d->fn, cb, 5);
		} else {
			dprintf(2, "[mldr/emu32] a Wayland event target above 4 GiB could not be wrapped\n");
		}
	}
	(void)emu_arena32_free(block, true);
	return r;
}

// The dispatchers registered, by proxy: freed with it
struct registered {
	void* proxy;
	struct dispatch* d;
};
static struct registered* g_reg;
static size_t g_nreg, g_capreg;

static void forget_proxy(void* proxy)
{
	struct dispatch* old = NULL;
	pthread_mutex_lock(&g_lock);
	for (size_t i = 0; i < g_nreg; i++) {
		if (g_reg[i].proxy == proxy) {
			old = g_reg[i].d;
			g_reg[i] = g_reg[--g_nreg];
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	free(old);
}

typedef int (*add_dispatcher_fn)(void*, int (*)(const void*, void*, uint32_t, const struct host_message*, uint64_t*),
	const void*, void*);

// int wl_proxy_add_dispatcher(struct wl_proxy* proxy, wl_dispatcher_func_t dispatcher, const void* dispatcher_data,
//     void* data)
static int thunk_add_dispatcher(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[4];
	if (guest_args(st, a, 4) != 0)
		return -EFAULT;
	void* proxy = NULL;
	if (wl_to_host(a[0], &proxy) != 0)
		return -EFAULT;
	struct dispatch* d = malloc(sizeof(*d));
	if (d == NULL)
		return -ENOMEM;
	d->fn = a[1];
	d->data = a[2];
	const int r = ((add_dispatcher_fn)host_fn)(proxy, host_dispatch, d, (void*)(uintptr_t)a[3]);
	if (r != 0) {
		free(d); // the proxy has a dispatcher or listener already
	} else {
		pthread_mutex_lock(&g_lock);
		if (g_nreg == g_capreg) {
			const size_t ncap = g_capreg ? 2 * g_capreg : 64;
			struct registered* n = realloc(g_reg, ncap * sizeof(*n));
			if (n != NULL) {
				g_reg = n;
				g_capreg = ncap;
			}
		}
		if (g_nreg < g_capreg)
			g_reg[g_nreg++] = (struct registered){ proxy, d };
		pthread_mutex_unlock(&g_lock);
	}
	st->eax = (uint32_t)r;
	return 0;
}

// void wl_proxy_destroy(struct wl_proxy* proxy)
static int thunk_proxy_destroy(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[1];
	if (guest_args(st, a, 1) != 0)
		return -EFAULT;
	void* proxy = NULL;
	if (wl_to_host(a[0], &proxy) != 0)
		return -EFAULT;
	((void (*)(void*))host_fn)(proxy);
	forget_proxy(proxy);
	st->eax = 0;
	return 0;
}

// The keysyms of a key (libxkbcommon): the functions return how many there are and point *syms_out to them, in memory
// the keymap owns. The guest gets them as its own copy, in its byte order: a block of the calling thread's, which stays
// until that thread asks for the keysyms again (the callers read them at once).
static __thread uint32_t t_syms;
static __thread size_t t_syms_cap;

static int publish_syms(uint32_t out, const uint32_t* syms, int count)
{
	if (out == 0)
		return 0;
	uint32_t at = 0;
	if (count > 0 && syms != NULL) {
		if ((size_t)count > t_syms_cap) {
			if (t_syms != 0)
				(void)emu_arena32_free(t_syms, true);
			t_syms = emu_arena32_alloc(4 * (size_t)count, 0);
			t_syms_cap = t_syms != 0 ? (size_t)count : 0;
			if (t_syms == 0)
				return -ENOMEM;
		}
		uint32_t* w = malloc(4 * (size_t)count);
		if (w == NULL)
			return -ENOMEM;
		for (int i = 0; i < count; i++)
			w[i] = gw(syms[i]);
		const int failed = emu_copy_to_guest((void*)(uintptr_t)t_syms, w, 4 * (size_t)count);
		free(w);
		if (failed != 0)
			return -EFAULT;
		at = t_syms;
	}
	uint32_t p = gw(at);
	return emu_copy_to_guest((void*)(uintptr_t)out, &p, 4) != 0 ? -EFAULT : 0;
}

// int xkb_keymap_key_get_syms_by_level(struct xkb_keymap* keymap, xkb_keycode_t key, xkb_layout_index_t layout,
//     xkb_level_index_t level, const xkb_keysym_t** syms_out)
static int thunk_keymap_key_get_syms_by_level(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[5];
	if (guest_args(st, a, 5) != 0)
		return -EFAULT;
	void* keymap = a[0] ? emu_hostlib32_host_of(&emu_hl_lib_xkbcommon, a[0]) : NULL;
	if (a[0] != 0 && keymap == NULL)
		return -EFAULT;
	const uint32_t* syms = NULL;
	const int n = ((int (*)(void*, uint32_t, uint32_t, uint32_t, const uint32_t**))host_fn)(
		keymap, a[1], a[2], a[3], &syms);
	const int r = publish_syms(a[4], syms, n);
	if (r != 0)
		return r;
	st->eax = (uint32_t)n;
	return 0;
}

// int xkb_state_key_get_syms(struct xkb_state* state, xkb_keycode_t key, const xkb_keysym_t** syms_out)
static int thunk_state_key_get_syms(struct emu_i386_state* st, void* host_fn)
{
	uint32_t a[3];
	if (guest_args(st, a, 3) != 0)
		return -EFAULT;
	void* state = a[0] ? emu_hostlib32_host_of(&emu_hl_lib_xkbcommon, a[0]) : NULL;
	if (a[0] != 0 && state == NULL)
		return -EFAULT;
	const uint32_t* syms = NULL;
	const int n = ((int (*)(void*, uint32_t, const uint32_t**))host_fn)(state, a[1], &syms);
	const int r = publish_syms(a[2], syms, n);
	if (r != 0)
		return r;
	st->eax = (uint32_t)n;
	return 0;
}

void emu_hostlib32_wayland_fork_lock(void)
{
	pthread_mutex_lock(&g_lock);
}

void emu_hostlib32_wayland_fork_unlock(bool is_child)
{
	if (is_child)
		pthread_mutex_init(&g_lock, NULL);
	else
		pthread_mutex_unlock(&g_lock);
}

// Sorted by name
const struct emu_dlsym32_thunk emu_hostlib32_wayland_thunks[] = {
	{ "wl_proxy_add_dispatcher", thunk_add_dispatcher, true },
	{ "wl_proxy_destroy", thunk_proxy_destroy, true },
	{ "wl_proxy_marshal_array_flags", thunk_marshal_array_flags, true },
	{ "xkb_keymap_key_get_syms_by_level", thunk_keymap_key_get_syms_by_level, true },
	{ "xkb_state_key_get_syms", thunk_state_key_get_syms, true },
	{ NULL, NULL, false },
};
