/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: starts a thread through the launcher's thread service and checks what main can see of it. Arg "hold": the thread spins until main
 * lets go, so a debugger can look at its stack. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern void *libsystem_thread_entry(void *, void *);
extern int libsystem_thread_registered(void);
extern unsigned long libsystem_thread_key(void);
struct timespec { long tv_sec, tv_nsec; };
extern int nanosleep(const struct timespec *, struct timespec *);

struct shared { volatile int gate, hold, registered; volatile unsigned long key, written; };

static void *worker(void *p)
{
	struct shared *s = p;
	s->key = libsystem_thread_key();
	s->registered = libsystem_thread_registered();
	s->written = 42;
	while (s->hold && !s->gate) {}
	return (void *)7;
}

int main(int argc, char **argv)
{
	static struct shared s;
	pthread_t h = 0;
	void *ret = 0;
	s.hold = argc > 1 && !strcmp(argv[1], "hold");
	if (s.hold) printf("entry %lx\n", (unsigned long)libsystem_thread_entry);
	if (pthread_create(&h, 0, worker, &s)) { printf("spawn failed\n"); return 1; }
	if (s.hold) {
		printf("holding\n");
		fflush(stdout);
		struct timespec t = { 8, 0 };
		nanosleep(&t, 0);
		s.gate = 1;
	}
	if (pthread_join(h, &ret)) { printf("join failed\n"); return 1; }
	printf("joined %ld\n", (long)ret);
	printf("written by the thread: %lu\n", (unsigned long)s.written);
	printf("tpidrro differs: %s\n", s.key && s.key != libsystem_thread_key() ? "yes" : "NO");
	printf("thread registered: %s\n", s.registered ? "yes" : "NO");
	printf("main registered: %s\n", libsystem_thread_registered() ? "yes" : "NO");
	return 0;
}
