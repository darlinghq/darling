/* SPDX-License-Identifier: GPL-3.0-only */
/* The POSIX thread calls, same source for the host and the private libSystem: create/join/detach/self and mutex kinds. Arg "own": the
 * checks that only make sense for ours (stack rounding, pthread_exit cleanup). */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#ifdef GUEST
struct timespec { long tv_sec, tv_nsec; };
int nanosleep(const struct timespec *, struct timespec *);
extern int libsystem_thread_live(void);
#else
#include <time.h>
#endif
static void nap(long ms) { struct timespec ts = { 0, ms * 1000000 }; nanosleep(&ts, 0); }
static pthread_t seen[2];
static volatile int detached_ran, flag;

static void *ret_arg(void *a) { return (char *)a + 1; }
static void *record_self(void *a) { seen[(long)a] = pthread_self(); return 0; }
static void *det(void *a) { (void)a; detached_ran = 1; return 0; }
static void *det_wait(void *a) { (void)a; nap(300); return 0; } /* alive while main tries to join it */
#ifdef GUEST
static void *exits(void *a) { (void)a; pthread_exit((void *)5); }
#endif
static void *hold_mutex(void *a)
{
	pthread_mutex_lock((pthread_mutex_t *)a);
	flag = 1;
	pthread_mutex_unlock((pthread_mutex_t *)a);
	return 0;
}

int main(int argc, char **argv)
{
	pthread_t t;
	void *r = 0;
	pthread_create(&t, 0, ret_arg, (void *)41);
	pthread_join(t, &r);
	printf("join value %ld\n", (long)r);
	pthread_attr_t at;
	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	pthread_create(&t, &at, det, 0);
	for (int i = 0; i < 2000 && !detached_ran; i++) nap(1);
	printf("detached ran %d\n", detached_ran);
	pthread_create(&t, &at, det_wait, 0);
	printf("join of a thread created detached fails: %d\n", pthread_join(t, 0) != 0);
	nap(350);
	pthread_t a, b;
	pthread_create(&a, 0, record_self, (void *)0); pthread_join(a, 0);
	pthread_create(&b, 0, record_self, (void *)1); pthread_join(b, 0);
	printf("self stable %d, differs from main %d\n", pthread_equal(pthread_self(), pthread_self()), !pthread_equal(seen[0], pthread_self()));
	pthread_mutexattr_t ma;
	pthread_mutex_t em, rm;
	pthread_mutexattr_init(&ma);
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_ERRORCHECK);
	pthread_mutex_init(&em, &ma);
	pthread_mutex_lock(&em);
	printf("errorcheck relock %d (EDEADLK %d)\n", pthread_mutex_lock(&em), EDEADLK);
	pthread_mutex_unlock(&em);
	printf("errorcheck unlock when free %d (EPERM %d)\n", pthread_mutex_unlock(&em), EPERM);
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&rm, &ma);
	pthread_mutex_lock(&rm); pthread_mutex_lock(&rm);
	printf("recursive unlock %d\n", pthread_mutex_unlock(&rm));
	pthread_create(&t, 0, hold_mutex, &rm);
	nap(60);
	printf("another thread blocked while the recursive mutex is held: %s\n", flag ? "NO" : "yes");
	pthread_mutex_unlock(&rm);
	pthread_join(t, 0);
	printf("another thread got it after the unlock: %d\n", flag);
	pthread_mutex_t nm;
	pthread_mutex_init(&nm, 0);
	printf("trylock free %d, again %d (EBUSY %d)\n", pthread_mutex_trylock(&nm), pthread_mutex_trylock(&nm), EBUSY);
	printf("destroy while locked %d (EBUSY %d)\n", pthread_mutex_destroy(&nm), EBUSY);
	pthread_mutex_unlock(&nm);
	printf("destroy when free %d\n", pthread_mutex_destroy(&nm));
	printf("recursive trylock by the owner %d %d\n", pthread_mutex_trylock(&rm), pthread_mutex_trylock(&rm));
	pthread_mutex_unlock(&rm); pthread_mutex_unlock(&rm);
	printf("recursive unlock after the trylocks: %d (EPERM %d)\n", pthread_mutex_unlock(&rm), EPERM);
	#ifdef GUEST
	if (argc > 1 && !strcmp(argv[1], "own")) {
		pthread_attr_t sa; size_t sz = 0;
		pthread_attr_init(&sa);
		pthread_attr_setstacksize(&sa, 0x4001 + 0x10000);
		pthread_attr_getstacksize(&sa, &sz);
		pthread_mutex_t fm;
		pthread_mutex_init(&fm, 0);
		*(volatile unsigned *)&fm = 0x32AAABA7; /* a platform static initialiser's signature in the lock word */
		printf("foreign initialiser: lock %d trylock %d (EINVAL %d)\n", pthread_mutex_lock(&fm), pthread_mutex_trylock(&fm), EINVAL);
		pthread_cond_t cx = PTHREAD_COND_INITIALIZER;
		printf("cond_wait on a platform initialiser: %d (EINVAL %d)\n", pthread_cond_wait(&cx, &fm), EINVAL);
		pthread_mutex_t xm;
		pthread_mutexattr_t xa;
		pthread_mutexattr_init(&xa);
		pthread_mutexattr_settype(&xa, PTHREAD_MUTEX_ERRORCHECK);
		pthread_mutex_init(&xm, &xa);
		printf("cond_wait on a mutex it does not own: %d (EPERM %d)\n", pthread_cond_wait(&cx, &xm), EPERM);
		printf("stack rounded to %zu\n", sz);
		int before = libsystem_thread_live();
		pthread_create(&t, 0, exits, 0);
		pthread_join(t, &r);
		printf("pthread_exit value %ld, live threads before %d after %d\n", (long)r, before, libsystem_thread_live());
	}
#else
	(void)argc; (void)argv;
#endif
	return 0;
}
