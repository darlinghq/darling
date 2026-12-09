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

/*
 * Stress for Mach port kqueue registrations: they are created and torn down
 * while messages keep arriving on the port, and ports vanish under them.
 *
 * Mode 1 (dispatch): workers create a port, a DISPATCH_SOURCE_TYPE_MACH_RECV
 *   source on it and resume it; senders post messages to the live ports; the
 *   source is then cancelled and the port destroyed after it, with
 *   messages still in flight.
 * Mode 2 (kevent): workers register a port with EVFILT_MACHPORT on a private
 *   kqueue, poll it while senders post messages, then close the kqueue or
 *   destroy the port (the registration must see the port vanish), in a loop.
 *
 * Mode 3 (port set): as mode 2, but the registration is on a port set with two
 *   members; messages go to the members, and the set, a member or the kqueue
 *   is destroyed first (the set's registration is backed by a kernel waiter
 *   that has to be stopped).
 *
 * Neither the process nor darlingserver may crash or stop answering: a
 * watchdog fails the run when nothing progresses for WATCHDOG_SECONDS. Every
 * message accepted by a handler is counted; nothing is asserted about the
 * count, since messages sent to a port that is being destroyed may be lost.
 *
 * usage: mach_kqchan_lifecycle_stress [seconds [workers [modes]]]; prints PASS.
 */
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/time.h>
#include <unistd.h>

#define WATCHDOG_SECONDS 20
#define MAX_WORKERS 16

typedef struct { mach_msg_header_t header; uint32_t seq; } msg_t;
typedef struct { mach_msg_header_t header; uint32_t seq; mach_msg_max_trailer_t trailer; } rcv_t;

static _Atomic uint64_t progress, received, cycles;
static _Atomic int finished, stop;

static double now(void) { struct timeval tv; gettimeofday(&tv, NULL); return tv.tv_sec + tv.tv_usec / 1e6; }
static void fail(const char* what, long code) { printf("FAIL: %s (%ld)\n", what, code); fflush(stdout); _exit(1); }

static void* watchdog(void* arg)
{
	uint64_t last = (uint64_t) -1; double t = now();
	(void) arg;
	while (!atomic_load(&finished)) {
		uint64_t cur = atomic_load(&progress);
		if (cur != last) { last = cur; t = now(); }
		else if (now() - t > WATCHDOG_SECONDS) { printf("FAIL: no progress for %d s\n", WATCHDOG_SECONDS); fflush(stdout); _exit(1); }
		usleep(100000);
	}
	return NULL;
}

static uint32_t rnd_state[MAX_WORKERS * 3 + 8];
static uint32_t rnd(int id) { uint32_t x = rnd_state[id] * 1664525u + 1013904223u; rnd_state[id] = x; return x >> 8; }

static mach_port_t make_port(void)
{
	mach_port_t port = MACH_PORT_NULL;
	mach_port_limits_t limits = { .mpl_qlimit = MACH_PORT_QLIMIT_LARGE };
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS) fail("allocate", 0);
	if (mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND) != KERN_SUCCESS) fail("insert_right", 0);
	mach_port_set_attributes(mach_task_self(), port, MACH_PORT_LIMITS_INFO, (mach_port_info_t) &limits, MACH_PORT_LIMITS_INFO_COUNT);
	return port;
}

static void send_some(mach_port_t port, int n)
{
	for (int i = 0; i < n; i++) {
		msg_t m; memset(&m, 0, sizeof(m));
		m.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
		m.header.msgh_size = sizeof(m); m.header.msgh_remote_port = port; m.header.msgh_id = 77; m.seq = i;
		mach_msg(&m.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(m), 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	}
}

/* ---- mode 1 ---- */
static void* worker_dispatch(void* arg)
{
	int id = (int)(intptr_t) arg;
	dispatch_queue_t q = dispatch_queue_create("stress", DISPATCH_QUEUE_CONCURRENT);
	while (!atomic_load(&stop)) {
		mach_port_t port = make_port();
		dispatch_semaphore_t cancelled = dispatch_semaphore_create(0);
		dispatch_source_t src = dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, port, 0, q);
		dispatch_source_set_event_handler(src, ^{
			rcv_t r;
			while (mach_msg(&r.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(r), port, 0, MACH_PORT_NULL) == MACH_MSG_SUCCESS)
				atomic_fetch_add(&received, 1);
		});
		dispatch_source_set_cancel_handler(src, ^{ dispatch_semaphore_signal(cancelled); });
		dispatch_resume(src);
		send_some(port, rnd(id) % 20);
		if (rnd(id) & 1) usleep(rnd(id) % 300);
		/* libdispatch requires the port to outlive its source: cancel first, destroy after the cancel handler */
		dispatch_source_cancel(src);
		if (rnd(id) & 1) send_some(port, rnd(id) % 5);
		if (dispatch_semaphore_wait(cancelled, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC))) fail("cancel handler never ran", id);
		dispatch_release(src);
		mach_port_destroy(mach_task_self(), port);
		atomic_fetch_add(&cycles, 1); atomic_fetch_add(&progress, 1);
	}
	return NULL;
}

