// CFLAGS: -lpthread
// Copyright (C) 2026 Lubos Dolezel
//
// A thread cancelled while it waits in pthread_cond_wait() runs its cleanup handlers holding the mutex of the wait
// (POSIX pthread_cond_wait: "a cancellation ... the mutex shall be locked by the thread before the cleanup handlers
// are called"). Checked with pthread_mutex_trylock() in the handler, in a plain cancellation and while another
// thread waits on the same condition variable and broadcasts (the window in which the wait's state is cleared while
// a new waiter comes in). Prints PASS, or FAIL lines and exit status 1.
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static int g_failures;
static atomic_int g_waiting;
static atomic_int g_held;
static atomic_int g_stop;
static atomic_int g_cleanups;

static void cleanup(void *arg)
{
	// the mutex is ours: trylock fails with EBUSY and unlocking it is legal
	int rc = pthread_mutex_trylock(&g_mutex);
	if (rc != EBUSY) {
		if (rc == 0)
			pthread_mutex_unlock(&g_mutex);
		atomic_fetch_add(&g_held, 1);
	}
	atomic_fetch_add(&g_cleanups, 1);
	pthread_mutex_unlock(&g_mutex);
}

static void *waiter(void *arg)
{
	pthread_mutex_lock(&g_mutex);
	pthread_cleanup_push(cleanup, NULL);
	atomic_fetch_add(&g_waiting, 1);
	for (;;)
		pthread_cond_wait(&g_cond, &g_mutex);
	pthread_cleanup_pop(0);
	return NULL;
}

// a second waiter that comes and goes under the same condition variable, with the same mutex
static void *churner(void *arg)
{
	while (!atomic_load(&g_stop)) {
		pthread_mutex_lock(&g_mutex);
		struct timespec until;
		clock_gettime(CLOCK_REALTIME, &until);
		until.tv_nsec += 100000;
		if (until.tv_nsec >= 1000000000) {
			until.tv_sec++;
			until.tv_nsec -= 1000000000;
		}
		pthread_cond_timedwait(&g_cond, &g_mutex, &until);
		pthread_mutex_unlock(&g_mutex);
	}
	return NULL;
}

static void *broadcaster(void *arg)
{
	while (!atomic_load(&g_stop)) {
		pthread_cond_broadcast(&g_cond);
		usleep(50);
	}
	return NULL;
}

static void run_round(int stress)
{
	pthread_t w, c, b;
	int cleanups = atomic_load(&g_cleanups);

	atomic_store(&g_waiting, 0);
	atomic_store(&g_stop, 0);
	if (stress) {
		pthread_create(&c, NULL, churner, NULL);
		pthread_create(&b, NULL, broadcaster, NULL);
	}
	pthread_create(&w, NULL, waiter, NULL);
	while (atomic_load(&g_waiting) == 0)
		usleep(100);
	pthread_mutex_lock(&g_mutex); // the waiter has released it inside the wait
	pthread_mutex_unlock(&g_mutex);
	pthread_cancel(w);
	pthread_join(w, NULL);
	atomic_store(&g_stop, 1);
	if (stress) {
		pthread_join(c, NULL);
		pthread_join(b, NULL);
	}
	if (atomic_load(&g_cleanups) != cleanups + 1) {
		printf("FAIL: the cleanup handler did not run exactly once\n");
		g_failures++;
	}
}

int main(void)
{
	alarm(120);
	for (int i = 0; i < 20; i++)
		run_round(0);
	for (int i = 0; i < 400; i++)
		run_round(1);
	if (atomic_load(&g_held) != 0) {
		printf("FAIL: the cleanup handler ran without the mutex %d times\n", atomic_load(&g_held));
		g_failures++;
	}
	if (g_failures == 0) {
		printf("PASS\n");
		return 0;
	}
	return 1;
}
