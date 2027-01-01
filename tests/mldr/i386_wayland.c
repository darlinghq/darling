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

// An i386 program that uses the host's libwayland-client through Darling's wrapper (libwayland-client.dylib,
// src/native) the way the CoreGraphics and AppKit Wayland backends do: protocol tables of its own, requests through
// wl_proxy_marshal_array_flags and events through wl_proxy_add_dispatcher. In process, these go through the thunks of
// src/startup/mldr/emu/emu_hostlib32_wayland.c. It lists the globals
// (string arguments), waits for a wl_callback (uint), binds wl_compositor, wl_shm (its format events) and xdg_wm_base
// (answering pings), makes an xdg_toplevel with a title, reads its configure event (an array argument), attaches a
// wl_shm buffer (an fd argument) and destroys everything with WL_MARSHAL_FLAG_DESTROY. Built against the host's
// headers, with the protocol tables wayland-scanner makes:
//
//   wayland-scanner private-code /usr/share/wayland/wayland.xml wl-core.c
//   wayland-scanner private-code /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml xdg-shell.c
//   mkdir inc; ln -s /usr/include/wayland-client-core.h /usr/include/wayland-util.h /usr/include/wayland-version.h inc/
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -o i386_wayland tests/mldr/i386_wayland.c \
//     wl-core.c xdg-shell.c $N/libwayland-client.dylib
//
// Run it in Darling with WAYLAND_DISPLAY naming the socket of a compositor of your own (a headless one), by its full
// host path.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <wayland-client-core.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) failures++; } while (0)

extern const struct wl_interface wl_registry_interface, wl_callback_interface, wl_compositor_interface,
	wl_surface_interface, wl_shm_interface, wl_shm_pool_interface, wl_buffer_interface, xdg_wm_base_interface,
	xdg_surface_interface, xdg_toplevel_interface;

enum kind { REGISTRY, CALLBACK, SHM, WM_BASE, XDG_SURFACE, TOPLEVEL, BUFFER };

static struct wl_display* display;
static uint32_t compositor_name, shm_name, wm_base_name;
static int globals, callback_done, formats, toplevel_configured, surface_configured, array_ok, string_ok;
static uint32_t configure_serial;
static struct wl_proxy* wm_base;

static struct wl_proxy* marshal(struct wl_proxy* proxy, uint32_t opcode, const struct wl_interface* iface,
	uint32_t flags, union wl_argument* args)
{
	return wl_proxy_marshal_array_flags(proxy, opcode, iface, wl_proxy_get_version(proxy), flags, args);
}

static int dispatch(const void* data, void* target, uint32_t opcode, const struct wl_message* msg,
	union wl_argument* args)
{
	switch ((enum kind)(uintptr_t)data) {
	case REGISTRY:
		if (opcode == 0) {
			globals++;
			string_ok += msg != NULL && strcmp(msg->name, "global") == 0;
			if (strcmp(args[1].s, "wl_compositor") == 0)
				compositor_name = args[0].u;
			else if (strcmp(args[1].s, "wl_shm") == 0)
				shm_name = args[0].u;
			else if (strcmp(args[1].s, "xdg_wm_base") == 0)
				wm_base_name = args[0].u;
		}
		break;
	case CALLBACK:
		callback_done = opcode == 0 && args[0].u != 0xffffffffu ? 1 : -1;
		break;
	case SHM:
		formats += opcode == 0;
		break;
	case WM_BASE:
		if (opcode == 0) {
			union wl_argument pong[1] = { { .u = args[0].u } };
			marshal(wm_base, 3, NULL, 0, pong);
		}
		break;
	case XDG_SURFACE:
		if (opcode == 0) {
			configure_serial = args[0].u;
			surface_configured++;
		}
		break;
	case TOPLEVEL:
		if (opcode == 0) {
			// width, height, and the states: an array of uint32
			const struct wl_array* states = args[2].a;
			array_ok = states != NULL && states->size % 4 == 0 && (states->size == 0 || states->data != NULL);
			toplevel_configured++;
		}
		break;
	case BUFFER:
		break;
	}
	(void)target;
	return 0;
}

// The listener of a proxy with a dispatcher is the data the dispatcher was registered with
static void check_listener(const void* data)
{
	union wl_argument none[1] = { { .n = 0 } };
	struct wl_proxy* callback = marshal((struct wl_proxy*)display, 0, &wl_callback_interface, 0, none);
	const int r = wl_proxy_add_dispatcher(callback, dispatch, data, NULL);
	const void* listener = wl_proxy_get_listener(callback);
	CHECK(r == 0 && listener == data, "wl_proxy_get_listener: %p for a dispatcher with data %p", listener, data);
	wl_proxy_destroy(callback);
}

static struct wl_proxy* bind(struct wl_proxy* registry, uint32_t name, const struct wl_interface* iface,
	uint32_t version)
{
	union wl_argument args[4] = { { .u = name }, { .s = iface->name }, { .u = version }, { .n = 0 } };
	return wl_proxy_marshal_array_flags(registry, 0, iface, version, 0, args);
}

