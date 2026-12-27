/* SPDX-License-Identifier: GPL-3.0-only */
/* Verifies pthread_mach_thread_np: non-zero, stable, distinct across 4 live threads, cross-thread lookup, and 300 create/join cycles. */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>

static volatile int ready, release;
static mach_port_t self_ports[4];

static void *worker(void *a)
{
	long id = (long)a;
	mach_port_t p1 = pthread_mach_thread_np(pthread_self());
	mach_port_t p2 = pthread_mach_thread_np(pthread_self());
	self_ports[id] = (p1 && p1 == p2) ? p1 : 0;
	__atomic_add_fetch(&ready, 1, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&release, __ATOMIC_ACQUIRE)) sched_yield();
	return 0;
}

static void *churn_worker(void *a)
{
	(void)a;
	return (void *)(unsigned long)pthread_mach_thread_np(pthread_self());
}

static void *exit_worker(void *a)
{
	(void)a;
	pthread_exit((void *)(unsigned long)pthread_mach_thread_np(pthread_self()));
}

int main(void)
{
	mach_port_t m1 = pthread_mach_thread_np(pthread_self());
	mach_port_t m2 = pthread_mach_thread_np(pthread_self());
	int main_ok = m1 != 0 && m1 == m2;

	pthread_t th[4];
	for (long i = 0; i < 4; i++)
		if (pthread_create(&th[i], 0, worker, (void *)i) != 0) return 2;
	while (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) < 4) sched_yield();

	mach_port_t from_main[4];
	int match_ok = 1;
	for (int i = 0; i < 4; i++) {
		from_main[i] = pthread_mach_thread_np(th[i]);
		if (!self_ports[i] || from_main[i] != self_ports[i]) match_ok = 0;
	}
	mach_port_t all[5] = { m1, self_ports[0], self_ports[1], self_ports[2], self_ports[3] };
	int distinct_ok = 1;
	for (int i = 0; i < 5; i++)
		for (int j = i + 1; j < 5; j++)
			if (!all[i] || all[i] == all[j]) distinct_ok = 0;

	__atomic_store_n(&release, 1, __ATOMIC_RELEASE);
	for (int i = 0; i < 4; i++) pthread_join(th[i], 0);
	int bad_ok = pthread_mach_thread_np((pthread_t)0x1234) == 0 && pthread_mach_thread_np(0) == 0 && pthread_mach_thread_np(th[0]) == 0;

	pthread_t ex;
	void *exv = 0;
	int ex_ok = pthread_create(&ex, 0, exit_worker, 0) == 0 && pthread_join(ex, &exv) == 0 && (unsigned long)exv != 0 && pthread_mach_thread_np(ex) == 0;

	int churn_ok = 1;
	for (int i = 0; i < 300; i++) {
		pthread_t c;
		void *rv = 0;
		if (pthread_create(&c, 0, churn_worker, 0) != 0) { churn_ok = 0; break; }
		pthread_join(c, &rv);
		if ((unsigned long)rv == 0) { churn_ok = 0; break; }
	}
	printf("main %d match %d distinct %d bad %d exit %d churn %d\n", main_ok, match_ok, distinct_ok, bad_ok, ex_ok, churn_ok);
	return (main_ok && match_ok && distinct_ok && bad_ok && ex_ok && churn_ok) ? 0 : 1;
}