/* ---- mode 2 ---- */
static void* worker_kevent(void* arg)
{
	int id = (int)(intptr_t) arg;
	while (!atomic_load(&stop)) {
		mach_port_t port = make_port();
		int kq = kqueue();
		if (kq < 0) fail("kqueue", 0);
		rcv_t buf;
		struct kevent64_s kev;
		EV_SET64(&kev, port, EVFILT_MACHPORT, EV_ADD | EV_ENABLE | EV_CLEAR, MACH_RCV_MSG, 0, 0, (uint64_t)(uintptr_t) &buf, sizeof(buf));
		if (kevent64(kq, &kev, 1, NULL, 0, 0, NULL) < 0) fail("kevent64 add", 0);
		send_some(port, rnd(id) % 20);
		for (int i = 0, n = rnd(id) % 4; i < n; i++) {
			struct kevent64_s out; struct timespec ts = { 0, (long)(rnd(id) % 500000) };
			int r = kevent64(kq, NULL, 0, &out, 1, 0, &ts);
			if (r > 0 && out.filter == EVFILT_MACHPORT) atomic_fetch_add(&received, 1);
		}
		int destroyed = 0;
		switch (rnd(id) % 3) {
		case 0: close(kq); send_some(port, 5); break;
		case 1: mach_port_destroy(mach_task_self(), port); destroyed = 1; { struct kevent64_s out; struct timespec ts = { 0, 1000000 }; kevent64(kq, NULL, 0, &out, 1, 0, &ts); } close(kq); break;
		default: EV_SET64(&kev, port, EVFILT_MACHPORT, EV_DELETE, 0, 0, 0, 0, 0); kevent64(kq, &kev, 1, NULL, 0, 0, NULL); close(kq); break;
		}
		if (!destroyed) mach_port_destroy(mach_task_self(), port);
		atomic_fetch_add(&cycles, 1); atomic_fetch_add(&progress, 1);
	}
	return NULL;
}

/* ---- mode 3 ---- */
static void* worker_set(void* arg)
{
	int id = (int)(intptr_t) arg;
	while (!atomic_load(&stop)) {
		mach_port_t set = MACH_PORT_NULL, a = make_port(), b = make_port();
		if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &set) != KERN_SUCCESS) fail("allocate set", 0);
		mach_port_move_member(mach_task_self(), a, set);
		mach_port_move_member(mach_task_self(), b, set);
		int kq = kqueue();
		if (kq < 0) fail("kqueue", 0);
		rcv_t buf;
		struct kevent64_s kev;
		EV_SET64(&kev, set, EVFILT_MACHPORT, EV_ADD | EV_ENABLE | EV_CLEAR, MACH_RCV_MSG, 0, 0, (uint64_t)(uintptr_t) &buf, sizeof(buf));
		if (kevent64(kq, &kev, 1, NULL, 0, 0, NULL) < 0) fail("kevent64 add set", 0);
		send_some(a, rnd(id) % 10);
		send_some(b, rnd(id) % 10);
		for (int i = 0, n = rnd(id) % 4; i < n; i++) {
			struct kevent64_s out; struct timespec ts = { 0, (long)(rnd(id) % 500000) };
			int r = kevent64(kq, NULL, 0, &out, 1, 0, &ts);
			if (r > 0 && out.filter == EVFILT_MACHPORT) atomic_fetch_add(&received, 1);
		}
		int destroyed_set = 0;
		switch (rnd(id) % 4) {
		case 0: close(kq); send_some(a, 5); break;
		case 1: mach_port_destroy(mach_task_self(), set); destroyed_set = 1; send_some(b, 3); close(kq); break;
		case 2: mach_port_destroy(mach_task_self(), a); a = MACH_PORT_NULL; send_some(b, 3); close(kq); break;
		default: EV_SET64(&kev, set, EVFILT_MACHPORT, EV_DELETE, 0, 0, 0, 0, 0); kevent64(kq, &kev, 1, NULL, 0, 0, NULL); send_some(a, 3); close(kq); break;
		}
		if (!destroyed_set) mach_port_destroy(mach_task_self(), set);
		if (a != MACH_PORT_NULL) mach_port_destroy(mach_task_self(), a);
		mach_port_destroy(mach_task_self(), b);
		atomic_fetch_add(&cycles, 1); atomic_fetch_add(&progress, 1);
	}
	return NULL;
}

int main(int argc, char** argv)
{
	int seconds = argc > 1 ? atoi(argv[1]) : 10;
	int workers = argc > 2 ? atoi(argv[2]) : 6;
	int modes = argc > 3 ? atoi(argv[3]) : 7; /* bit 0: dispatch, bit 1: kevent, bit 2: port set */
	pthread_t wd, th[MAX_WORKERS * 3];
	if (workers > MAX_WORKERS) workers = MAX_WORKERS;
	for (int i = 0; i < MAX_WORKERS * 3 + 8; i++) rnd_state[i] = 12345 + i * 7919;
	pthread_create(&wd, NULL, watchdog, NULL);
	for (int i = 0; i < workers; i++) {
		th[i] = th[workers + i] = th[2 * workers + i] = 0;
		if (modes & 1) pthread_create(&th[i], NULL, worker_dispatch, (void*)(intptr_t) i);
		if (modes & 2) pthread_create(&th[workers + i], NULL, worker_kevent, (void*)(intptr_t)(workers + i));
		if (modes & 4) pthread_create(&th[2 * workers + i], NULL, worker_set, (void*)(intptr_t)(2 * workers + i));
	}
	sleep(seconds);
	atomic_store(&stop, 1);
	for (int i = 0; i < workers * 3; i++) if (th[i]) pthread_join(th[i], NULL);
	atomic_store(&finished, 1);
	pthread_join(wd, NULL);
	printf("PASS: %llu cycles, %llu messages handled\n", (unsigned long long) atomic_load(&cycles), (unsigned long long) atomic_load(&received));
	return 0;
}
