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

// A 32-bit program (i386 or PowerPC) that uses the host's libwayland-cursor and libxkbcommon through Darling's wrappers
// (libwayland-cursor.dylib and libxkbcommon.dylib, src/native), as the Wayland backends of AppKit and CoreGraphics do: in
// process through the bridge (src/startup/mldr/emu/emu_hostlib32.c and the thunks of emu_hostlib32_wayland.c). It covers
// the keysyms libxkbcommon returns for a key (an array the library owns, whose 32-bit values a big-endian guest reads
// swapped) and its other functions that return numbers and strings, and, with a compositor, the structs of libwayland-cursor
// (the cursor, its images, the hotspot) on a wl_shm of a connection made with the guest's own protocol tables
// (tests/mldr/i386_wayland.c covers libwayland-client itself).
//
//   wayland-scanner private-code /usr/share/wayland/wayland.xml protocol.c
//   clang -target i386-apple-macos10.13 -isysroot $SDK -I/usr/include -o i386_xkb_cursor tests/mldr/i386_xkb_cursor.c \
//     protocol.c $N/libwayland-client.dylib $N/libwayland-cursor.dylib $N/libxkbcommon.dylib
//
// where $N is the directory of the installed wrappers (usr/libexec/darling/usr/lib/native). Run it in Darling with
// WAYLAND_DISPLAY naming (by its full path on the host) the socket of a compositor, a headless sway for instance:
// without one only the libxkbcommon checks run. tests/ppc-hostlibs/build.sh builds it for ppc.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client-core.h>
#include <wayland-cursor.h>
#include <wayland-util.h>
#include <xkbcommon/xkbcommon.h>

extern const struct wl_interface wl_registry_interface;
extern const struct wl_interface wl_callback_interface;
extern const struct wl_interface wl_compositor_interface;
extern const struct wl_interface wl_surface_interface;
extern const struct wl_interface wl_shm_interface;

static int g_failed;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) g_failed++; } while (0)

// The opcodes of the requests used (wayland.xml)
enum { DISPLAY_SYNC = 0, DISPLAY_GET_REGISTRY = 1, REGISTRY_BIND = 0, COMPOSITOR_CREATE_SURFACE = 0, SURFACE_DESTROY = 0,
	SURFACE_COMMIT = 6 };

static struct {
	int globals;
	uint32_t compositor_name, compositor_version, shm_name, shm_version;
	char first_interface[64];
	int sync_done;
	uint32_t sync_data;
	int formats;
	int argb8888, xrgb8888;
	int dispatchers_with_user_data;
} g;

// The proxy of a request that makes an object: the new object has the interface given, at the version given
static struct wl_proxy* request(struct wl_proxy* proxy, uint32_t opcode, const struct wl_interface* interface,
	uint32_t version, uint32_t flags, union wl_argument* args)
{
	return wl_proxy_marshal_array_flags(proxy, opcode, interface, version, flags, args);
}

// wl_registry events: global(name, interface, version), global_remove(name)
static int registry_dispatch(const void* data, void* target, uint32_t opcode, const struct wl_message* msg,
	union wl_argument* args)
{
	(void)target;
	if (data == (const void*)0x1234)
		g.dispatchers_with_user_data++;
	if (opcode != 0 || strcmp(msg->name, "global") != 0 || strcmp(msg->signature, "usu") != 0)
		return 0;
	g.globals++;
	if (g.first_interface[0] == 0)
		snprintf(g.first_interface, sizeof(g.first_interface), "%s", args[1].s);
	if (strcmp(args[1].s, "wl_compositor") == 0) {
		g.compositor_name = args[0].u;
		g.compositor_version = args[2].u;
	} else if (strcmp(args[1].s, "wl_shm") == 0) {
		g.shm_name = args[0].u;
		g.shm_version = args[2].u;
	}
	return 0;
}

// wl_callback.done(callback_data)
static int callback_dispatch(const void* data, void* target, uint32_t opcode, const struct wl_message* msg,
	union wl_argument* args)
{
	(void)data; (void)target;
	if (opcode == 0 && strcmp(msg->name, "done") == 0) {
		g.sync_done++;
		g.sync_data = args[0].u;
	}
	return 0;
}

// wl_shm.format(format)
static int shm_dispatch(const void* data, void* target, uint32_t opcode, const struct wl_message* msg,
	union wl_argument* args)
{
	(void)data; (void)target;
	if (opcode == 0 && strcmp(msg->name, "format") == 0) {
		g.formats++;
		g.argb8888 |= args[0].u == 0;
		g.xrgb8888 |= args[0].u == 1;
	}
	return 0;
}

