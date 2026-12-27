/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest and host probe of libsystem_oslock.sh. Built twice from this file: -DHOST against the live macOS libSystem (public os_unfair_lock
 * only), and as a freestanding guest against the private libSystem and its clean-room headers. `pub.` lines must match byte for byte;
 * `priv.` lines are the guest's own checks and must all be ok. Guest modes "abort_owner", "abort_unlock" and "abort_runlock" end in abort() by design. */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <os/lock.h>
#ifndef HOST
#include <os/lock_private.h>
#include <pthread/tsd_private.h>
extern void _exit(int);
#else
#include <unistd.h>
#endif

enum { THREADS = 4, ITERS = 20000 };

static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
static unsigned long counter;

static void *contend(void *arg)
{
	(void)arg;
	for (int i = 0; i < ITERS; i++) {
		os_unfair_lock_lock(&lock);
		unsigned long v = counter; /* plain read-modify-write: only the lock keeps it exact */
		counter = v + 1;
		os_unfair_lock_unlock(&lock);
	}
	return 0;
}

static int other_result;
static void *other_trylock(void *arg) { other_result = os_unfair_lock_trylock(arg); if (other_result) os_unfair_lock_unlock(arg); return 0; }
static void *other_assert_not_owner(void *arg) { os_unfair_lock_assert_not_owner(arg); other_result = 1; return 0; }

static void run(void *(*fn)(void *), void *arg)
{
	pthread_t t;
	if (pthread_create(&t, 0, fn, arg)) { printf("pub.pthread_create_failed=1\n"); fflush(stdout); _exit(3); }
	pthread_join(t, 0);
}

static void pub_cases(void)
{
	pthread_t t[THREADS];
	for (int i = 0; i < THREADS; i++) pthread_create(&t[i], 0, contend, 0);
	for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
	printf("pub.contend=%lu\n", counter);

	os_unfair_lock l = OS_UNFAIR_LOCK_INIT;
	printf("pub.trylock_free=%d\n", os_unfair_lock_trylock(&l) ? 1 : 0);
	os_unfair_lock_assert_owner(&l);
	printf("pub.assert_owner_held=ok\n");
	printf("pub.trylock_held_same_thread=%d\n", os_unfair_lock_trylock(&l) ? 1 : 0);
	run(other_trylock, &l);
	printf("pub.trylock_held_other_thread=%d\n", other_result);
	other_result = 0;
	run(other_assert_not_owner, &l);
	printf("pub.assert_not_owner_other_thread=%s\n", other_result ? "ok" : "bad");
	os_unfair_lock_unlock(&l);
	os_unfair_lock_assert_not_owner(&l);
	printf("pub.assert_not_owner_free=ok\n");
	run(other_trylock, &l);
	printf("pub.trylock_after_unlock=%d\n", other_result);
}

#ifndef HOST
static void res(const char *name, int ok) { printf("priv.%s=%s\n", name, ok ? "ok" : "bad"); }

static os_unfair_recursive_lock rl = OS_UNFAIR_RECURSIVE_LOCK_INIT;
static unsigned long rcounter;
static void *rcontend(void *arg)
{
	(void)arg;
	for (int i = 0; i < ITERS; i++) {
		os_unfair_recursive_lock_lock(&rl);
		os_unfair_recursive_lock_lock(&rl);
		rcounter++;
		os_unfair_recursive_lock_unlock(&rl);
		os_unfair_recursive_lock_unlock(&rl);
	}
	return 0;
}
static void *rother(void *arg)
{
	os_unfair_recursive_lock_t r = arg;
	other_result = os_unfair_recursive_lock_trylock(r) ? 1 : 0;
	other_result |= (os_unfair_recursive_lock_tryunlock4objc(r) ? 2 : 0);
	return 0;
}

