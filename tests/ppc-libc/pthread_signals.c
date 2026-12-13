/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Threads that race to lock a statically initialized mutex for the first time, then hand a token back and forth with a
 * condition variable. Each round uses a fresh mutex and condition variable (assigned their static initializers), so
 * that every round goes through the first-lock initialization of pthread_mutex_lock. Each thread also checks that the
 * owner an os_unfair_lock records is its own thread port, and that the destructor of its thread-specific data runs once
 * when it exits. With an argument, a 2 kHz interval timer interrupts all of it with SIGALRM, so that signals arrive while
 * other signal handlers return. Prints PASS at the end.
 */
#include <mach/mach.h>
#include <os/lock.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/time.h>

#define THREADS 4
#define ROUNDS 300
#define PASSES 50

struct round {
	pthread_mutex_t mutex;
	pthread_cond_t cond;
	int turn;
	int inside;
	int failures;
};

struct worker {
	struct round* round;
	int index;
	volatile int* start;
};

static int g_failures;
static pthread_key_t g_key;
static int g_destructor_calls;

// the value of each thread's key: the destructor must see it once
struct tsd_value {
	int destroyed;
};

static void destroy_value(void* p)
{
	struct tsd_value* v = p;
	if (__sync_fetch_and_add(&v->destroyed, 1) != 0) {
		fprintf(stderr, "FAIL: a thread-specific value was destroyed twice\n");
		__sync_fetch_and_add(&g_failures, 1);
	}
	__sync_fetch_and_add(&g_destructor_calls, 1);
}

static void fail(const char* what, long a, long b)
{
	fprintf(stderr, "FAIL: %s (%ld, %ld)\n", what, a, b);
	__sync_fetch_and_add(&g_failures, 1);
}

static void check_owner(void)
{
	os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
	mach_port_t self = mach_thread_self();
	os_unfair_lock_lock(&lock);
	// the lock word of a held os_unfair_lock is the owner's thread port (with the no-waiters bit, bit 0, cleared or set)
	uint32_t word = *(volatile uint32_t*)&lock;
	os_unfair_lock_unlock(&lock);
	if ((word | 1) != (self | 1))
		fail("an os_unfair_lock is owned by another thread port", word, self);
	if (pthread_mach_thread_np(pthread_self()) != self)
		fail("pthread_mach_thread_np is not mach_thread_self", pthread_mach_thread_np(pthread_self()), self);
	mach_port_deallocate(mach_task_self(), self);
}

static void* work(void* p)
{
	struct worker* w = p;
	struct round* r = w->round;
	check_owner();
	struct tsd_value* v = calloc(1, sizeof(*v));
	if (pthread_setspecific(g_key, v) != 0 || pthread_getspecific(g_key) != v)
		fail("pthread_setspecific", w->index, 0);
	// all threads lock the fresh mutex for the first time at about the same moment
	__sync_fetch_and_add(w->start, 1);
	while (*w->start < THREADS)
		sched_yield();
	for (int i = 0; i < PASSES; i++) {
		if (pthread_mutex_lock(&r->mutex) != 0) {
			fail("pthread_mutex_lock", w->index, i);
			return NULL;
		}
		if (r->inside++ != 0)
			fail("two threads hold the mutex", w->index, i);
		while (r->turn % THREADS != w->index) {
			r->inside--;
			pthread_cond_wait(&r->cond, &r->mutex);
			if (r->inside++ != 0)
				fail("two threads hold the mutex after a wait", w->index, i);
		}
		r->turn++;
		r->inside--;
		pthread_cond_broadcast(&r->cond);
		pthread_mutex_unlock(&r->mutex);
	}
	return NULL;
}

static volatile int g_ticks;
static void tick(int sig)
{
	(void)sig;
	g_ticks++;
}

int main(int argc, char** argv)
{
	if (argc > 1) {
		signal(SIGALRM, tick);
		struct itimerval it = { { 0, 500 }, { 0, 500 } };
		setitimer(ITIMER_REAL, &it, NULL);
	}
	check_owner();
	pthread_key_create(&g_key, destroy_value);
	int created = 0;
	for (int n = 0; n < ROUNDS && g_failures == 0; n++) {
		struct round* r = malloc(sizeof(*r));
		const pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
		const pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
		memcpy(&r->mutex, &mutex, sizeof(mutex));
		memcpy(&r->cond, &cond, sizeof(cond));
		r->turn = 0;
		r->inside = 0;
		volatile int start = 0;
		pthread_t threads[THREADS];
		struct worker workers[THREADS];
		for (int i = 0; i < THREADS; i++) {
			workers[i] = (struct worker){ r, i, &start };
			if (pthread_create(&threads[i], NULL, work, &workers[i]) != 0) {
				fail("pthread_create", n, i);
				return 1;
			}
			created++;
		}
		for (int i = 0; i < THREADS; i++)
			pthread_join(threads[i], NULL);
		if (r->turn != THREADS * PASSES)
			fail("lost turns", r->turn, THREADS * PASSES);
		free(r);
	}
	if (g_destructor_calls != created)
		fail("thread-specific data destructor calls", g_destructor_calls, created);
	if (g_failures != 0) {
		printf("FAIL: %d failures\n", g_failures);
		return 1;
	}
	printf("PASS (%d ticks)\n", g_ticks);
	return 0;
}