static void test_wayland(void)
{
	struct wl_display* display = wl_display_connect(NULL);
	CHECK(display != NULL, "wl_display_connect");
	if (display == NULL)
		return;
	CHECK(wl_display_get_fd(display) >= 0, "wl_display_get_fd (%d)", wl_display_get_fd(display));
	CHECK(wl_display_get_error(display) == 0, "no protocol error yet");

	union wl_argument none[1] = { { .o = NULL } };
	struct wl_proxy* registry = request((struct wl_proxy*)display, DISPLAY_GET_REGISTRY, &wl_registry_interface, 1, 0,
		none);
	CHECK(registry != NULL, "wl_display.get_registry makes a proxy");
	if (registry == NULL)
		return;
	CHECK(wl_proxy_add_dispatcher(registry, registry_dispatch, (const void*)0x1234, NULL) == 0,
		"wl_proxy_add_dispatcher on the registry");
	CHECK(wl_display_roundtrip(display) >= 0, "wl_display_roundtrip");
	CHECK(g.globals > 0 && g.dispatchers_with_user_data == g.globals, "the registry announced %d globals to the dispatcher",
		g.globals);
	CHECK(g.first_interface[0] != 0, "the interface name of the first global arrived as a string (%s)", g.first_interface);
	CHECK(g.compositor_name != 0 && g.compositor_version >= 4, "wl_compositor is global %u, version %u",
		g.compositor_name, g.compositor_version);

	// wl_registry.bind(name, interface, version, id): the new object has the interface of the guest's table
	uint32_t version = g.compositor_version < 4 ? g.compositor_version : 4;
	union wl_argument bind[4] = { { .u = g.compositor_name }, { .s = "wl_compositor" }, { .u = version }, { .o = NULL } };
	struct wl_proxy* compositor = request(registry, REGISTRY_BIND, &wl_compositor_interface, version, 0, bind);
	CHECK(compositor != NULL && wl_proxy_get_version(compositor) == version, "wl_registry.bind makes a wl_compositor of version %u",
		version);
	if (compositor != NULL) {
		struct wl_proxy* surface = request(compositor, COMPOSITOR_CREATE_SURFACE, &wl_surface_interface, version, 0, none);
		CHECK(surface != NULL, "wl_compositor.create_surface");
		if (surface != NULL) {
			CHECK(wl_proxy_get_user_data(surface) == NULL, "wl_proxy_get_user_data of a new proxy is NULL");
			request(surface, SURFACE_COMMIT, NULL, version, 0, NULL);
			request(surface, SURFACE_DESTROY, NULL, version, WL_MARSHAL_FLAG_DESTROY, NULL);
		}
	}

	// wl_display.sync: the callback's done event carries a number
	struct wl_proxy* callback = request((struct wl_proxy*)display, DISPLAY_SYNC, &wl_callback_interface, 1, 0, none);
	CHECK(callback != NULL && wl_proxy_add_dispatcher(callback, callback_dispatch, NULL, NULL) == 0, "wl_display.sync");
	CHECK(wl_display_roundtrip(display) >= 0 && g.sync_done == 1, "the callback's done event reached the dispatcher (%d, data %u)",
		g.sync_done, g.sync_data);
	CHECK(wl_display_get_error(display) == 0, "no protocol error after the requests");

	// wl_shm: its formats are events with a number, and wl_cursor takes the proxy
	if (g.shm_name != 0) {
		union wl_argument bind_shm[4] = { { .u = g.shm_name }, { .s = "wl_shm" }, { .u = 1 }, { .o = NULL } };
		struct wl_proxy* shm = request(registry, REGISTRY_BIND, &wl_shm_interface, 1, 0, bind_shm);
		CHECK(shm != NULL && wl_proxy_add_dispatcher(shm, shm_dispatch, NULL, NULL) == 0, "wl_registry.bind of wl_shm");
		CHECK(wl_display_roundtrip(display) >= 0 && g.formats >= 2 && g.argb8888 && g.xrgb8888,
			"wl_shm announced %d formats, with ARGB8888 and XRGB8888", g.formats);
		struct wl_cursor_theme* theme = wl_cursor_theme_load(NULL, 24, (struct wl_shm*)shm);
		CHECK(theme != NULL, "wl_cursor_theme_load");
		if (theme != NULL) {
			struct wl_cursor* cursor = wl_cursor_theme_get_cursor(theme, "left_ptr");
			if (cursor == NULL)
				cursor = wl_cursor_theme_get_cursor(theme, "default");
			if (cursor != NULL) {
				CHECK(cursor->image_count >= 1 && cursor->images != NULL && cursor->images[0] != NULL,
					"the cursor has %u images", cursor->image_count);
				if (cursor->image_count >= 1 && cursor->images != NULL && cursor->images[0] != NULL) {
					struct wl_cursor_image* image = cursor->images[0];
					CHECK(image->width > 0 && image->width <= 256 && image->height > 0 && image->height <= 256 &&
						image->hotspot_x < image->width && image->hotspot_y < image->height,
						"the first image is %ux%u with the hotspot at %u,%u", image->width, image->height,
						image->hotspot_x, image->hotspot_y);
					CHECK(wl_cursor_image_get_buffer(image) != NULL, "wl_cursor_image_get_buffer");
				}
				CHECK(cursor->name != NULL && cursor->name[0] != 0, "the cursor's name arrived as a string (%s)",
					cursor->name ? cursor->name : "(null)");
			} else {
				printf("skip: the cursor theme has no left_ptr or default cursor\n");
			}
			wl_cursor_theme_destroy(theme);
		}
	} else {
		printf("skip: the compositor has no wl_shm\n");
	}
	wl_display_disconnect(display);
}

