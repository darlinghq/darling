/* SPDX-License-Identifier: GPL-3.0-only */
/* Thread-local variables under eight threads, in the program, a linked dylib and a dlopen'ed one; the host and ours run the same file.
 * Usage: tlv_threads LIBDIR [leak]. "leak" (ours only) runs 500 threads one after the other and prints whether the heap stayed bounded. */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { N = 8 };
__thread int t_val = 5;
extern int l_get(void);
extern void l_set(int);
extern void _tlv_atexit(void (*)(void *), void *);
#ifdef GUEST
extern unsigned long libsystem_heap_bumped(void);
#endif
static int (*dget)(void);
static void (*dset)(int);
static volatile int arrived, registered;
static int fresh[N], values[N], dtor_here[N], dtor_order[N];
static pthread_t selves[N];
static int seq[N];

static void first(void *a) { long i = (long)a; dtor_order[i] = seq[i]++ == 0; } /* registered second, so it runs first */
static void second(void *a)
{
	long i = (long)a;
	dtor_here[i] = pthread_equal(pthread_self(), selves[i]) && seq[i] == 1;
	seq[i]++;
}
static void *worker(void *a)
{
	long i = (long)a;
	selves[i] = pthread_self();
	fresh[i] = t_val == 5 && l_get() == 7003 && dget() == 104;
	t_val = 100 + (int)i; l_set(200 + (int)i); dset(300 + (int)i);
	__atomic_add_fetch(&arrived, 1, __ATOMIC_SEQ_CST);
	while (arrived < N) {}
	values[i] = t_val == 100 + i && l_get() == 7000 + 200 + i + 3 && dget() == 300 + i + 5;
	_tlv_atexit(second, a);
	_tlv_atexit(first, a);
	__atomic_add_fetch(&registered, 1, __ATOMIC_SEQ_CST);
	while (registered < N) {} /* nobody exits before all have registered: a list shared by the threads always shows */
	return 0;
}
#ifdef GUEST
static void *touch(void *a) { (void)a; t_val++; l_set(1); dset(2); return 0; }
#endif

int main(int argc, char **argv)
{
	char path[512];
	snprintf(path, sizeof path, "%s/libTD.dylib", argv[1]);
	void *h = dlopen(path, RTLD_NOW);
	if (!h) { printf("dlopen failed\n"); return 1; }
	dget = (int (*)(void))dlsym(h, "d_get");
	dset = (void (*)(int))dlsym(h, "d_set");
#ifdef GUEST
	if (argc > 2 && !strcmp(argv[2], "leak")) {
		pthread_t t;
		touch(0); /* the main thread's own blocks come first */
		unsigned long before = libsystem_heap_bumped();
		for (int i = 0; i < 500; i++) { pthread_create(&t, 0, touch, 0); pthread_join(t, 0); }
		printf("heap bounded over 500 threads: %s\n", libsystem_heap_bumped() - before < 65536 ? "yes" : "NO");
		return 0;
	}
#else
	(void)argc;
#endif
	pthread_t t[N];
	for (long i = 0; i < N; i++) pthread_create(&t[i], 0, worker, (void *)i);
	for (int i = 0; i < N; i++) pthread_join(t[i], 0);
	int f = 0, v = 0, d = 0, o = 0;
	for (int i = 0; i < N; i++) { f += fresh[i]; v += values[i]; d += dtor_here[i]; o += dtor_order[i]; }
	printf("fresh initialisers %d of %d, own values %d of %d\n", f, N, v, N);
	printf("destructors on their own thread, newest first: %d %d of %d\n", d, o, N);
	printf("main unchanged: %d %d %d\n", t_val, l_get(), dget());
	return 0;
}
