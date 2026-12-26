/* SPDX-License-Identifier: GPL-3.0-only */
/* Tests pthread_rwlock_* on the private libSystem: exclusion, torn-pair invariants, trylock, destroy, foreign init and writer progress. */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <time.h>

enum { ITERS = 200000 };
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static volatile unsigned long pair_a, pair_b;
static volatile int writers_active, writers_max, torn_seen, writer_overlap;

static void *reader(void *a)
{
	(void)a;
	for (int i = 0; i < ITERS; i++) {
		pthread_rwlock_rdlock(&rw);
		unsigned long b = pair_b;
		unsigned long x = pair_a;
		if (x != b) __atomic_store_n(&torn_seen, 1, __ATOMIC_RELAXED);
		pthread_rwlock_unlock(&rw);
	}
	return 0;
}

static void *writer(void *a)
{
	unsigned long base = (unsigned long)(long)a * 1000000UL;
	for (int i = 1; i <= ITERS; i++) {
		pthread_rwlock_wrlock(&rw);
		int act = __atomic_add_fetch(&writers_active, 1, __ATOMIC_SEQ_CST);
		if (act > 1) __atomic_store_n(&writer_overlap, 1, __ATOMIC_RELAXED);
		int prev = __atomic_load_n(&writers_max, __ATOMIC_RELAXED);
		while (act > prev && !__atomic_compare_exchange_n(&writers_max, &prev, act, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
		unsigned long v = base + (unsigned long)i;
		pair_a = v;
		__asm__ volatile("" ::: "memory");
		pair_b = v;
		__atomic_sub_fetch(&writers_active, 1, __ATOMIC_SEQ_CST);
		pthread_rwlock_unlock(&rw);
	}
	return 0;
}

static pthread_rwlock_t prw = PTHREAD_RWLOCK_INITIALIZER;
static volatile int p_started, p_writer_done;
static void nap_ms(long ms) { struct timespec ts = { 0, ms * 1000000L }; nanosleep(&ts, 0); }

static void *prog_reader(void *a)
{
	long id = (long)a;
	nap_ms(id * 4);
	for (int round = 0; round < 30 && !__atomic_load_n(&p_writer_done, __ATOMIC_ACQUIRE); round++) {
		pthread_rwlock_rdlock(&prw);
		if (id == 0 && round == 0) __atomic_store_n(&p_started, 1, __ATOMIC_RELEASE);
		nap_ms(20);
		pthread_rwlock_unlock(&prw);
		sched_yield();
	}
	return 0;
}

static void *prog_writer(void *a)
{
	(void)a;
	while (!__atomic_load_n(&p_started, __ATOMIC_ACQUIRE)) sched_yield();
	nap_ms(14);
	pthread_rwlock_wrlock(&prw);
	__atomic_store_n(&p_writer_done, 1, __ATOMIC_RELEASE);
	pthread_rwlock_unlock(&prw);
	return 0;
}

static int non_owner_un, wait_tryrd, wait_des;
static void *non_owner_unlock(void *a) { non_owner_un = pthread_rwlock_unlock((pthread_rwlock_t *)a); return 0; }
static pthread_rwlock_t wrw = PTHREAD_RWLOCK_INITIALIZER;
static volatile int wrw_trying;
static void *wait_writer(void *a)
{
	(void)a;
	__atomic_store_n(&wrw_trying, 1, __ATOMIC_RELEASE);
	pthread_rwlock_wrlock(&wrw);
	pthread_rwlock_unlock(&wrw);
	return 0;
}

int main(void)
{
	pthread_rwlock_t lr;
	pthread_rwlock_init(&lr, 0);
	int r_rd = pthread_rwlock_tryrdlock(&lr);
	int r_wr_under_rd = pthread_rwlock_trywrlock(&lr);
	int r_des_rd = pthread_rwlock_destroy(&lr);
	int r_un_rd = pthread_rwlock_unlock(&lr);
	int r_wr = pthread_rwlock_trywrlock(&lr);
	int r_rd_under_wr = pthread_rwlock_tryrdlock(&lr);
	int r_wr_under_wr = pthread_rwlock_trywrlock(&lr);
	int r_des_wr = pthread_rwlock_destroy(&lr);
	pthread_t no;
	pthread_create(&no, 0, non_owner_unlock, &lr);
	pthread_join(no, 0);
	int r_un_wr = pthread_rwlock_unlock(&lr);
	int r_un_free = pthread_rwlock_unlock(&lr);
	int r_des_free = pthread_rwlock_destroy(&lr);
	pthread_rwlock_rdlock(&wrw);
	pthread_t ww;
	pthread_create(&ww, 0, wait_writer, 0);
	while (!__atomic_load_n(&wrw_trying, __ATOMIC_ACQUIRE)) sched_yield();
	nap_ms(20);
	wait_tryrd = pthread_rwlock_tryrdlock(&wrw);
	wait_des = pthread_rwlock_destroy(&wrw);
	pthread_rwlock_unlock(&wrw);
	pthread_join(ww, 0);
	printf("single: rd %d wr_under_rd %d des_rd %d un_rd %d wr %d rd_under_wr %d wr_under_wr %d des_wr %d no_un %d un_wr %d un_free %d des_free %d wait_tryrd %d wait_des %d\n",
	       r_rd, r_wr_under_rd, r_des_rd, r_un_rd, r_wr, r_rd_under_wr, r_wr_under_wr, r_des_wr, non_owner_un, r_un_wr, r_un_free, r_des_free, wait_tryrd, wait_des);

	pthread_rwlock_t fr = PTHREAD_RWLOCK_INITIALIZER;
	*(volatile unsigned *)&fr = 0x2DA8B3B4u;
	printf("foreign: %d %d %d %d %d %d (EINVAL %d)\n",
	       pthread_rwlock_destroy(&fr), pthread_rwlock_rdlock(&fr), pthread_rwlock_tryrdlock(&fr),
	       pthread_rwlock_wrlock(&fr), pthread_rwlock_trywrlock(&fr), pthread_rwlock_unlock(&fr), EINVAL);

	pthread_t rd[4], wr[2];
	for (int i = 0; i < 4; i++) pthread_create(&rd[i], 0, reader, 0);
	for (int i = 0; i < 2; i++) pthread_create(&wr[i], 0, writer, (void *)(long)(i + 1));
	for (int i = 0; i < 4; i++) pthread_join(rd[i], 0);
	for (int i = 0; i < 2; i++) pthread_join(wr[i], 0);
	printf("stress: torn %d overlap %d max_writers %d\n", torn_seen, writer_overlap, writers_max);

	pthread_t pr[4], pw;
	for (int i = 0; i < 4; i++) pthread_create(&pr[i], 0, prog_reader, (void *)(long)i);
	pthread_create(&pw, 0, prog_writer, 0);
	for (int i = 0; i < 4; i++) pthread_join(pr[i], 0);
	int waited = __atomic_load_n(&p_writer_done, __ATOMIC_ACQUIRE);
	/* Keep the test bounded even if a reader-preferring mutation starved the writer. */
	if (!waited) { printf("progress: STARVED\n"); return 3; }
	pthread_join(pw, 0);
	printf("progress: ok %d\n", waited);
	return (torn_seen || writer_overlap || writers_max != 1) ? 2 : 0;
}
