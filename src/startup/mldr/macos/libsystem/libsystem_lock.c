// SPDX-License-Identifier: GPL-3.0-only
// Word and recursive locks that sleep in the kernel's address wait; syscall numbers from <sys/syscall.h>, codes found by dyld-port/ulock_obs.c.
typedef unsigned long u64;
typedef unsigned int u32;

enum { SYS_ULOCK_WAKE = 516, SYS_ULOCK_WAIT2 = 544 };
enum { UL_COMPARE_AND_WAIT = 1, ULF_WAKE_ALL = 0x100, ULF_NO_ERRNO = 0x1000000 };

static long ulock_call(long num, u32 op, volatile u32 *addr, u64 a, u64 b)
{
	register long x0 __asm__("x0") = (long)(op | ULF_NO_ERRNO), x1 __asm__("x1") = (long)addr, x2 __asm__("x2") = (long)a;
	register long x3 __asm__("x3") = (long)b, x4 __asm__("x4") = 0, x16 __asm__("x16") = num;
	__asm__ volatile("svc #0x80" : "+r"(x0), "+r"(x1) : "r"(x2), "r"(x3), "r"(x4), "r"(x16) : "memory", "cc");
	return x0;
}

void libsystem_wait_word(volatile u32 *w, u32 expect) { ulock_call(SYS_ULOCK_WAIT2, UL_COMPARE_AND_WAIT, w, expect, 0); }
long libsystem_wait_word_ns(volatile u32 *w, u32 expect, u64 timeout_ns) { return ulock_call(SYS_ULOCK_WAIT2, UL_COMPARE_AND_WAIT, w, expect, timeout_ns); }
void libsystem_wake_word(volatile u32 *w, int all) { ulock_call(SYS_ULOCK_WAKE, UL_COMPARE_AND_WAIT | (all ? ULF_WAKE_ALL : 0), w, 0, 0); }

// 0 free, 1 held, 2 held and someone sleeps on it
void libsystem_lock(volatile u32 *w)
{
	u32 c = 0;
	if (__atomic_compare_exchange_n(w, &c, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
	while (__atomic_exchange_n(w, 2, __ATOMIC_ACQUIRE)) libsystem_wait_word(w, 2);
}

void libsystem_unlock(volatile u32 *w)
{
	if (__atomic_exchange_n(w, 0, __ATOMIC_RELEASE) == 2) libsystem_wake_word(w, 0);
}

static u64 self_key(void)
{
	u64 v;
	__asm__ volatile("mrs %0, tpidrro_el0" : "=r"(v));
	return v & ~7ul;
}

struct rlock { u32 word; u32 depth; u64 owner; };

void libsystem_rlock(void *p)
{
	struct rlock *l = p;
	u64 me = self_key();
	if (__atomic_load_n(&l->owner, __ATOMIC_RELAXED) == me) { l->depth++; return; }
	libsystem_lock(&l->word);
	__atomic_store_n(&l->owner, me, __ATOMIC_RELAXED);
	l->depth = 1;
}

void libsystem_runlock(void *p)
{
	struct rlock *l = p;
	if (--l->depth) return;
	__atomic_store_n(&l->owner, 0, __ATOMIC_RELAXED);
	libsystem_unlock(&l->word);
}
