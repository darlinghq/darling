/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: two threads load, call and unload the same 16 dylibs, four rounds, in the same order: each load holds dyld's global lock for a while, so they meet there. */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>

static volatile int ready;

static void *worker(void *p)
{
	long bad = 0;
	char path[32];
	__atomic_add_fetch(&ready, 1, __ATOMIC_SEQ_CST);
	while (ready < 2) {} /* both threads start together */
	for (int i = 0; i < 64; i++) {
		snprintf(path, sizeof path, "/app/lib/libLK%d.dylib", i % 16);
		void *h = dlopen(path, RTLD_NOW);
		int (*f)(void) = h ? (int (*)(void))dlsym(h, "lock_lib_value") : 0;
		if (!f || f() != 7 || dlclose(h)) {
			bad++;
			const char *e = dlerror();
			fprintf(stderr, "thread %ld load %d: %s\n", (long)p, i, e ? e : "no dlerror");
		}
	}
	return (void *)bad;
}

int main(void)
{
	pthread_t h[2];
	void *r[2];
	for (int i = 0; i < 2; i++)
		if (pthread_create(&h[i], 0, worker, (void *)(long)i)) { printf("spawn failed\n"); return 1; }
	for (int i = 0; i < 2; i++)
		if (pthread_join(h[i], &r[i])) { printf("join failed\n"); return 1; }
	printf("failed loads: %ld %ld\n", (long)r[0], (long)r[1]);
	return (long)r[0] + (long)r[1] ? 1 : 0;
}
