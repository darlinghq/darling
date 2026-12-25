/* SPDX-License-Identifier: GPL-3.0-only */
/* Condition variables, once and thread-specific keys; same source for the host and the private libSystem. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#ifdef GUEST
#include <time.h>
struct timeval { long tv_sec; int tv_usec; };
int gettimeofday(struct timeval *, void *);
#endif

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int queue[16], head, tail, done;
static long consumed_sum;

static void *producer(void *a)
{
	(void)a;
	for (int i = 1; i <= 1000; i++) {
		pthread_mutex_lock(&mu);
		while (tail - head == 16) pthread_cond_wait(&cv, &mu);
		queue[tail++ % 16] = i;
		pthread_cond_broadcast(&cv);
		pthread_mutex_unlock(&mu);
	}
	pthread_mutex_lock(&mu);
	done = 1;
	pthread_cond_broadcast(&cv);
	pthread_mutex_unlock(&mu);
	return 0;
}

static void *consumer(void *a)
{
	(void)a;
	pthread_mutex_lock(&mu);
	for (;;) {
		while (tail == head && !done) pthread_cond_wait(&cv, &mu);
		if (tail == head) break;
		consumed_sum += queue[head++ % 16];
		pthread_cond_signal(&cv);
	}
	pthread_mutex_unlock(&mu);
	return 0;
}

static pthread_once_t once = PTHREAD_ONCE_INIT;
static int once_runs;
static void once_fn(void) { __atomic_add_fetch(&once_runs, 1, __ATOMIC_SEQ_CST); }
static volatile int ready;
static void once_slow(void) { once_fn(); for (volatile int i = 0; i < 2000000; i++) {} }
static void *once_thread(void *a)
{
	(void)a;
	__atomic_add_fetch(&ready, 1, __ATOMIC_SEQ_CST);
	while (ready < 8) {} /* all eight race */
	pthread_once(&once, once_slow);
	return 0;
}

static pthread_key_t k1, k2;
static pthread_key_t kr, kd, ke;
static int redo_calls, recreated_empty;
static char rv;
static void redo_dtor(void *v) { redo_calls++; if (redo_calls < 3) pthread_setspecific(kr, v); } /* sets its own value again: another round */
static void swap_dtor(void *v)
{
	pthread_key_t n;
	(void)v;
	pthread_key_delete(ke);
	pthread_key_create(&n, 0);
	recreated_empty = pthread_getspecific(n) == 0;
	pthread_key_delete(n);
}
static void *dtor_thread(void *a) { (void)a; pthread_setspecific(kr, &rv); pthread_setspecific(kd, &rv); pthread_setspecific(ke, &rv); return 0; }
static char order[8];
static int norder;
static pthread_mutex_t omu = PTHREAD_MUTEX_INITIALIZER;
static void dtor(void *v)
{
	pthread_mutex_lock(&omu);
	order[norder++] = *(char *)v;
	pthread_mutex_unlock(&omu);
}
static void *key_thread(void *a)
{
	static char x = 'x', y = 'y';
	pthread_setspecific(k1, &x);
	pthread_setspecific(k2, &y);
	return (void *)(long)(pthread_getspecific(k1) == &x && pthread_getspecific(k2) == &y && !a);
}

#ifdef GUEST
static pthread_mutex_t rmu;
static pthread_cond_t rcv = PTHREAD_COND_INITIALIZER;
static int rflag;
static void *rsignal(void *a)
{
	(void)a;
	pthread_mutex_lock(&rmu); /* only possible if the waiter gave the mutex up in full */
	rflag = 1;
	pthread_cond_signal(&rcv);
	pthread_mutex_unlock(&rmu);
	return 0;
}
static pthread_mutex_t om, nm;
static pthread_cond_t ocv = PTHREAD_COND_INITIALIZER;
static int non_owner_rec, non_owner_norm, other_try;
static void *non_owner(void *a) { (void)a; non_owner_rec = pthread_cond_wait(&ocv, &om); non_owner_norm = pthread_cond_wait(&ocv, &nm); return 0; }
static void *try_other(void *a) { (void)a; other_try = pthread_mutex_trylock(&rmu); if (!other_try) pthread_mutex_unlock(&rmu); return 0; }
static pthread_mutex_t twm = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t twc = PTHREAD_COND_INITIALIZER;
static int tw_ready;
static void deadline_after_ms(struct timespec *ts, long ms)
{
	struct timeval tv;
	gettimeofday(&tv, 0);
	ts->tv_sec = tv.tv_sec + ms / 1000;
	ts->tv_nsec = (long)tv.tv_usec * 1000L + (ms % 1000) * 1000000L;
	if (ts->tv_nsec >= 1000000000L) { ts->tv_sec++; ts->tv_nsec -= 1000000000L; }
}
static void *tw_signaller(void *a)
{
	(void)a;
	struct timespec nap = { 0, 20000000 };
	nanosleep(&nap, 0);
	pthread_mutex_lock(&twm);
	tw_ready = 1;
	pthread_cond_signal(&twc);
	pthread_mutex_unlock(&twm);
	return 0;
}
#endif

