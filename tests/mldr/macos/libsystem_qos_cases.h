/* SPDX-License-Identifier: GPL-3.0-only */
/* One case matrix for the host probe and the guest: both must print the same bytes. The includer declares printf, __error,
 * pthread_{create,join,self,setschedparam,mach_thread_np}, pthread_qos_max_parallelism, _pthread_workloop_destroy and struct sched_param,
 * and defines CASES_GUEST when it is the freestanding guest (raw workloop create) instead of the host (libsystem_kernel's). */
#ifndef LIBSYSTEM_QOS_CASES_H
#define LIBSYSTEM_QOS_CASES_H

static int cases_wl_ctl(unsigned long cmd, void *params, unsigned long size)
{
#ifdef CASES_GUEST
	register long x0 __asm__("x0") = (long)cmd, x1 __asm__("x1") = 0, x2 __asm__("x2") = (long)params, x3 __asm__("x3") = (long)size;
	register long x16 __asm__("x16") = 530;
	unsigned long cs;
	__asm__ volatile("svc #0x80\n\tcset %1, cs" : "+r"(x0), "=r"(cs) : "r"(x1), "r"(x2), "r"(x3), "r"(x16) : "memory", "cc");
	if (cs) { *__error() = (int)x0; return -1; }
	return (int)x0;
#else
	extern int __kqueue_workloop_ctl(unsigned long, unsigned long long, void *, unsigned long);
	return __kqueue_workloop_ctl(cmd, 0, params, size);
#endif
}

static volatile int cases_go;
static volatile unsigned long cases_zero;
static void *cases_thread(void *arg)
{
	(void)arg;
	while (!cases_go) { }
	return 0;
}

static void cases_run(void)
{
	static const unsigned qos[] = { 0, 0x05, 0x09, 0x11, 0x15, 0x19, 0x21, 0x01, 0x16, 0x22, 0xff };
	static const unsigned long flags[] = { 0, 1, 2, 3, 4, 8, 0x100 };
	static const unsigned long ids[] = { 0, 1, 0x1234 };
	static const int pols[] = { 0, 1, 2, 3, 4, 5, 99 };
	static const int prs[] = { -1, 0, 1, 31, 37, 47, 63, 64, 97, 127, 128 };
	for (unsigned i = 0; i < sizeof qos / sizeof *qos; i++)
		for (unsigned j = 0; j < sizeof flags / sizeof *flags; j++) {
			*__error() = 0;
			int r = pthread_qos_max_parallelism(qos[i], flags[j]);
			printf("qmp q=%#x f=%#lx r=%d e=%d\n", qos[i], flags[j], r, r < 0 ? *__error() : 0);
		}
	for (unsigned i = 0; i < sizeof ids / sizeof *ids; i++) {
		*__error() = 0;
		int r = _pthread_workloop_destroy(ids[i]);
		printf("wld id=%lu r=%d e=%d\n", ids[i], r, *__error());
	}
	struct { int version, flags; unsigned long long id; int sched_pri, sched_pol, cpu_percent, cpu_refillms; } p = { 32, 1, 0xabc1, 31, 0, 0, 0 };
	*__error() = 0;
	int r = cases_wl_ctl(1, &p, sizeof p);
	printf("wlc r=%d e=%d\n", r, r < 0 ? *__error() : 0);
	for (int i = 0; i < 2; i++) {
		*__error() = 0;
		r = _pthread_workloop_destroy(0xabc1);
		printf("wld id=%lu r=%d e=%d\n", 0xabc1ul, r, *__error());
	}
	pthread_t self = pthread_self();
	for (unsigned i = 0; i < sizeof pols / sizeof *pols; i++)
		for (unsigned j = 0; j < sizeof prs / sizeof *prs; j++) {
			struct sched_param sp = { prs[j] };
			printf("ssp pol=%d pr=%d r=%d\n", pols[i], prs[j], pthread_setschedparam(self, pols[i], &sp));
		}
	pthread_t t;
	cases_go = 0;
	if (pthread_create(&t, 0, cases_thread, 0) == 0) {
		struct sched_param sp = { 31 };
		printf("ssp_other r=%d\n", pthread_setschedparam(t, 1, &sp));
		cases_go = 1;
		pthread_join(t, 0);
	}
	/* a joined thread is gone for every policy */
	for (unsigned i = 0; i < 3; i++)
		for (unsigned j = 0; j < 3; j++) {
			static const int dp[] = { 1, 2, 4 }, dpr[] = { 0, 31, 128 };
			struct sched_param sp = { dpr[j] };
			printf("ssp_dead pol=%d pr=%d r=%d\n", dp[i], dpr[j], pthread_setschedparam(t, dp[i], &sp));
		}
	/* a missing thread is ESRCH even for an invalid policy */
	for (unsigned i = 0; i < 2; i++)
		for (unsigned j = 0; j < 2; j++) {
			static const int bp[] = { 0, 99 }, bpr[] = { 0, 31 };
			struct sched_param sp = { bpr[j] };
			printf("ssp_gone pol=%d pr=%d dead=%d null=%d\n", bp[i], bpr[j], pthread_setschedparam(t, bp[i], &sp), pthread_setschedparam((pthread_t)cases_zero, bp[i], &sp));
		}
	/* a fresh thread is usable as soon as pthread_create returns */
	for (int i = 0; i < 50; i++) {
		struct sched_param sp = { 31 };
		cases_go = 0;
		if (pthread_create(&t, 0, cases_thread, 0)) { printf("ssp_fresh create failed\n"); continue; }
		int r = pthread_setschedparam(t, 1, &sp);
		printf("ssp_fresh r=%d mp=%d\n", r, pthread_mach_thread_np(t) != 0);
		cases_go = 1;
		pthread_join(t, 0);
	}
	struct sched_param sp = { 31 };
	pthread_setschedparam(self, 1, &sp);
}
#endif
