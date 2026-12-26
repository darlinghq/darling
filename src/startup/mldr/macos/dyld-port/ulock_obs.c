/* SPDX-License-Identifier: GPL-3.0-only */
/* Black-box derivation of the kernel address-wait calls: the syscall numbers come from the public <sys/syscall.h>; the operation codes are
 * found by calling the syscalls from this probe and watching what they do (block, return, wake). Nothing of Apple's code is read. */
#include <pthread.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

static long sc(long num, unsigned op, volatile unsigned *addr, unsigned long a, unsigned long b, int *carry)
{
	register long x0 __asm__("x0") = (long)op, x1 __asm__("x1") = (long)addr, x2 __asm__("x2") = (long)a, x3 __asm__("x3") = (long)b;
	register long x4 __asm__("x4") = 0, x16 __asm__("x16") = num;
	unsigned long c;
	__asm__ volatile("svc #0x80\n\tcset %2, cs" : "+r"(x0), "+r"(x1), "=&r"(c) : "r"(x2), "r"(x3), "r"(x4), "r"(x16) : "memory", "cc");
	*carry = (int)c;
	return x0;
}

static volatile unsigned word;
static volatile int woke, started;
static unsigned wait_op;
static void *waiter(void *a)
{
	int c;
	(void)a;
	__atomic_add_fetch(&started, 1, __ATOMIC_SEQ_CST);
	sc(SYS_ulock_wait2, wait_op, &word, 1, 0, &c);
	__atomic_add_fetch(&woke, 1, __ATOMIC_SEQ_CST);
	return 0;
}
static void nap(void) { usleep(60000); }

int main(void)
{
	int c;
	unsigned noerr = 0, all = 0, op = 0;
	word = 1;
	/* the flag that turns an error into a negative return without the carry flag: wake with no waiter fails with ENOENT (2) */
	for (int bit = 8; bit < 32 && !noerr; bit++) {
		long r = sc(SYS_ulock_wake, 1u | 1u << bit, &word, 0, 0, &c);
		if (!c && r == -2) noerr = 1u << bit;
	}
	/* the lowest operation that blocks while the word holds the value, returns at once when it does not, and is released by a wake of the same code */
	for (unsigned o = 1; o < 8 && !op; o++) {
		pthread_t t;
		word = 1; woke = started = 0; wait_op = o | noerr;
		sc(SYS_ulock_wait2, wait_op, &word, 2, 0, &c); /* a mismatched value must return at once, not block */
		pthread_create(&t, 0, waiter, 0);
		while (!started) {}
		nap();
		int blocked = !woke;
		long w = sc(SYS_ulock_wake, o | noerr, &word, 0, 0, &c);
		nap();
		if (blocked && w == 0 && woke == 1) op = o;
		else sc(SYS_ulock_wake, o | noerr, &word, 0, 0, &c);
		pthread_join(t, 0);
	}
	/* the flag that makes a wake release every waiter, not one */
	for (int bit = 8; bit < 32 && !all; bit++) {
		if (1u << bit == noerr) continue;
		pthread_t t[2];
		word = 1; woke = started = 0; wait_op = op | noerr;
		pthread_create(&t[0], 0, waiter, 0); pthread_create(&t[1], 0, waiter, 0);
		while (started < 2) {}
		nap();
		sc(SYS_ulock_wake, op | noerr | 1u << bit, &word, 0, 0, &c);
		nap();
		if (woke == 2) all = 1u << bit;
		while (woke < 2) { sc(SYS_ulock_wake, op | noerr | all, &word, 0, 0, &c); sc(SYS_ulock_wake, op | noerr, &word, 0, 0, &c); }
		pthread_join(t[0], 0); pthread_join(t[1], 0);
	}
	printf("wait syscall=%d wake syscall=%d\nwait op=%u\nno-errno flag=0x%x\nwake-all flag=0x%x\n", SYS_ulock_wait2, SYS_ulock_wake, op, noerr, all);
	return 0;
}