static void listen(struct wl_proxy* proxy, enum kind kind)
{
	CHECK(wl_proxy_add_dispatcher(proxy, dispatch, (const void*)(uintptr_t)kind, NULL) == 0, "a dispatcher on %s",
		wl_proxy_get_class(proxy));
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	display = wl_display_connect(NULL);
	CHECK(display != NULL, "wl_display_connect");
	if (display == NULL)
		return 1;
	struct wl_proxy* d = (struct wl_proxy*)display;

	union wl_argument none[1] = { { .n = 0 } };
	struct wl_proxy* registry = marshal(d, 1, &wl_registry_interface, 0, none);
	CHECK(registry != NULL && strcmp(wl_proxy_get_class(registry), "wl_registry") == 0, "wl_display.get_registry");
	listen(registry, REGISTRY);
	struct wl_proxy* callback = marshal(d, 0, &wl_callback_interface, 0, none);
	listen(callback, CALLBACK);
	CHECK(wl_display_roundtrip(display) >= 0, "wl_display_roundtrip");
	CHECK(globals > 0 && string_ok == globals, "%d globals, with their interface names and the guest's message",
		globals);
	CHECK(callback_done == 1, "wl_callback.done");
	wl_proxy_destroy(callback);
	check_listener(&display);
	check_listener(none); // on the stack, a high address
	check_listener(NULL);
	check_listener((const void*)0x77);
	CHECK(compositor_name && shm_name && wm_base_name, "wl_compositor, wl_shm and xdg_wm_base are offered");
	if (!compositor_name || !shm_name || !wm_base_name)
		return 1;

	struct wl_proxy* compositor = bind(registry, compositor_name, &wl_compositor_interface, 4);
	struct wl_proxy* shm = bind(registry, shm_name, &wl_shm_interface, 1);
	listen(shm, SHM);
	wm_base = bind(registry, wm_base_name, &xdg_wm_base_interface, 1);
	listen(wm_base, WM_BASE);
	CHECK(compositor && shm && wm_base && wl_proxy_get_version(compositor) == 4, "wl_registry.bind");

	struct wl_proxy* surface = marshal(compositor, 0, &wl_surface_interface, 0, none);
	union wl_argument xs[2] = { { .n = 0 }, { .o = (struct wl_object*)surface } };
	struct wl_proxy* xdg_surface = marshal(wm_base, 2, &xdg_surface_interface, 0, xs);
	listen(xdg_surface, XDG_SURFACE);
	struct wl_proxy* toplevel = marshal(xdg_surface, 1, &xdg_toplevel_interface, 0, none);
	listen(toplevel, TOPLEVEL);
	union wl_argument title[1] = { { .s = "i386 Wayland" } };
	marshal(toplevel, 2, NULL, 0, title);
	marshal(surface, 6, NULL, 0, NULL); // commit
	for (int i = 0; i < 20 && !surface_configured; i++)
		wl_display_roundtrip(display);
	CHECK(formats >= 2, "wl_shm.format: %d formats", formats);
	CHECK(toplevel_configured > 0 && array_ok, "xdg_toplevel.configure, with its states array");
	CHECK(surface_configured > 0, "xdg_surface.configure: serial %u", configure_serial);
	union wl_argument ack[1] = { { .u = configure_serial } };
	marshal(xdg_surface, 4, NULL, 0, ack);

	// a 64x64 XRGB8888 buffer in a file the compositor maps
	const int w = 64, h = 64, stride = w * 4, size = stride * h;
	char path[] = "/tmp/i386-wayland-XXXXXX";
	const int fd = mkstemp(path);
	unlink(path);
	CHECK(fd >= 0 && ftruncate(fd, size) == 0, "a file for the buffer");
	uint32_t* pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	for (int i = 0; pixels != MAP_FAILED && i < w * h; i++)
		pixels[i] = 0xff3366cc;
	union wl_argument pool_args[3] = { { .n = 0 }, { .h = fd }, { .i = size } };
	struct wl_proxy* pool = marshal(shm, 0, &wl_shm_pool_interface, 0, pool_args);
	union wl_argument buffer_args[6] = { { .n = 0 }, { .i = 0 }, { .i = w }, { .i = h }, { .i = stride },
		{ .u = 1 /* XRGB8888 */ } };
	struct wl_proxy* buffer = marshal(pool, 0, &wl_buffer_interface, 0, buffer_args);
	listen(buffer, BUFFER);
	union wl_argument attach[3] = { { .o = (struct wl_object*)buffer }, { .i = 0 }, { .i = 0 } };
	marshal(surface, 1, NULL, 0, attach);
	union wl_argument damage[4] = { { .i = 0 }, { .i = 0 }, { .i = w }, { .i = h } };
	marshal(surface, 2, NULL, 0, damage);
	marshal(surface, 6, NULL, 0, NULL);
	CHECK(wl_display_roundtrip(display) >= 0 && wl_display_get_error(display) == 0, "a buffer attached: no protocol "
		"error");
	// a NULL object for a nullable argument
	union wl_argument detach[3] = { { .o = NULL }, { .i = 0 }, { .i = 0 } };
	marshal(surface, 1, NULL, 0, detach);
	marshal(surface, 6, NULL, 0, NULL);

	marshal(pool, 1, NULL, WL_MARSHAL_FLAG_DESTROY, NULL);
	marshal(buffer, 0, NULL, WL_MARSHAL_FLAG_DESTROY, NULL);
	marshal(toplevel, 0, NULL, WL_MARSHAL_FLAG_DESTROY, NULL);
	marshal(xdg_surface, 0, NULL, WL_MARSHAL_FLAG_DESTROY, NULL);
	marshal(surface, 0, NULL, WL_MARSHAL_FLAG_DESTROY, NULL);
	CHECK(wl_display_roundtrip(display) >= 0 && wl_display_get_error(display) == 0, "objects destroyed: no protocol "
		"error");
	close(fd);
	wl_display_disconnect(display);
	printf("%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
	return failures != 0;
}
