/* SPDX-License-Identifier: GPL-3.0-only */
/* exit from a worker thread, and main returning while a worker still runs; the host and ours run the same file. Usage: thr_exit exit|detached|race. */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern void _tlv_atexit(void (*)(void *), void *);
static volatile int arrived;
static void say(const char *s) { write(1, s, strlen(s)); }
static void handler(void) { say("atexit\n"); }
static void tlv_dtor(void *a) { (void)a; say("tlv dtor\n"); }
static __thread int tv = 1;

static void *exiter(void *a) { _tlv_atexit(tlv_dtor, 0); tv++; exit((int)(long)a); }
static void *racer(void *a)
{
	__atomic_add_fetch(&arrived, 1, __ATOMIC_SEQ_CST);
	while (arrived < 2) {}
	exit((int)(long)a);
}
extern int sched_yield(void);
static void *sleeper(void *a) { (void)a; for (;;) sched_yield(); }

int main(int argc, char **argv)
{
	pthread_t t, u;
	const char *mode = argc > 1 ? argv[1] : "exit";
	atexit(handler);
	if (!strcmp(mode, "exit")) { pthread_create(&t, 0, exiter, (void *)5); pthread_join(t, 0); return 1; }
	if (!strcmp(mode, "detached")) { pthread_create(&t, 0, sleeper, 0); pthread_detach(t); return 6; }
	for (int i = 0; i < 15; i++) atexit(handler); /* sixteen handlers: two threads popping one list at once would repeat or skip some */
	pthread_create(&t, 0, racer, (void *)7);
	pthread_create(&u, 0, racer, (void *)8);
	pthread_join(t, 0);
	return 1;
}