static os_unfair_lock sl = OS_UNFAIR_LOCK_INIT;
static volatile unsigned started, acquired;
static void *sleeper(void *arg)
{
	(void)arg;
	__atomic_add_fetch(&started, 1, __ATOMIC_SEQ_CST);
	os_unfair_lock_lock(&sl);
	__atomic_add_fetch(&acquired, 1, __ATOMIC_SEQ_CST);
	os_unfair_lock_unlock(&sl);
	return 0;
}
/* every sleeper must get the lock in turn: a release that wakes only one and forgets the rest leaves the others asleep (the run's alarm fires) */
static void sleepers_case(void)
{
	pthread_t t[3];
	os_unfair_lock_lock(&sl);
	for (int i = 0; i < 3; i++) pthread_create(&t[i], 0, sleeper, 0);
	while (__atomic_load_n(&started, __ATOMIC_SEQ_CST) < 3) nanosleep(&(struct timespec){ 0, 1000000 }, 0);
	nanosleep(&(struct timespec){ 0, 200000000 }, 0); /* let all three reach the kernel wait */
	os_unfair_lock_unlock(&sl);
	for (int i = 0; i < 3; i++) pthread_join(t[i], 0);
	res("three_sleepers_all_acquire", acquired == 3);
}

static void recursive_cases(void)
{
	sleepers_case();
	os_unfair_recursive_lock r = OS_UNFAIR_RECURSIVE_LOCK_INIT;
	os_unfair_recursive_lock_lock(&r);
	os_unfair_recursive_lock_lock(&r);
	res("recursive_depth2", r.ourl_count == 2 && os_unfair_recursive_lock_trylock(&r) && r.ourl_count == 3);
	run(rother, &r);
	res("recursive_other_thread_excluded", other_result == 0); /* neither takes nor releases it */
	os_unfair_recursive_lock_unlock(&r);
	os_unfair_recursive_lock_unlock(&r);
	res("recursive_still_held", os_unfair_recursive_lock_tryunlock4objc(&r) == 1 && r.ourl_lock._os_unfair_lock_opaque == 0);
	res("recursive_tryunlock_not_owner", os_unfair_recursive_lock_tryunlock4objc(&r) == 0);
	run(rother, &r);
	res("recursive_free_other_takes", other_result == 3);
	pthread_t t[THREADS];
	for (int i = 0; i < THREADS; i++) pthread_create(&t[i], 0, rcontend, 0);
	for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
	res("recursive_contend", rcounter == (unsigned long)THREADS * ITERS);
	os_unfair_lock_lock_with_options_inline(&lock, OS_UNFAIR_LOCK_DATA_SYNCHRONIZATION);
	os_unfair_lock_assert_owner(&lock);
	os_unfair_lock_unlock_inline(&lock);
	res("inline_forms", 1);
}

static volatile int dtor_runs[128];
static void dtor40(void *v) { (void)v; dtor_runs[40]++; }
static void dtor59(void *v) { (void)v; dtor_runs[59]++; }
static void dtor_dyn(void *v) { (void)v; }
static void *use_reserved(void *arg)
{
	(void)arg;
	other_result = _pthread_getspecific_direct(__PTK_FRAMEWORK_OBJC_KEY0) == 0; /* empty in a new thread */
	_pthread_setspecific_direct(__PTK_FRAMEWORK_OBJC_KEY0, (void *)1);
	pthread_setspecific(59, (void *)1);
	other_result = other_result && pthread_getspecific(40) == (void *)1;
	return 0;
}

