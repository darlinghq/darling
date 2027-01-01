// SPDX-License-Identifier: GPL-3.0-only
/* The guest thread table alone (macos/guest_thr.c, included here so that C3 sees its unlock): guest_thr_unit C1|C2|C3.
 * guest_thr_probes.py holds the planted defects. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "guest_thr.h"

/* what the table's unlock finds the calling thread's slot to be */
static int g_current_at_unlock;
static int c3_unlock(pthread_mutex_t *m)
{
	g_current_at_unlock = guest_thr_current() != NULL;
	return pthread_mutex_unlock(m);
}
#define pthread_mutex_unlock c3_unlock
#include "guest_thr.c"
#undef pthread_mutex_unlock

static const char *g_row;
static unsigned g_checks;
#define CHECK(c, what) do { g_checks++; if (!(c)) { printf("%s: %s\n", g_row, what); fflush(stdout); _exit(1); } } while (0)

static struct guest_thr *claim(void)
{
	guest_thr_lock();
	struct guest_thr *t = guest_thr_claim();
	guest_thr_unlock();
	return t;
}

static void c1(void)
{
	struct guest_thr *t[GUEST_THR_MAX];
	for (unsigned i = 0; i < GUEST_THR_MAX; i++) {
		t[i] = claim();
		CHECK(t[i], "a free slot was not claimed");
		CHECK(t[i] == guest_thr_slot(i), "claim did not take the first free slot");
		CHECK(t[i]->id == i + 1, "ids do not count from 1");
		CHECK(atomic_load(&t[i]->stop.state) == GUEST_STOP_NEW && !atomic_load(&t[i]->stop.pending), "a claimed slot is not NEW");
	}
	CHECK(!claim(), "a claim beyond the last slot succeeded");
	guest_thr_lock();
	t[5]->engine = t;
	atomic_store(&t[5]->stop.state, GUEST_STOP_HOST);
	atomic_store(&t[5]->stop.pending, 1);
	guest_thr_release(t[5]);
	guest_thr_unlock();
	struct guest_thr *again = claim();
	CHECK(again == t[5], "a released slot was not claimed again");
	CHECK(again->id == GUEST_THR_MAX + 1, "an id was used again");
	CHECK(atomic_load(&again->stop.state) == GUEST_STOP_NEW, "a reused slot is not NEW");
	CHECK(!atomic_load(&again->stop.pending), "a reused slot keeps pending");
	CHECK(!again->engine, "a reused slot keeps its engine");
}

static void *other(void *arg)
{
	(void)arg;
	return guest_thr_current();
}

static void c2(void)
{
	pthread_t p;
	void *seen;
	CHECK(!guest_thr_current(), "a thread with no slot has a current one");
	struct guest_thr *t = claim();
	guest_thr_set_current(t);
	CHECK(guest_thr_current() == t, "current was not kept");
	CHECK(!pthread_create(&p, 0, other, 0) && !pthread_join(p, &seen) && !seen, "another thread sees this one's slot");
	for (unsigned i = 1; i < GUEST_THR_MAX; i++) CHECK(claim(), "a free slot was not claimed");
	guest_thr_exit(t);
	CHECK(!guest_thr_current(), "current is left set after exit");
	CHECK(claim() == t, "exit freed no slot");
}

/* once the lock is free another thread may claim the slot, so current is cleared before that */
static void c3(void)
{
	struct guest_thr *t = claim();
	guest_thr_set_current(t);
	g_current_at_unlock = -1;
	guest_thr_exit(t);
	CHECK(g_current_at_unlock == 0, "the slot is given up with current still set");
}

int main(int argc, char **argv)
{
	alarm(60); /* the signal ends the process: an error, never a row's result */
	if (argc != 2 || guest_thr_init()) return 2;
	g_row = argv[1];
	if (!strcmp(g_row, "C1")) c1();
	else if (!strcmp(g_row, "C2")) c2();
	else if (!strcmp(g_row, "C3")) c3();
	else return 2;
	printf("ok %s checks=%u\n", g_row, g_checks);
	return 0;
}
