/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of libsystem_dl.c: every forwarder stops with status 72 and a message when dyld lacks its entry, and caches a found one;
 * the waits for another thread's dlopen give up after the limit in elapsed time,
 * with dyld's lock released; neither a stop of the process nor another thread's completing loads use the limit up. */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
typedef struct { const char *a, *b; void *c, *d; } Dl_info;
struct mach_header;
/* declared here: pthread.h and sched.h bring in the platform's nanosleep, which this file replaces */
typedef void *pthread_t;
extern int pthread_create(pthread_t *, const void *, void *(*)(void *), void *); extern int pthread_join(pthread_t, void **); extern int sched_yield(void);
extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *); extern int dlclose(void *); extern char *dlerror(void);
extern int dladdr(const void *, Dl_info *);
extern unsigned _dyld_image_count(void); extern const struct mach_header *_dyld_get_image_header(unsigned);
extern long _dyld_get_image_vmaddr_slide(unsigned); extern const char *_dyld_get_image_name(unsigned);
extern void _dyld_register_func_for_add_image(void (*)(const struct mach_header *, long));
extern void _dyld_register_func_for_remove_image(void (*)(const struct mach_header *, long));
static int mode, lookups, exited;
static char msg[256]; static unsigned msglen;
static jmp_buf env;
static _Thread_local int depth;
static int contend, fails, held;
int libsystem_dl_depth_add(int d) { return depth += d; }
static const char *dlerr;
void libsystem_dlerror_set(const char *m) { dlerr = m; }
/* A clock of 125/3 ns ticks on which every nap lasts 1 ms, ten times what libsystem_dl.c asks for; one nap can be made to last `stop` ticks. */
extern unsigned libsystem_dl_test_wait_ms;
#define MS 24000ull
static unsigned long long now = 1, stop, nap_ticks = MS;
static unsigned naps;
unsigned long long mach_absolute_time(void) { return now; }
int mach_timebase_info(void *i) { unsigned *u = i; u[0] = 125; u[1] = 3; return 0; }
int nanosleep(const void *req, void *rem)
{
	(void)req; (void)rem;
	now += stop ? stop : nap_ticks;
	stop = 0;
	if (++naps > 1000) { printf("FAIL a wait never gives up\n"); exit(1); }
	return 0;
}
static void expect_wait(const char *what, int failed, unsigned want_naps)
{
	char want[64];
	snprintf(want, sizeof want, "%s: timed out waiting for a concurrent dlopen", what);
	if (!failed || !dlerr || strcmp(dlerr, want) || naps != want_naps || held) {
		printf("FAIL %s wait: %u naps, %u wanted, dyld lock held %d, dlerror [%s]\n", what, naps, want_naps, held, dlerr ? dlerr : "-");
		fails++;
	}
	naps = 0; dlerr = 0;
}
/* Another thread that loads, driven from the waiter's pause hook so that the two take turns: it is inside a load whenever the waiter looks. */
extern void (*libsystem_dl_test_pause)(void);
enum { IDLE, NEXT, NEST, STOP };
static volatile int order, loading;
static _Thread_local int loader;
static unsigned turns, turn_order;
static void load_until_stopped(void)
{
	loading = 1;
	for (;;) {
		int o;
		while ((o = __atomic_load_n(&order, __ATOMIC_SEQ_CST)) == IDLE) sched_yield();
		if (o != NEST) return; /* this load ends */
		if (!dlopen("nested", 0)) { printf("FAIL a nested dlopen failed\n"); exit(1); }
		__atomic_store_n(&order, IDLE, __ATOMIC_SEQ_CST);
	}
}
static void *load_thread(void *a)
{
	int o;
	loader = 1;
	do {
		if (!dlopen("back to back", 0)) { printf("FAIL the loading thread's dlopen failed\n"); exit(1); }
		o = order;
		loading = 0;
		__atomic_store_n(&order, IDLE, __ATOMIC_SEQ_CST);
	} while (o != STOP);
	return a;
}
static void tell(int o)
{
	__atomic_store_n(&order, o, __ATOMIC_SEQ_CST);
	while (__atomic_load_n(&order, __ATOMIC_SEQ_CST) != IDLE || (o == NEXT && !loading)) sched_yield();
}
/* every tenth call the other thread does its thing: ends its load and starts the next (until the 160th time), or loads inside its stuck one */
static void take_turn(void)
{
	if (++turns % 10 || !loading) return;
	tell(turn_order == NEXT && turns >= 160 ? STOP : (int)turn_order);
}
static void five_then_stuck(void) { if (++turns % 10 == 0 && turns <= 50) tell(NEXT); }
static void other_gives_up(void) { static int inside; if (inside || ++turns % 10) return; inside = 1; dlopen("z", 0); inside = 0; }
static pthread_t start_loading(int o)
{
	pthread_t t;
	turns = 0; turn_order = (unsigned)o; naps = 0; dlerr = 0;
	pthread_create(&t, 0, load_thread, 0);
	while (!loading) sched_yield();
	libsystem_dl_test_pause = take_turn;
	return t;
}
static void stop_loading(pthread_t t)
{
	libsystem_dl_test_pause = 0;
	if (loading) tell(STOP);
	pthread_join(t, 0);
}
static void expect_outlast(const char *what, int ok)
{
	if (!ok || naps < 150 || held) {
		printf("FAIL %s under back to back loads: %s after %u naps of 1 ms, 30 ms limit, dlerror [%s]\n", what, ok ? "ok" : "failed", naps, dlerr ? dlerr : "-");
		fails++;
	}
}
static void waits_with_a_loader(void)
{
	libsystem_dl_test_wait_ms = 30;
	pthread_t t = start_loading(NEXT);
	expect_outlast("dlsym", dlsym(0, "x") != 0); stop_loading(t);
	t = start_loading(NEXT);
	expect_outlast("dlopen", dlopen("y", 0) != 0); stop_loading(t);
	t = start_loading(NEXT);
	expect_outlast("dlclose", dlclose(0) == 0); held = 0; stop_loading(t);
	naps = 0; dlerr = 0;
	t = start_loading(NEXT); libsystem_dl_test_pause = five_then_stuck; /* the limit starts again, it does not add up */
	expect_wait("dlsym", !dlsym(0, "x"), 79); stop_loading(t);
	t = start_loading(NEST); libsystem_dl_test_pause = other_gives_up; /* another waiter's give-up is no progress */
	expect_wait("dlsym", !dlsym(0, "x"), 39); stop_loading(t);
	t = start_loading(NEST); /* one stuck load that keeps loading from its initialiser */
	expect_wait("dlsym", !dlsym(0, "x"), 30); stop_loading(t);
	t = start_loading(NEST);
	expect_wait("dlclose", dlclose(0) == -1, 30); stop_loading(t);
}
static void *fake_sym(void *h, const char *name, void *caller) { (void)h; (void)name; return caller ? (void *)7 : 0; }
static int fake_close(void *h) { (void)h; return 0; }
static void *fake_open(const char *p, int m, void *caller)
{
	if (loader && depth == 1) load_until_stopped();
	if (contend) { /* this dlopen is in flight; at depth 0 the calls below are another thread's */
		contend = 0; depth = 0;
		/* the shipped limit: 30 s, on naps that count for a second each */
		if (libsystem_dl_test_wait_ms != 30000) { printf("FAIL the default limit is %u ms, not 30000\n", libsystem_dl_test_wait_ms); fails++; }
		nap_ticks = 1000 * MS;
		expect_wait("dlsym", !dlsym(0, "x"), 30);
		nap_ticks = MS;
		libsystem_dl_test_wait_ms = 30;
		expect_wait("dlsym", !dlsym(0, "x"), 30);
		expect_wait("dlopen", !dlopen("y", 0), 30);
		expect_wait("dlclose", dlclose(0) == -1, 30);
		/* a process stopped for 11 s during a nap: that nap counts for one second, so 30 ms of the limit are left */
		libsystem_dl_test_wait_ms = 1030;
		stop = 11000 * MS;
		expect_wait("dlsym", !dlsym(0, "x"), 31);
		stop = 11000 * MS;
		expect_wait("dlclose", dlclose(0) == -1, 31);
		depth = 1;
	}
	return (void *)(long)(m + 1000 + (caller != 0));
}
void libsystem_dyld_lock(void) { held++; }
void libsystem_dyld_unlock(void) { held--; }
int _dyld_func_lookup(const char *name, void **addr)
{
	lookups++;
	*addr = 0;
	if (mode == 0) return 0;
	if (mode == 1) return 1; /* found but null */
	*addr = !strcmp(name, "__dyld_dlsym_internal") ? (void *)fake_sym : !strcmp(name, "__dyld_dlclose") ? (void *)fake_close : (void *)fake_open;
	return 1;
}
long write(int fd, const void *b, unsigned long n) { if (fd == 2 && msglen + n < sizeof msg) { memcpy(msg + msglen, b, n); msglen += n; } return (long)n; }
void _exit(int c) { exited = c; longjmp(env, 1); }
static void expect_stop(const char *what, const char *entry, int m, void (*call)(void))
{
	mode = m; exited = 0; msglen = 0; memset(msg, 0, sizeof msg);
	if (!setjmp(env)) call();
	char want[128];
	snprintf(want, sizeof want, "libSystem: dyld has no %s\n", entry);
	if (exited != 72 || strcmp(msg, want)) { printf("FAIL %s (mode %d): exit %d, message [%s]\n", what, m, exited, msg); fails++; }
}
#define CALL(n, expr) static void c_##n(void) { expr; }
CALL(open, dlopen("x", 1)) CALL(sym, dlsym(0, "x")) CALL(close, dlclose(0)) CALL(error, dlerror()) CALL(addr, dladdr(0, 0))
CALL(count, _dyld_image_count()) CALL(header, _dyld_get_image_header(0)) CALL(slide, _dyld_get_image_vmaddr_slide(0)) CALL(name, _dyld_get_image_name(0))
CALL(add, _dyld_register_func_for_add_image(0)) CALL(remove, _dyld_register_func_for_remove_image(0))
int main(void)
{
	static const struct { const char *what, *entry; void (*fn)(void); } t[] = {
		{ "dlopen", "__dyld_dlopen_internal", c_open }, { "dlsym", "__dyld_dlsym_internal", c_sym }, { "dlclose", "__dyld_dlclose", c_close },
		{ "dlerror", "__dyld_dlerror", c_error }, { "dladdr", "__dyld_dladdr", c_addr }, { "count", "__dyld_image_count", c_count },
		{ "header", "__dyld_get_image_header", c_header }, { "slide", "__dyld_get_image_vmaddr_slide", c_slide },
		{ "name", "__dyld_get_image_name", c_name }, { "add", "__dyld_register_func_for_add_image", c_add },
		{ "remove", "__dyld_register_func_for_remove_image", c_remove } };
	for (unsigned i = 0; i < sizeof t / sizeof *t; i++) { expect_stop(t[i].what, t[i].entry, 0, t[i].fn); expect_stop(t[i].what, t[i].entry, 1, t[i].fn); }
	mode = 2; lookups = 0;
	void *r = dlopen("p", 5), *r2 = dlopen("p", 6);
	if ((long)r != 1006 || (long)r2 != 1007 || lookups != 1) { printf("FAIL forward or cache: %ld %ld, %d lookups\n", (long)r, (long)r2, lookups); fails++; }
	contend = 1;
	dlopen("p", 0);
	depth = 0;
	waits_with_a_loader();
	if (fails) return 1;
	printf("dl unit ok\n");
	return 0;
}
