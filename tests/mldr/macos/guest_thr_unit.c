// SPDX-License-Identifier: GPL-3.0-only
/* The guest thread table alone (macos/guest_thr.c, included here so that C3 sees its unlock): guest_thr_unit C1|...|C7.
 * C6 runs in the ThreadSanitizer build. guest_thr_probes.py holds the planted defects. */
#include <errno.h>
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

static void c4(void)
{
	guest_thr_lock();
	struct guest_thr *a = guest_thr_claim(), *b = guest_thr_claim();
	CHECK(!guest_thr_by_port(0), "port 0 names a slot");
	a->port = 0x103;
	b->port = 0x203;
	CHECK(guest_thr_by_port(0x203) == b && guest_thr_by_port(0x103) == a, "a port found the wrong slot");
	CHECK(!guest_thr_by_port(0x303), "an unknown port found a slot");
	CHECK(guest_thr_is_port(0x103), "a live thread's port is not known");
	guest_thr_release(a);
	CHECK(!guest_thr_by_port(0x103), "a released slot is still found");
	CHECK(guest_thr_claim() == a && !a->port, "a reused slot keeps its port");
	guest_thr_unlock();
}

static int below_100(uint32_t port) { return port < 100; }

static void c5(void)
{
	guest_thr_lock();
	CHECK(!guest_thr_port_add(0) && !guest_thr_is_port(0), "port 0 is a thread port");
	CHECK(!guest_thr_port_add(7) && !guest_thr_port_add(200), "a port was not added");
	CHECK(guest_thr_is_port(7) && guest_thr_is_port(200) && !guest_thr_is_port(8), "the set does not answer for its ports");
	for (uint32_t p = 1; p <= GUEST_THR_PORTS - 2; p++) CHECK(!guest_thr_port_add(1000 + p), "the set is full too early");
	CHECK(!guest_thr_port_add(7), "a port added again takes a second place");
	CHECK(guest_thr_port_add(9) == ENOMEM, "a full set took one more");
	guest_thr_port_sweep(below_100);
	CHECK(guest_thr_is_port(7), "the sweep dropped a live port");
	CHECK(!guest_thr_is_port(200) && !guest_thr_is_port(1001), "a dead port is still known");
	CHECK(!guest_thr_port_add(9) && guest_thr_is_port(9), "the sweep made no room");
	guest_thr_unlock();
}

static void c7(void)
{
	guest_thr_lock();
	CHECK(!guest_thr_port_add(0x203) && !guest_thr_port_add(0x303), "a port was not added");
	guest_thr_port_forget(0x403);
	CHECK(guest_thr_is_port(0x203) && guest_thr_is_port(0x303), "forgetting an unknown name dropped another");
	guest_thr_port_forget(0x203);
	CHECK(!guest_thr_is_port(0x203), "a forgotten name is still known");
	CHECK(guest_thr_is_port(0x303), "forget dropped another name");
	struct guest_thr *t = guest_thr_claim();
	t->port = 0x103;
	CHECK(!guest_thr_port_add(0x103), "a port was not added");
	guest_thr_release(t);
	CHECK(!guest_thr_is_port(0x103), "a dead thread's name is still a thread's");
	CHECK(guest_thr_is_port(0x303), "release forgot another name");
	guest_thr_unlock();
}

static void *churn(void *arg)
{
	const uint32_t port = 1 + (uint32_t)(uintptr_t)arg;
	for (int i = 0; i < 200; i++) {
		struct guest_thr *t = claim();
		guest_thr_set_current(t);
		guest_thr_lock();
		t->port = port;
		(void)guest_thr_port_add(port);
		(void)guest_thr_is_port(port);
		guest_thr_port_sweep(below_100);
		guest_thr_unlock();
		guest_thr_exit(t);
	}
	return 0;
}

static void c6(void)
{
	pthread_t p[4];
	for (uintptr_t i = 0; i < 4; i++) CHECK(!pthread_create(&p[i], 0, churn, (void *)i), "no thread");
	for (int i = 0; i < 4; i++) CHECK(!pthread_join(p[i], 0), "no join");
}

int main(int argc, char **argv)
{
	alarm(60); /* the signal ends the process: an error, never a row's result */
	if (argc != 2 || guest_thr_init()) return 2;
	g_row = argv[1];
	if (!strcmp(g_row, "C1")) c1();
	else if (!strcmp(g_row, "C2")) c2();
	else if (!strcmp(g_row, "C3")) c3();
	else if (!strcmp(g_row, "C4")) c4();
	else if (!strcmp(g_row, "C5")) c5();
	else if (!strcmp(g_row, "C6")) c6();
	else if (!strcmp(g_row, "C7")) c7();
	else return 2;
	printf("ok %s checks=%u\n", g_row, g_checks);
	return 0;
}