static void test_xkbcommon(void)
{
	struct xkb_context* context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	CHECK(context != NULL, "xkb_context_new");
	if (context == NULL)
		return;
	struct xkb_rule_names names = { .rules = "evdev", .model = "pc105", .layout = "us", .variant = "", .options = "" };
	struct xkb_keymap* keymap = xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
	CHECK(keymap != NULL, "xkb_keymap_new_from_names (us)");
	if (keymap == NULL) {
		xkb_context_unref(context);
		return;
	}
	// evdev's KEY_A is 30, xkb keycodes are 8 more
	const xkb_keycode_t key_a = 30 + 8;
	const xkb_keysym_t* syms = NULL;
	int n = xkb_keymap_key_get_syms_by_level(keymap, key_a, 0, 0, &syms);
	CHECK(n == 1 && syms != NULL && syms[0] == XKB_KEY_a, "xkb_keymap_key_get_syms_by_level, level 0: %d keysym, 0x%x", n,
		n > 0 && syms ? syms[0] : 0);
	syms = NULL;
	n = xkb_keymap_key_get_syms_by_level(keymap, key_a, 0, 1, &syms);
	CHECK(n == 1 && syms != NULL && syms[0] == XKB_KEY_A, "xkb_keymap_key_get_syms_by_level, level 1: 0x%x",
		n > 0 && syms ? syms[0] : 0);
	n = xkb_keymap_key_get_syms_by_level(keymap, 100000, 0, 0, &syms);
	CHECK(n == 0 && syms == NULL, "a key the keymap does not have has no keysyms (%d)", n);

	struct xkb_state* state = xkb_state_new(keymap);
	CHECK(state != NULL, "xkb_state_new");
	if (state != NULL) {
		syms = NULL;
		n = xkb_state_key_get_syms(state, key_a, &syms);
		CHECK(n == 1 && syms != NULL && syms[0] == XKB_KEY_a, "xkb_state_key_get_syms: 0x%x", n > 0 && syms ? syms[0] : 0);
		CHECK(xkb_state_key_get_one_sym(state, key_a) == XKB_KEY_a, "xkb_state_key_get_one_sym");
		xkb_mod_index_t shift = xkb_keymap_mod_get_index(keymap, XKB_MOD_NAME_SHIFT);
		xkb_state_update_mask(state, 1u << shift, 0, 0, 0, 0, 0);
		syms = NULL;
		n = xkb_state_key_get_syms(state, key_a, &syms);
		CHECK(n == 1 && syms != NULL && syms[0] == XKB_KEY_A, "xkb_state_key_get_syms with shift down: 0x%x",
			n > 0 && syms ? syms[0] : 0);
		char text[16];
		CHECK(xkb_state_key_get_utf8(state, key_a, text, sizeof(text)) == 1 && text[0] == 'A', "xkb_state_key_get_utf8 (%s)", text);
		// a keysym of the Latin-1 block and one above it
		CHECK(xkb_keysym_to_utf32(XKB_KEY_eacute) == 0xe9 && xkb_keysym_to_utf32(XKB_KEY_EuroSign) == 0x20ac,
			"xkb_keysym_to_utf32");
		char name[32];
		CHECK(xkb_keysym_get_name(XKB_KEY_Return, name, sizeof(name)) == 6 && strcmp(name, "Return") == 0,
			"xkb_keysym_get_name (%s)", name);
		xkb_state_unref(state);
	}
	xkb_keymap_unref(keymap);
	xkb_context_unref(context);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	test_xkbcommon();
	if (getenv("WAYLAND_DISPLAY") != NULL && getenv("WAYLAND_DISPLAY")[0] != 0)
		test_wayland();
	else
		printf("skip: WAYLAND_DISPLAY is not set\n");
	printf(g_failed ? "FAIL, %d failures\n" : "PASS, 0 failures\n", g_failed);
	return g_failed != 0;
}