static void key_cases(void)
{
	int bad = 0;
	pthread_key_t k;
	for (int i = 0; i < 100; i++) {
		if (pthread_key_create(&k, dtor_dyn) || k == 0 || (k >= 40 && k <= 59) || k >= 128) bad++;
		pthread_key_delete(k);
	}
	res("key_create_loop", !bad);
	res("key0_never_used", pthread_setspecific(0, (void *)1) == 22); /* a library key made before main may have taken 0 */
	pthread_key_t live[100];
	bad = 0;
	for (int i = 0; i < 100; i++) {
		if (pthread_key_create(&live[i], dtor_dyn) || live[i] == 0 || (live[i] >= 40 && live[i] <= 59)) bad++;
		for (int j = 0; j < i; j++) bad += live[j] == live[i];
	}
	for (int i = 0; i < 100; i++) pthread_key_delete(live[i]);
	res("key_create_100_live", !bad);

	/* objc4 writes keys 41, 42 and 44 without pthread_key_init_np */
	res("reserved_set_get_without_init", pthread_setspecific(41, (void *)5) == 0 && pthread_getspecific(41) == (void *)5
		&& pthread_setspecific(44, (void *)6) == 0 && pthread_getspecific(44) == (void *)6 && pthread_setspecific(60, (void *)1) == 22);
	pthread_setspecific(41, 0);
	pthread_setspecific(44, 0);
	res("key_init_rejects_low", pthread_key_init_np(39, 0) == 22 && pthread_key_init_np(0, 0) == 22 && pthread_key_init_np(-1, 0) == 22);
	res("key_init_rejects_high", pthread_key_init_np(60, 0) == 22 && pthread_key_init_np(127, 0) == 22);
	res("key_init_ok", pthread_key_init_np(40, dtor40) == 0 && pthread_key_init_np(59, dtor59) == 0);
	res("reserved_main_roundtrip", pthread_setspecific(40, (void *)7) == 0 && pthread_getspecific(40) == (void *)7);
	pthread_setspecific(40, 0);
	other_result = 0;
	run(use_reserved, 0);
	res("reserved_thread_value", other_result);
	res("reserved_dtor_at_exit", dtor_runs[40] == 1 && dtor_runs[59] == 1);
	res("has_direct_tsd_zero", _pthread_has_direct_tsd() == 0);

	pthread_key_t hi[128];
	int n = 0;
	while (n < 128 && pthread_key_create(&hi[n], 0) == 0) n++;
	printf("priv.dynamic_key_high_water=%d\n", n);
	res("dynamic_keys_enough", n >= 100 && n < 128);
	for (int i = 0; i < n; i++) pthread_key_delete(hi[i]);
	pthread_setspecific(40, (void *)9);
	res("delete_keeps_reserved", pthread_key_delete(40) == 22 && pthread_getspecific(40) == (void *)9);
	pthread_setspecific(40, 0);
}

static void *main_np_thread(void *arg) { (void)arg; other_result = pthread_main_np() == 0; return 0; }

static void thread_cases(void)
{
	res("not_threaded_yet", pthread_is_threaded_np() == 0);
	res("main_np_main", pthread_main_np() != 0);
	run(main_np_thread, 0);
	res("main_np_thread", other_result);
	res("is_threaded_after_create", pthread_is_threaded_np() != 0);
	char b[16];
	memset(b, 'x', sizeof b);
	res("getname_self", pthread_getname_np(pthread_self(), b, sizeof b) == 0 && b[0] == 0);
	res("getname_bad_handle", pthread_getname_np((pthread_t)16, b, sizeof b) == 3);
}
#endif

int main(int argc, char **argv)
{
#ifndef HOST
	if (argc > 1 && !strcmp(argv[1], "abort_owner")) { os_unfair_lock l = OS_UNFAIR_LOCK_INIT; os_unfair_lock_assert_owner(&l); printf("survived\n"); fflush(stdout); _exit(0); }
	if (argc > 1 && !strcmp(argv[1], "abort_runlock")) { os_unfair_recursive_lock r = OS_UNFAIR_RECURSIVE_LOCK_INIT; os_unfair_recursive_lock_unlock(&r); printf("survived\n"); fflush(stdout); _exit(0); }
	if (argc > 1 && !strcmp(argv[1], "abort_unlock")) { os_unfair_lock l = OS_UNFAIR_LOCK_INIT; os_unfair_lock_unlock(&l); printf("survived\n"); fflush(stdout); _exit(0); }
	thread_cases(); /* first: it asserts nothing has created a thread yet */
#else
	(void)argc; (void)argv;
#endif
	pub_cases();
#ifndef HOST
	recursive_cases();
	key_cases();
#endif
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