int main(int argc, char **argv)
{
	pthread_t p, c[3], o[8], k;
	void *r;
	pthread_create(&p, 0, producer, 0);
	for (int i = 0; i < 3; i++) pthread_create(&c[i], 0, consumer, 0);
	pthread_join(p, 0);
	for (int i = 0; i < 3; i++) pthread_join(c[i], 0);
	printf("consumed sum %ld (want 500500)\n", consumed_sum);
	for (int i = 0; i < 8; i++) pthread_create(&o[i], 0, once_thread, 0);
	for (int i = 0; i < 8; i++) pthread_join(o[i], 0);
	printf("once ran %d times\n", once_runs);
	pthread_key_create(&k1, dtor);
	pthread_key_create(&k2, dtor);
	pthread_create(&k, 0, key_thread, 0);
	pthread_join(k, &r);
	printf("values per thread %ld, main sees %s\n", (long)r, pthread_getspecific(k1) ? "a value" : "none");
	pthread_key_create(&kr, redo_dtor);
	pthread_key_create(&kd, swap_dtor);
	pthread_key_create(&ke, 0);
	pthread_create(&k, 0, dtor_thread, 0);
	pthread_join(k, 0);
	printf("a destructor that sets its value again ran %d times; a key deleted and recreated in a destructor starts empty: %d\n", redo_calls, recreated_empty);
	pthread_key_t ka, kb;
	static char xx;
	pthread_key_create(&ka, 0);
	pthread_setspecific(ka, &xx);
	pthread_key_delete(ka);
	pthread_key_create(&kb, 0);
	printf("a key created after a delete starts empty: %s\n", pthread_getspecific(kb) ? "NO" : "yes");
	printf("destructors ran %d times, order %.*s\n", norder, norder, order);
#ifdef GUEST
	if (argc > 1 && argv[1][0] == 'o') { /* ours only: the host releases one level, and the signaller would wait for ever */
		pthread_mutexattr_t ma;
		pthread_mutexattr_init(&ma);
		pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
		pthread_mutex_init(&rmu, &ma);
		pthread_mutex_lock(&rmu); pthread_mutex_lock(&rmu);
		pthread_create(&k, 0, rsignal, 0);
		while (!rflag) pthread_cond_wait(&rcv, &rmu);
		pthread_join(k, 0);
		int u1 = pthread_mutex_unlock(&rmu); /* still held once: depth was restored after the wait */
		pthread_create(&k, 0, try_other, 0);
		pthread_join(k, 0);
		int u2 = pthread_mutex_unlock(&rmu);
		printf("cond wait on a mutex held twice: %d\n", rflag);
		printf("after the wait: unlock %d, trylock from another thread %d (EBUSY %d), unlock %d\n", u1, other_try, EBUSY, u2);
		pthread_mutex_init(&om, &ma);
		pthread_mutex_init(&nm, 0);
		pthread_mutex_lock(&om); pthread_mutex_lock(&om); pthread_mutex_lock(&nm);
		pthread_create(&k, 0, non_owner, 0);
		pthread_join(k, 0);
		printf("cond_wait by a non-owner: recursive %d, normal %d (EPERM %d); the owner's unlocks %d %d %d\n", non_owner_rec, non_owner_norm, EPERM,
		       pthread_mutex_unlock(&om), pthread_mutex_unlock(&om), pthread_mutex_unlock(&nm));
		struct timespec dl, past = { 0, 0 }, min_ts = { (-9223372036854775807L - 1L), 0 };
		deadline_after_ms(&dl, 10000);
		struct timespec bad1 = { dl.tv_sec, -1 }, bad2 = { dl.tv_sec, 1000000000L };
		pthread_mutex_t fm = PTHREAD_MUTEX_INITIALIZER;
		*(volatile unsigned *)&fm = 0x32AAABA7;
		int tw_for = pthread_cond_timedwait(&twc, &fm, &dl);
		int tw_nonown = pthread_cond_timedwait(&twc, &twm, &dl);
		pthread_mutex_lock(&twm);
		int tw_past = pthread_cond_timedwait(&twc, &twm, &past);
		int tw_min = pthread_cond_timedwait(&twc, &twm, &min_ts);
		int tw_bad1 = pthread_cond_timedwait(&twc, &twm, &bad1);
		int tw_bad2 = pthread_cond_timedwait(&twc, &twm, &bad2);
		int tw_null = pthread_cond_timedwait(&twc, &twm, 0);
		deadline_after_ms(&dl, 30);
		int tw_to = pthread_cond_timedwait(&twc, &twm, &dl);
		tw_ready = 0;
		pthread_create(&k, 0, tw_signaller, 0);
		deadline_after_ms(&dl, 5000);
		int tw_sig = 0;
		while (!tw_ready && !tw_sig) tw_sig = pthread_cond_timedwait(&twc, &twm, &dl);
		pthread_mutex_unlock(&twm);
		pthread_join(k, 0);
		pthread_mutex_lock(&om); pthread_mutex_lock(&om);
		deadline_after_ms(&dl, 20);
		int tw_rec = pthread_cond_timedwait(&twc, &om, &dl);
		int tw_ru1 = pthread_mutex_unlock(&om), tw_ru2 = pthread_mutex_unlock(&om);
		printf("timedwait: past %d min %d to %d rec %d/%d/%d (ETIMEDOUT %d), bad %d %d %d for %d (EINVAL %d), nonown %d (EPERM %d), sig %d/%d\n",
		       tw_past, tw_min, tw_to, tw_rec, tw_ru1, tw_ru2, ETIMEDOUT, tw_bad1, tw_bad2, tw_null, tw_for, EINVAL, tw_nonown, EPERM, tw_sig, tw_ready);
	}
#else
	(void)argc; (void)argv;
#endif
	return 0;
}
