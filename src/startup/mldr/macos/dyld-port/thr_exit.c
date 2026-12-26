/* SPDX-License-Identifier: GPL-3.0-only */
/* exit from a worker thread, and main returning while a worker still runs; the host and ours run the same file. Usage: thr_exit exit|detached|race. */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern void _tlv_atexit(void (*)(void *), void *);
static void say(const char *s) { write(1, s, strlen(s)); }
static void handler(void) { say("atexit\n"); }
static void tlv_dtor(void *a) { (void)a; say("tlv dtor\n"); }
static __thread int tv = 1;

static void *exiter(void *a) { _tlv_atexit(tlv_dtor, 0); tv++; exit((int)(long)a); }
#ifdef GUEST
struct timespec { long tv_sec, tv_nsec; };
int nanosleep(const struct timespec *, struct timespec *);
#else
#include <time.h>
#endif
static void nap_ms(long ms) { struct timespec t = { 0, ms * 1000000 }; nanosleep(&t, 0); }
static void slow_handler(void) { nap_ms(300); say("atexit\n"); }
static void *racer(void *a) /* 7 exits at once; 8 calls exit 80 ms later, while 7's handlers are still running */
{
	if ((long)a == 8) nap_ms(80);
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
	for (int i = 0; i < 15; i++) atexit(handler);
	atexit(slow_handler); /* runs first */
	pthread_create(&t, 0, racer, (void *)7);
	pthread_create(&u, 0, racer, (void *)8);
	pthread_join(t, 0);
	return 1;
}
