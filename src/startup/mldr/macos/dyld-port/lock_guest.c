/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: two threads load, call and unload the same 16 dylibs, four rounds, in the same order: each load holds dyld's global lock for a while, so they meet there. */
#include <dlfcn.h>
#include <stdio.h>

extern int libsystem_thread_spawn(void *(*)(void *), void *, void **);
extern int libsystem_thread_join(void *, void **);

static volatile int ready;

static void *worker(void *p)
{
	long bad = 0;
	char path[32];
	(void)p;
	__atomic_add_fetch(&ready, 1, __ATOMIC_SEQ_CST);
	while (ready < 2) {} /* both threads start together */
	for (int i = 0; i < 64; i++) {
		snprintf(path, sizeof path, "/app/lib/libLK%d.dylib", i % 16);
		void *h = dlopen(path, RTLD_NOW);
		int (*f)(void) = h ? (int (*)(void))dlsym(h, "lock_lib_value") : 0;
		if (!f || f() != 7 || dlclose(h)) bad++;
	}
	return (void *)bad;
}

int main(void)
{
	void *h[2], *r[2];
	for (int i = 0; i < 2; i++)
		if (libsystem_thread_spawn(worker, 0, &h[i])) { printf("spawn failed\n"); return 1; }
	for (int i = 0; i < 2; i++)
		if (libsystem_thread_join(h[i], &r[i])) { printf("join failed\n"); return 1; }
	printf("failed loads: %ld %ld\n", (long)r[0], (long)r[1]);
	return (long)r[0] + (long)r[1] ? 1 : 0;
}
