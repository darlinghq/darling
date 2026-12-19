/* SPDX-License-Identifier: GPL-3.0-only */
/* Condition variables, once and thread-specific keys; same source for the host and the private libSystem. */
#include <pthread.h>
#include <stdio.h>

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
static void *try_other(void *a) { (void)a; int r = pthread_mutex_trylock(&rmu); if (!r) pthread_mutex_unlock(&rmu); return (void *)(long)r; }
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
	pthread_key_t ka, kb;
	static char xx;
	pthread_key_create(&ka, 0);
	pthread_setspecific(ka, &xx);
	pthread_key_delete(ka);
	pthread_key_create(&kb, 0);
	printf("a key created after a delete starts empty: %s\n", pthread_getspecific(kb) ? "NO" : "yes");
#ifdef GUEST
	if (argc > 1 && argv[1][0] == 'o') { /* ours only: the host releases one level, and the signaller would wait for ever */
	pthread_mutexattr_t ma;
	pthread_mutexattr_init(&ma);
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&rmu, &ma);
	pthread_mutex_lock(&rmu); pthread_mutex_lock(&rmu);
	pthread_create(&k, 0, rsignal, 0);
	while (!rflag) pthread_cond_wait(&rcv, &rmu);
	int u1 = pthread_mutex_unlock(&rmu);
	pthread_create(&p, 0, try_other, 0); /* still held once: another thread must not get it */
	pthread_join(p, &r);
	int u2 = pthread_mutex_unlock(&rmu);
	pthread_join(k, 0);
	printf("cond wait on a mutex held twice: %d (unlocks %d %d, trylock elsewhere in between %ld)\n", rflag, u1, u2, (long)r);
		return 0;
	}
#else
	(void)argc; (void)argv;
#endif
	printf("destructors ran %d times, order %.*s\n", norder, norder, order);
	return 0;
}
