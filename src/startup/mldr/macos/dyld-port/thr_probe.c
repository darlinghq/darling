/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: starts a thread through the launcher's thread service and checks what main can see of it. */
#include <pthread.h>
#include <stdio.h>

extern int libsystem_thread_registered(void);
extern unsigned long libsystem_thread_key(void);

struct shared { volatile int registered; volatile unsigned long key, written; };

static void *worker(void *p)
{
	struct shared *s = p;
	s->key = libsystem_thread_key();
	s->registered = libsystem_thread_registered();
	s->written = 42;
	return (void *)7;
}

int main(void)
{
	static struct shared s;
	pthread_t h = 0;
	void *ret = 0;
	if (pthread_create(&h, 0, worker, &s)) { printf("spawn failed\n"); return 1; }
	if (pthread_join(h, &ret)) { printf("join failed\n"); return 1; }
	printf("joined %ld\n", (long)ret);
	printf("written by the thread: %lu\n", (unsigned long)s.written);
	printf("tpidrro differs: %s\n", s.key && s.key != libsystem_thread_key() ? "yes" : "NO");
	printf("thread registered: %s\n", s.registered ? "yes" : "NO");
	printf("main registered: %s\n", libsystem_thread_registered() ? "yes" : "NO");
	return 0;
}
