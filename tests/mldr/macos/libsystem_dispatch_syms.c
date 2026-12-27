/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone -O2 guest for libdispatch-needed private libSystem symbols. */
#include "mach_guest.h"

extern unsigned long vm_page_size;
extern unsigned char NDR_record[8];
extern int __ulock_wait(u32 op, void *addr, u64 val, u32 timeout);
extern int __ulock_wake(u32 op, void *addr, u64 wake_value);
extern i32 thread_switch(u32 thread_name, i32 option, u32 option_time);
extern int madvise(void *addr, unsigned long len, int advice);
extern int sigsuspend(const u32 *mask);
extern int pthread_sigmask(int how, const u32 *set, u32 *oset);
extern unsigned int sleep(unsigned int seconds);
extern int rand(void);
extern int *__error(void);
extern int getpid(void);
extern int kill(int pid, int sig);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
struct ts { long tv_sec, tv_nsec; };
extern int nanosleep(const struct ts *req, void *rem);

struct tb_info { u32 numer, denom; };
struct mts { u32 tv_sec; i32 tv_nsec; };
extern i32 mach_timebase_info(struct tb_info *info);
extern u64 mach_absolute_time(void);
extern u64 mach_continuous_time(void);
extern u64 clock_gettime_nsec_np(int clk_id);
extern i32 semaphore_create(u32 task, u32 *sem, int policy, int value);
extern i32 semaphore_destroy(u32 task, u32 sem);
extern i32 semaphore_signal(u32 sem);
extern i32 semaphore_wait(u32 sem);
extern i32 semaphore_timedwait(u32 sem, struct mts wait_time);

enum {
	UL_CMP_WAIT = 1, ULF_NO_ERRNO = 0x01000000u,
	SIG_BLOCK = 1, SIG_SETMASK = 3, SIGUSR1 = 30,
	EINTR = 4, ENOENT = 2, EINVAL = 22, ETIMEDOUT = 60,
	CLOCK_REALTIME = 0, CLOCK_MONOTONIC_RAW = 4, CLOCK_MONOTONIC = 6,
	MADV_FREE = 5, PROT_RW = 3, MAP_PRIV_ANON = 0x1002
};

static volatile int got_sig;
static void on_sig(int s) { got_sig = s; }

static void sigtramp(void (*fn)(int), int infostyle, int sig, void *info, void *uctx)
{
	(void)info;
	fn(sig);
	register long x0 __asm__("x0") = (long)uctx, x1 __asm__("x1") = infostyle, x16 __asm__("x16") = 184;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x16) : "memory");
}

struct k_sigaction {
	void (*fn)(int);
	void (*tramp)(void (*)(int), int, int, void *, void *);
	u32 mask;
	int flags;
};

static long raw_sigaction(int sig, const struct k_sigaction *act)
{
	register long x0 __asm__("x0") = sig, x1 __asm__("x1") = (long)act, x2 __asm__("x2") = 0, x16 __asm__("x16") = 46;
	long cf = 0;
	__asm__ volatile("svc #0x80\n\tcset %1, cs" : "+r"(x0), "=r"(cf) : "r"(x1), "r"(x2), "r"(x16) : "memory", "cc");
	return cf ? -x0 : x0;
}

static long raw_fork(void)
{
	register long x0 __asm__("x0") = 0, x1 __asm__("x1") = 0, x16 __asm__("x16") = 2;
	long cf = 0;
	__asm__ volatile("svc #0x80\n\tcset %2, cs" : "+r"(x0), "+r"(x1), "=r"(cf) : "r"(x16) : "memory", "cc");
	if (cf) return -x0;
	return x1 ? 0 : x0;
}

static long raw_wait4(int pid)
{
	for (;;) {
		int status = 0;
		register long x0 __asm__("x0") = pid, x1 __asm__("x1") = (long)&status;
		register long x2 __asm__("x2") = 0, x3 __asm__("x3") = 0, x16 __asm__("x16") = 7;
		long cf = 0;
		__asm__ volatile("svc #0x80\n\tcset %1, cs" : "+r"(x0), "=r"(cf) : "r"(x1), "r"(x2), "r"(x3), "r"(x16) : "memory", "cc");
		if (cf && x0 == EINTR) continue;
		return cf ? -x0 : x0;
	}
}

