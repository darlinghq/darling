/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: dlopen, dlsym, dlclose, dlerror and image callbacks under threads. Usage: dl_threads load|err|errfree|cb|gate|join|lock|closerace|timeout. */
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

extern int sched_yield(void);
extern int pipe(int *);
extern long read(int, void *, unsigned long);
extern int fcntl(int, int, ...);
extern void (*libsystem_dl_test_pause)(void); /* test-only exports */
extern unsigned libsystem_dl_test_wait_ms;
extern unsigned long libsystem_heap_bumped(void);
extern int dup2(int, int);
extern long write(int, const void *, unsigned long);
extern int nanosleep(const void *, void *);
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
static void *fail_once(void *a) { (void)a; dlopen("/app/lib/libNoneB.dylib", RTLD_NOW); return 0; } /* leaves a dlerror buffer behind */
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

static void *opener(void *a)
{
	return dlopen((const char *)a, RTLD_NOW | RTLD_GLOBAL);
}
static void nap_ms(long ms) { struct { long s, n; } t = { 0, ms * 1000000 }; nanosleep(&t, 0); }

/* Opens libCh (dl_libctor.c) on *t and returns once its initialiser runs; the initialiser ends when hold_end is written. */
static int hold_began, hold_end;
static void open_held(pthread_t *t)
{
	int began[2], end[2];
	char b;
	pipe(began);
	pipe(end);
	dup2(began[1], 100);
	dup2(end[0], 101);
	hold_began = began[0]; hold_end = end[1];
	pthread_create(t, 0, opener, "/app/lib/libCh.dylib");
	read(began[0], &b, 1);
}
static void let_go(void) { libsystem_dl_test_pause = 0; write(hold_end, "x", 1); } /* the hook (a call waits for the initialiser); also ends one that no call waited for */

static volatile int cb_armed, cb_active;
static void slow_cb(const struct mach_header *m, intptr_t s)
{
	(void)m; (void)s;
	if (cb_armed && !cb_active) { cb_active = 1; nap_ms(250); cb_active = 0; cb_armed = 0; } /* runs inside the loading thread's dlopen, under dyld's lock */
}
static void *armed_open(void *a) { cb_armed = 1; return dlopen((const char *)a, RTLD_NOW); }

/* closerace: B's dlclose is held (by the test hook) after its check and before its lock until A's initialiser runs; the image B's dlclose removes
 * must not be removed while that initialiser still runs. */
