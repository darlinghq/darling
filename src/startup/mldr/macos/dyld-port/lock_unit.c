/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of libsystem_lock.c (compiled in): threads from the host libpthread, the locks ours. Prints "lock unit ok". Args: none. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

void libsystem_lock(volatile unsigned *);
void libsystem_unlock(volatile unsigned *);
struct rlock { unsigned word, depth; unsigned long owner; };
void libsystem_rlock(struct rlock *);
void libsystem_runlock(struct rlock *);

enum { THREADS = 4, ROUNDS = 1000000 };
static volatile unsigned word;
static struct rlock rl;
static long total, rtotal;

static void *counter(void *p)
{
	(void)p;
	for (int i = 0; i < ROUNDS; i++) { libsystem_lock(&word); total++; libsystem_unlock(&word); }
	return 0;
}

static void *rcounter(void *p)
{
	(void)p;
	for (int i = 0; i < ROUNDS / 10; i++) { libsystem_rlock(&rl); libsystem_rlock(&rl); rtotal++; libsystem_runlock(&rl); libsystem_runlock(&rl); }
	return 0;
}

static volatile int inside, overlap;
static void *excl(void *p)
{
	(void)p;
	for (int i = 0; i < 20000; i++) {
		libsystem_rlock(&rl);
		if (__atomic_add_fetch(&inside, 1, __ATOMIC_SEQ_CST) != 1) overlap = 1;
		__atomic_sub_fetch(&inside, 1, __ATOMIC_SEQ_CST);
		libsystem_runlock(&rl);
	}
	return 0;
}

static void run(void *(*f)(void *))
{
	pthread_t t[THREADS];
	for (int i = 0; i < THREADS; i++) pthread_create(&t[i], 0, f, 0);
	for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
}

int main(void)
{
	alarm(60); // a lost wakeup hangs: the alarm turns it into a failure
	run(counter);
	if (total != (long)THREADS * ROUNDS) { printf("FAIL: word lock total %ld, want %ld\n", total, (long)THREADS * ROUNDS); return 1; }
	run(rcounter);
	if (rtotal != (long)THREADS * (ROUNDS / 10)) { printf("FAIL: recursive lock total %ld\n", rtotal); return 1; }
	run(excl);
	if (overlap) { printf("FAIL: two threads inside the recursive lock\n"); return 1; }
	if (rl.depth != 0 || rl.owner != 0 || rl.word != 0) { printf("FAIL: lock not back to rest\n"); return 1; }
	libsystem_rlock(&rl); libsystem_rlock(&rl); libsystem_rlock(&rl);
	if (rl.depth != 3) { printf("FAIL: depth %u after three acquisitions\n", rl.depth); return 1; }
	libsystem_runlock(&rl); libsystem_runlock(&rl); libsystem_runlock(&rl);
	if (rl.depth || rl.word) { printf("FAIL: not released after matching unlocks\n"); return 1; }
	printf("lock unit ok\n");
	return 0;
}
