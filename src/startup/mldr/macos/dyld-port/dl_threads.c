/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: dlopen, dlsym, dlclose, dlerror and image callbacks under threads. Usage: dl_threads load|err|cb. */
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

extern int sched_yield(void);
static volatile int arrived;
static void gather(int n) { __atomic_add_fetch(&arrived, 1, __ATOMIC_SEQ_CST); while (arrived < n) {} }

static void *loader(void *a) /* each thread loads, calls and unloads its own dylib */
{
	char path[40];
	long bad = 0;
	snprintf(path, sizeof path, "/app/lib/libZ%ld.dylib", (long)a);
	gather(2);
	for (int i = 0; i < 2000; i++) {
		void *h = dlopen(path, RTLD_NOW);
		int (*f)(void) = h ? (int (*)(void))dlsym(h, "z_val") : 0;
		if (!f || f() != 77 || dlclose(h)) bad++;
	}
	return (void *)bad;
}

static void *failing(void *a) /* its failed dlopen leaves a message that names its own path */
{
	long bad = 0;
	(void)a;
	gather(2);
	for (int i = 0; i < 300; i++) {
		if (dlopen("/app/lib/libNoneA.dylib", RTLD_NOW)) bad++;
		for (int k = 0; k < 20; k++) sched_yield();
		const char *e = dlerror();
		if (!e || !strstr(e, "libNoneA")) bad++;
	}
	return (void *)bad;
}
static void *succeeding(void *a) /* a thread that never fails sees no error, whatever the other does */
{
	long bad = 0;
	(void)a;
	gather(2);
	for (int i = 0; i < 300; i++) {
		void *h = dlopen("/app/lib/libZ2.dylib", RTLD_NOW);
		if (!h || dlerror()) bad++;
		for (int k = 0; k < 20; k++) sched_yield();
		if (h) dlclose(h);
	}
	return (void *)bad;
}

enum { CBS = 4, MAXIMG = 64 };
static const struct mach_header *img[MAXIMG];
static int count[CBS][MAXIMG], nimg;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static void record(int cb, const struct mach_header *mh)
{
	pthread_mutex_lock(&mu);
	int i = 0;
	while (i < nimg && img[i] != mh) i++;
	if (i == nimg && nimg < MAXIMG) img[nimg++] = mh;
	count[cb][i]++;
	pthread_mutex_unlock(&mu);
}
static void cb0(const struct mach_header *m, intptr_t s) { (void)s; record(0, m); }
static void cb1(const struct mach_header *m, intptr_t s) { (void)s; record(1, m); }
static void cb2(const struct mach_header *m, intptr_t s) { (void)s; record(2, m); }
static void cb3(const struct mach_header *m, intptr_t s) { (void)s; record(3, m); }
static void *registrar(void *a)
{
	static void (*const f[CBS])(const struct mach_header *, intptr_t) = { cb0, cb1, cb2, cb3 };
	gather(CBS + 1);
	_dyld_register_func_for_add_image(f[(long)a]);
	return 0;
}

int main(int argc, char **argv)
{
	pthread_t t[CBS];
	void *r[CBS];
	const char *mode = argc > 1 ? argv[1] : "load";
	if (!strcmp(mode, "load")) {
		uint32_t start = _dyld_image_count();
		pthread_create(&t[0], 0, loader, (void *)1);
		pthread_create(&t[1], 0, loader, (void *)2);
		pthread_join(t[0], &r[0]); pthread_join(t[1], &r[1]);
		printf("loads: bad %ld %ld, images back to the start: %s\n", (long)r[0], (long)r[1], _dyld_image_count() == start ? "yes" : "NO");
	} else if (!strcmp(mode, "err")) {
		pthread_create(&t[0], 0, failing, 0);
		pthread_create(&t[1], 0, succeeding, 0);
		pthread_join(t[0], &r[0]); pthread_join(t[1], &r[1]);
		printf("dlerror per thread: bad %ld %ld\n", (long)r[0], (long)r[1]);
	} else {
		for (long i = 0; i < CBS; i++) pthread_create(&t[i], 0, registrar, (void *)i);
		gather(CBS + 1);
		for (int i = 1; i <= 4; i++) {
			char path[40];
			snprintf(path, sizeof path, "/app/lib/libZ%d.dylib", i);
			dlopen(path, RTLD_NOW);
		}
		for (int i = 0; i < CBS; i++) pthread_join(t[i], 0);
		int once = 0, bad = 0;
		for (int c = 0; c < CBS; c++)
			for (uint32_t i = 0; i < _dyld_image_count(); i++) {
				int k = 0;
				while (k < nimg && img[k] != _dyld_get_image_header(i)) k++;
				if (k < nimg && count[c][k] == 1) once++; else bad++;
			}
		printf("images seen once by each of %d callbacks: %d, other: %d\n", CBS, once, bad);
		return bad != 0;
	}
	return 0;
}
