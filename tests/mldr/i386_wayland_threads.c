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

// An i386 program with two threads that take the events of one Wayland connection, as libwayland allows. One makes
// wl_callback objects and dispatches now and then, the other makes round trips. Whichever gets an event destroys the oldest
// object, under a lock, so each is destroyed once, often while the other thread is about to dispatch an event of it. The
// dispatcher has to be called with its own data each time (src/startup/mldr/emu/emu_hostlib32_wayland.c). Built for x86_64,
// it calls libwayland directly, as a control.
//
//   wayland-scanner private-code /usr/share/wayland/wayland.xml wl-core.c
//   mkdir inc; ln -s /usr/include/wayland-client-core.h /usr/include/wayland-util.h /usr/include/wayland-version.h inc/
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Iinc -o i386_wayland_threads \
//     tests/mldr/i386_wayland_threads.c wl-core.c $N/libwayland-client.dylib
//
// Run it in Darling with WAYLAND_DISPLAY naming the socket of a compositor of your own (a headless one), by its full
// host path. The argument is the number of seconds (5).

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client-core.h>

extern const struct wl_interface wl_callback_interface;

#define DATA ((const void*)0x77)
#define ROOM 256 // objects at a time

static struct wl_display* display;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct wl_proxy* objects[ROOM];
static unsigned made, destroyed;
static int events, wrong, round_trips;
static volatile int stop, ended;

static struct wl_proxy* sync_object(void)
{
	union wl_argument none[1] = { { .n = 0 } };
	return wl_proxy_marshal_array_flags((struct wl_proxy*)display, 0, &wl_callback_interface, 1, 0, none);
}

static int dispatch(const void* data, void* target, uint32_t opcode, const struct wl_message* msg,
	union wl_argument* args)
{
	pthread_mutex_lock(&lock);
	events++;
	wrong += data != DATA || opcode != 0 || msg == NULL;
	if (destroyed != made)
		wl_proxy_destroy(objects[destroyed++ % ROOM]);
	pthread_mutex_unlock(&lock);
	return 0;
}

static void* other_thread(void* arg)
{
	for (; !stop; round_trips++)
		wl_display_roundtrip(display);
	ended = 1;
	return NULL;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	display = wl_display_connect(NULL);
	if (display == NULL) {
		printf("FAIL: wl_display_connect\n");
		return 1;
	}
	pthread_t thread;
	pthread_create(&thread, NULL, other_thread, NULL);
	const time_t end = time(NULL) + (argc > 1 ? atoi(argv[1]) : 5);
	for (unsigned i = 0; time(NULL) < end; i++) {
		pthread_mutex_lock(&lock);
		const int room = made - destroyed < ROOM;
		if (room) {
			struct wl_proxy* object = sync_object();
			wl_proxy_add_dispatcher(object, dispatch, DATA, NULL);
			objects[made++ % ROOM] = object;
		}
		pthread_mutex_unlock(&lock);
		if (!room || i % 5 == 0)
			wl_display_dispatch_pending(display);
	}
	stop = 1;
	while (!ended) { // the answer to its round trip may have been dispatched here: another one wakes it
		wl_proxy_destroy(sync_object());
		wl_display_flush(display);
		usleep(1000);
	}
	printf("%u objects, %d events, %d round trips of the other thread\n", made, events, round_trips);
	const int ok = made > ROOM && round_trips > 0 && wrong == 0 && wl_display_get_error(display) == 0;
	printf("%s (%d wrong events)\n", ok ? "PASS" : "FAIL", wrong);
	return !ok;
}
