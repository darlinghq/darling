/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest and host probe of libsystem_oslock.sh. Built twice from this file: -DHOST against the live macOS libSystem (public os_unfair_lock
 * only), and as a freestanding guest against the private libSystem and its clean-room headers. `pub.` lines must match byte for byte;
 * `priv.` lines are the guest's own checks and must all be ok. Guest modes "abort_owner" and "abort_unlock" end in abort() by design. */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <os/lock.h>
#ifndef HOST
#include <os/lock_private.h>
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

static void recursive_cases(void)
{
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

#endif

int main(int argc, char **argv)
{
#ifndef HOST
	if (argc > 1 && !strcmp(argv[1], "abort_owner")) { os_unfair_lock l = OS_UNFAIR_LOCK_INIT; os_unfair_lock_assert_owner(&l); printf("survived\n"); fflush(stdout); _exit(0); }
	if (argc > 1 && !strcmp(argv[1], "abort_unlock")) { os_unfair_lock l = OS_UNFAIR_LOCK_INIT; os_unfair_lock_unlock(&l); printf("survived\n"); fflush(stdout); _exit(0); }
#else
	(void)argc; (void)argv;
#endif
	pub_cases();
#ifndef HOST
	recursive_cases();
#endif
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