int main(void)
{
	outn("vm_page_size_ok", vm_page_size == 16384);
	int ndr_ok = NDR_record[0] == 0 && NDR_record[1] == 0 && NDR_record[2] == 0 && NDR_record[3] == 0 &&
		NDR_record[4] == 1 && NDR_record[5] == 0 && NDR_record[6] == 0 && NDR_record[7] == 0;
	outn("ndr_ok", ndr_ok);

	u32 w = 1;
	*__error() = 42;
	outn("ulock_wait_noerrno", __ulock_wait(UL_CMP_WAIT | ULF_NO_ERRNO, &w, 1, 1000) == -ETIMEDOUT && *__error() == 42);
	outn("ulock_wait_errno", __ulock_wait(UL_CMP_WAIT, &w, 1, 1000) == -1 && *__error() == ETIMEDOUT);
	outn("ulock_wait_mismatch", __ulock_wait(UL_CMP_WAIT | ULF_NO_ERRNO, &w, 999, 1000) == 0);
	outn("ulock_wake_noerrno", __ulock_wake(UL_CMP_WAIT | ULF_NO_ERRNO, &w, 0) == -ENOENT);
	outn("ulock_wake_errno", __ulock_wake(UL_CMP_WAIT, &w, 0) == -1 && *__error() == ENOENT);

	outn("thread_switch_kr", thread_switch(0, 0, 0));

	void *pg = mmap(0, 16384, PROT_RW, MAP_PRIV_ANON, -1, 0);
	outn("madvise_ok", pg != (void *)-1 && madvise(pg, 16384, MADV_FREE) == 0);
	outn("madvise_inval", pg != (void *)-1 && madvise(pg, 16384, 9999) == -1 && *__error() == EINVAL);
	if (pg != (void *)-1) munmap(pg, 16384);

	struct k_sigaction sa = { on_sig, sigtramp, 0, 0 };
	u32 blk = 1u << (SIGUSR1 - 1), old = 0, cur = 0, empty = 0;
	*__error() = 42;
	outn("sigmask_block", pthread_sigmask(SIG_BLOCK, &blk, &old) == 0 && *__error() == 42);
	outn("sigmask_bad_how", pthread_sigmask(999, &blk, &cur) == EINVAL && *__error() == 42);
	int sa_ok = raw_sigaction(SIGUSR1, &sa) == 0;
	int k_ok = kill(getpid(), SIGUSR1) == 0;
	int before = got_sig;
	int ss = sigsuspend(&empty);
	outn("sigsuspend_ok", sa_ok && k_ok && before == 0 && ss == -1 && *__error() == EINTR && got_sig == SIGUSR1);
	outn("sigmask_restore", pthread_sigmask(SIG_SETMASK, &old, &cur) == 0 && (cur & blk) != 0);

	int r1 = rand(), r2 = rand(), r3 = rand();
	outn("rand_ok", r1 >= 0 && r2 >= 0 && r3 >= 0 && (r1 != r2 || r2 != r3));
	outn("rand_first", r1);

	struct tb_info tb = { 0, 0 };
	i32 tb_kr = mach_timebase_info(&tb);
	u64 freq = 0;
	__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
	outn("timebase_ok", tb_kr == 0 && tb.numer > 0 && tb.denom > 0 && (u64)tb.numer * freq == (u64)tb.denom * 1000000000ULL);

	u64 a1 = mach_absolute_time(), c1 = mach_continuous_time();
	struct ts nap = { 0, 10000000 };
	nanosleep(&nap, 0);
	u64 a2 = mach_absolute_time(), c2 = mach_continuous_time();
	outn("mach_time_mono", a1 > 0 && c1 > 0 && a2 > a1 && c2 > c1);

	u64 real_ns = clock_gettime_nsec_np(CLOCK_REALTIME);
	u64 mono1 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
	u64 mraw = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
	nanosleep(&nap, 0);
	u64 mono2 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
	u64 badc = clock_gettime_nsec_np(999);
	outn("cgn_real_ok", real_ns > 1700000000ULL * 1000000000ULL);
	outn("cgn_mono_ok", mono1 > 0 && mraw > 0 && mono2 > mono1 && (mono2 - mono1) >= 5000000ULL);
	outn("cgn_inval_ok", badc == 0 && *__error() == EINVAL);

	u64 s0 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
	unsigned int z0 = sleep(0), z1 = sleep(1);
	u64 s1 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
	outn("sleep_ok", z0 == 0 && z1 == 0 && (s1 - s0) >= 900000000ULL);

	int ppid = getpid();
	got_sig = 0;
	long cpid = raw_fork();
	if (cpid == 0) {
		struct ts d = { 0, 100000000 };
		nanosleep(&d, 0);
		kill(ppid, SIGUSR1);
		_exit(0);
	}
	unsigned int rem = (cpid > 0) ? sleep(5) : 0;
	if (cpid > 0) raw_wait4((int)cpid);
	outn("sleep_eintr_ok", cpid > 0 && got_sig == SIGUSR1 && rem >= 1 && rem <= 5);

	u32 task = mach_task_self(), sem = 0, sem2 = 0;
	outn("sem_create_kr", semaphore_create(task, &sem, 0, 1));
	outn("sem_wait_kr", semaphore_wait(sem));
	outn("sem_timedwait_to", semaphore_timedwait(sem, (struct mts){ 0, 5000000 }));
	outn("sem_signal_kr", semaphore_signal(sem));
	outn("sem_timedwait_ok", semaphore_timedwait(sem, (struct mts){ 1, 0 }));
	outn("sem_destroy_kr", semaphore_destroy(task, sem));
	outn("sem_signal_gone", semaphore_signal(sem));
	outn("sem_create_null", semaphore_create(task, 0, 0, 0));
	outn("sem_create_neg", semaphore_create(task, &sem2, 0, -1));

	_exit(0);
	return 0;
}