static volatile int b_in_hook, release_b, removed_early, in_pipe;
static void hold_b(void) { if (b_in_hook) { let_go(); return; } b_in_hook = 1; while (!release_b) {} }
static void on_remove(const struct mach_header *m, intptr_t s)
{
	char c;
	(void)m; (void)s;
	if (in_pipe && read(hold_began, &c, 1) != 1) removed_early = 1; /* the end byte is not there yet */
}
static void *closer(void *a) { return (void *)(long)dlclose(a); }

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
	if (!strcmp(mode, "gate")) { /* a dlsym during another thread's initialiser waits for it */
		open_held(&t[0]);
		libsystem_dl_test_pause = let_go;
		int *done = dlsym(RTLD_DEFAULT, "ctor_done");
		printf("dlsym waited for the other thread's initialiser: %s\n", done && *done ? "yes" : "NO");
		let_go(); /* for a dlsym that did not wait */
		pthread_join(t[0], 0);
	} else if (!strcmp(mode, "lock")) { /* while a thread is inside dlopen's locked region, dlopen, dlsym, dlclose and dladdr of another wait */
		const char *op[4] = { "dlopen", "dlsym", "dlclose", "dladdr" };
		_dyld_register_func_for_add_image(slow_cb);
		for (int k = 0; k < 4; k++) {
			void *keep = dlopen("/app/lib/libZ4.dylib", RTLD_NOW), *other = 0;
			pthread_create(&t[0], 0, armed_open, "/app/lib/libZ3.dylib");
			while (!cb_active) {}
			if (k == 0) other = dlopen("/app/lib/libZ1.dylib", RTLD_NOW);
			else if (k == 1) other = dlsym(keep, "z_val");
			else if (k == 2) other = (void *)(long)(dlclose(keep) == 0);
			else { Dl_info di; other = (void *)(long)dladdr((void *)main, &di); }
			printf("%s waited for the load: %s\n", op[k], !cb_active && other ? "yes" : "NO");
			pthread_join(t[0], &r[0]);
			if (r[0]) dlclose(r[0]);
			if (k != 2) dlclose(keep);
			if (k == 0 && other) dlclose(other);
		}
	} else if (!strcmp(mode, "closerace")) {
		void *keep = dlopen("/app/lib/libZ4.dylib", RTLD_NOW);
		_dyld_register_func_for_remove_image(on_remove);
		libsystem_dl_test_pause = hold_b;
		pthread_create(&t[1], 0, closer, keep);
		while (!b_in_hook) {}
		open_held(&t[0]);
		fcntl(hold_began, 4 /* F_SETFL */, 4 /* O_NONBLOCK */);
		in_pipe = 1;
		release_b = 1;
		pthread_join(t[1], &r[1]);
		let_go(); /* for a dlclose that did not wait */
		pthread_join(t[0], &r[0]);
		printf("dlclose collected images only after the other thread's initialiser finished: %s\n", removed_early ? "NO" : "yes");
	} else if (!strcmp(mode, "timeout")) { /* a wait that runs out fails the call loudly, naming the cause */
		void *keep = dlopen("/app/lib/libZ4.dylib", RTLD_NOW);
		open_held(&t[0]); /* it runs until all three calls gave up */
		libsystem_dl_test_wait_ms = 30;
		char e1[80], e2[80], e3[80];
		int c = dlclose(keep);
		snprintf(e1, sizeof e1, "%s", dlerror() ?: "-"); /* dlerror's buffer is one per thread: copy each text at once */
		void *sy = dlsym(RTLD_DEFAULT, "puts");
		snprintf(e2, sizeof e2, "%s", dlerror() ?: "-");
		void *o = dlopen("/app/lib/libZ1.dylib", RTLD_NOW);
		snprintf(e3, sizeof e3, "%s", dlerror() ?: "-");
		printf("dlclose %d [%s]\ndlsym %s [%s]\ndlopen %s [%s]\n", c, e1, sy ? "found" : "NULL", e2, o ? "opened" : "NULL", e3);
		write(hold_end, "e", 1);
		pthread_join(t[0], 0);
		libsystem_dl_test_wait_ms = 30000;
		printf("afterwards dlclose %d\n", dlclose(keep));
	} else if (!strcmp(mode, "join")) { /* an initialiser that waits for another thread's dlsym still finishes */
		libsystem_dl_test_wait_ms = 1000; /* the real limit is longer */
		open_held(&t[0]);
		dlsym(RTLD_DEFAULT, "puts");
		write(hold_end, "x", 1);
		pthread_join(t[0], &r[0]);
		printf("an initialiser waiting for another thread's dlsym finished: %s\n", r[0] ? "yes" : "NO");
	} else if (!strcmp(mode, "load")) {
		uint32_t start = _dyld_image_count();
		pthread_create(&t[0], 0, loader, (void *)1);
		pthread_create(&t[1], 0, loader, (void *)2);
		pthread_join(t[0], &r[0]); pthread_join(t[1], &r[1]);
		printf("loads: bad %ld %ld, images back to the start: %s\n", (long)r[0], (long)r[1], _dyld_image_count() == start ? "yes" : "NO");
	} else if (!strcmp(mode, "errfree")) { /* each thread's dlerror buffer is freed when the thread ends: the heap stays bounded over 1000 threads */
		pthread_create(&t[0], 0, fail_once, 0); pthread_join(t[0], 0);
		unsigned long before = libsystem_heap_bumped();
		for (int i = 0; i < 1000; i++) { pthread_create(&t[0], 0, fail_once, 0); pthread_join(t[0], 0); }
		printf("heap bounded over 1000 threads that each fail a dlopen: %s\n", libsystem_heap_bumped() - before < 65536 ? "yes" : "NO");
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
