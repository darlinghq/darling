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

// The clock of the vertical retrace tasks of a classic PowerPC program. A task of the retrace queue runs between two instructions of the
// program, whatever the program is doing, as an interrupt handler does; a program that waits for its task in a loop of its own code
// (no call of the Toolbox in it) therefore needs the task to run without its help.
//
// DARLING_EMU_PPC_TICK_SYSCALL (emu_bridge.h) gives the guest's thread a host thread that, once every period, adds one to a counter in
// guest memory and asks the thread for the backend's interrupt callback (emu_ppc_backend.h: it comes at a block boundary of the cores
// that translate, between two instructions on the interpreter, and costs nothing on the way when no one asked). The callback then calls
// the guest function that the guest registered (emu_ppc_tick_take), on the guest's own stack, as a Mixed Mode callback is called. What
// the function may run at is the guest's business: it knows which of its code is the program's, and which is the system's.
//
// The counter is the clock itself, not the calls: a guest that cannot be interrupted at the moment (it is inside a call that the host
// serves, or the program runs no PowerPC code) reads the counter later and finds how many ticks it has missed.

#include "emu_ppc.h"

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#define PERIOD_MIN_NS 1000000U
#define PERIOD_MAX_NS 1000000000U

static uint64_t (*g_thread_id)(void);
static void (*g_interrupt_thread)(uint64_t);

struct tick_clock {
	uint64_t target;
	uint32_t counter;
	uint32_t period_ns;
	atomic_bool stop;
	pthread_t thread;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
// the running clock (under g_lock), or NULL
static struct tick_clock* g_clock;
// what emu_ppc_tick_take reads, without the lock, at every interrupt callback
static atomic_uint_fast64_t g_target;
static atomic_uint g_fn;
static atomic_bool g_pending;

void emu_ppc_tick_set_backend(uint64_t (*thread_id)(void), void (*interrupt_thread)(uint64_t))
{
	g_thread_id = thread_id;
	g_interrupt_thread = interrupt_thread;
}

static void add_ns(struct timespec* t, uint32_t ns)
{
	t->tv_nsec += ns;
	while (t->tv_nsec >= 1000000000L) {
		t->tv_nsec -= 1000000000L;
		t->tv_sec++;
	}
}

static void* tick_main(void* arg)
{
	struct tick_clock* clock = arg;
	struct timespec next;
	uint32_t count = 0;

	clock_gettime(CLOCK_MONOTONIC, &next);
	for (;;) {
		add_ns(&next, clock->period_ns);
		while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR) {}
		if (atomic_load(&clock->stop))
			return NULL;
		// the guest reads the counter with a plain load; its words are big-endian
		__atomic_store_n((uint32_t*)(uintptr_t)clock->counter, __builtin_bswap32(++count), __ATOMIC_RELEASE);
		atomic_store(&g_pending, true);
		g_interrupt_thread(clock->target);
	}
}

void emu_ppc_tick_stop(void)
{
	pthread_mutex_lock(&g_lock);
	struct tick_clock* clock = g_clock;
	g_clock = NULL;
	pthread_mutex_unlock(&g_lock);
	if (clock == NULL)
		return;
	atomic_store(&clock->stop, true);
	pthread_join(clock->thread, NULL);
	atomic_store(&g_fn, 0);
	atomic_store(&g_pending, false);
	free(clock);
}

bool emu_ppc_tick_start(uint32_t fn, uint32_t counter, uint32_t period_ns)
{
	if (g_thread_id == NULL || g_interrupt_thread == NULL || fn == 0 || counter == 0 || (counter & 3) != 0 ||
		period_ns < PERIOD_MIN_NS || period_ns > PERIOD_MAX_NS)
		return false;
	const uint64_t target = g_thread_id();
	if (target == 0)
		return false;
	emu_ppc_tick_stop();

	struct tick_clock* clock = calloc(1, sizeof(*clock));
	if (clock == NULL)
		return false;
	clock->target = target;
	clock->counter = counter;
	clock->period_ns = period_ns;
	atomic_store(&g_target, target);
	atomic_store(&g_fn, fn);
	atomic_store(&g_pending, false);
	if (pthread_create(&clock->thread, NULL, tick_main, clock) != 0) {
		atomic_store(&g_fn, 0);
		free(clock);
		return false;
	}
	pthread_mutex_lock(&g_lock);
	g_clock = clock;
	pthread_mutex_unlock(&g_lock);
	return true;
}

uint32_t emu_ppc_tick_take(void)
{
	if (!atomic_load_explicit(&g_pending, memory_order_relaxed) || g_thread_id == NULL ||
		g_thread_id() != atomic_load(&g_target))
		return 0;
	if (!atomic_exchange(&g_pending, false))
		return 0;
	return atomic_load(&g_fn);
}
