/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A 32-bit program (i386 or PowerPC) that checks that the bridge to the host's libpulse (src/startup/mldr/emu/
// emu_hostlib32.c) never writes into the main loop API a context was created with. The library only reads that
// struct (pulse/mainloop-api.h: the main loop implementation fills it in), and once the context is gone the memory is the
// program's again. Here a context is made with an API in a block of the program's own, and released; then one thread
// counts in the first word of the block with atomic additions, while another calls the library. Every addition has to
// be in the count at the end. No sound server is needed: the context is never connected.
//
//   clang -target i386-apple-macos10.13 -isysroot $SDK -I/usr/include -o i386_pulse_api_reuse \
//     tests/mldr/i386_pulse_api_reuse.c $DESTDIR/usr/libexec/darling/usr/lib/native/libpulse.dylib
//
// tests/ppc-hostlibs/build.sh builds it for ppc. It prints PASS at the end.

#include <libkern/OSAtomic.h>
#include <pthread.h>
#include <pulse/pulseaudio.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ADDITIONS 2000000
#define LIBRARY_CALLS 20000

// The API's functions: a context that is never connected calls none of them
static pa_io_event* io_new(pa_mainloop_api* a, int fd, pa_io_event_flags_t events, pa_io_event_cb_t cb, void* userdata)
{
	return NULL;
}
static void io_enable(pa_io_event* e, pa_io_event_flags_t events) {}
static void io_free(pa_io_event* e) {}
static void io_set_destroy(pa_io_event* e, pa_io_event_destroy_cb_t cb) {}
static pa_time_event* time_new(pa_mainloop_api* a, const struct timeval* tv, pa_time_event_cb_t cb, void* userdata)
{
	return NULL;
}
static void time_restart(pa_time_event* e, const struct timeval* tv) {}
static void time_free(pa_time_event* e) {}
static void time_set_destroy(pa_time_event* e, pa_time_event_destroy_cb_t cb) {}
static pa_defer_event* defer_new(pa_mainloop_api* a, pa_defer_event_cb_t cb, void* userdata)
{
	return NULL;
}
static void defer_enable(pa_defer_event* e, int b) {}
static void defer_free(pa_defer_event* e) {}
static void defer_set_destroy(pa_defer_event* e, pa_defer_event_destroy_cb_t cb) {}
static void quit(pa_mainloop_api* a, int retval) {}

static volatile int32_t* g_counter;
static volatile int g_counting;

static void* count(void* arg)
{
	g_counting = 1;
	for (int i = 0; i < ADDITIONS; i++)
		OSAtomicIncrement32Barrier(g_counter);
	return NULL;
}

int main(void)
{
	pa_mainloop_api* api = calloc(1, sizeof(*api));
	if (api == NULL)
		return 1;
	api->io_new = io_new;
	api->io_enable = io_enable;
	api->io_free = io_free;
	api->io_set_destroy = io_set_destroy;
	api->time_new = time_new;
	api->time_restart = time_restart;
	api->time_free = time_free;
	api->time_set_destroy = time_set_destroy;
	api->defer_new = defer_new;
	api->defer_enable = defer_enable;
	api->defer_free = defer_free;
	api->defer_set_destroy = defer_set_destroy;
	api->quit = quit;

	pa_context* context = pa_context_new(api, "api reuse");
	if (context == NULL) {
		printf("FAIL: pa_context_new\n");
		return 1;
	}
	pa_context_unref(context);

	// The block is the program's again: its first word (userdata) is a counter now
	memset(api, 0, sizeof(*api));
	g_counter = (volatile int32_t*)api;

	pthread_t thread;
	if (pthread_create(&thread, NULL, count, NULL) != 0)
		return 1;
	while (!g_counting)
		;
	int calls = 0;
	for (; calls < LIBRARY_CALLS; calls++) {
		pa_proplist* p = pa_proplist_new();
		pa_proplist_free(p);
	}
	pthread_join(thread, NULL);

	const int32_t counted = *g_counter;
	printf("%s: %d of %d additions counted while the library was called %d times\n",
		counted == ADDITIONS ? "ok" : "FAIL", (int)counted, ADDITIONS, calls);
	if (counted != ADDITIONS)
		return 1;
	printf("PASS\n");
	return 0;
}
