/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Linux AArch64 futex(2) as Darling's libsystem_kernel uses it: FUTEX_WAIT and FUTEX_WAKE, and the bit-set forms
// FUTEX_WAIT_BITSET (an absolute deadline on CLOCK_MONOTONIC, or on CLOCK_REALTIME with FUTEX_CLOCK_REALTIME) and
// FUTEX_WAKE_BITSET, private and shared, with the errors futex(2) documents. A freestanding static program: it uses
// Linux system calls only (x8 and svc #0) and exits with the number of the first failed check, or 0 after printing
// PASS.

typedef unsigned long u64;
typedef unsigned int u32;

static long sc(long n, long a, long b, long c, long d, long e, long f)
{
	register long x8 __asm__("x8") = n;
	register long x0 __asm__("x0") = a;
	register long x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e;
	register long x5 __asm__("x5") = f;
	__asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5) : "memory");
	return x0;
}

enum { NR_write = 64, NR_futex = 98, NR_setitimer = 103, NR_clock_gettime = 113, NR_exit_group = 94, NR_rt_sigaction = 134 };
enum { EINTR = 4, EAGAIN = 11, EINVAL = 22, ENOSYS = 38, ETIMEDOUT = 110 };
enum {
	FUTEX_WAIT = 0, FUTEX_WAKE = 1, FUTEX_WAIT_BITSET = 9, FUTEX_WAKE_BITSET = 10,
	FUTEX_PRIVATE_FLAG = 128, FUTEX_CLOCK_REALTIME = 256,
};
enum { CLOCK_REALTIME = 0, CLOCK_MONOTONIC = 1 };
#define MATCH_ANY 0xffffffffL

struct ts {
	long sec;
	long nsec;
};

static int failed;

static void say(const char* s)
{
	unsigned long n = 0;
	while (s[n])
		n++;
	sc(NR_write, 1, (long)s, (long)n, 0, 0, 0);
}

#define CHECK(n, cond) do { if (!failed && !(cond)) failed = (n); } while (0)

static long ns_of(struct ts t)
{
	return t.sec * 1000000000L + t.nsec;
}

static struct ts now(int clock)
{
	struct ts t = {0, 0};
	sc(NR_clock_gettime, clock, (long)&t, 0, 0, 0, 0);
	return t;
}

static struct ts later(int clock, long ns)
{
	struct ts t = now(clock);
	t.nsec += ns;
	t.sec += t.nsec / 1000000000L;
	t.nsec %= 1000000000L;
	return t;
}

static long futex(volatile u32* word, long op, long value, const struct ts* timeout, long bitset)
{
	return sc(NR_futex, (long)word, op, value, (long)timeout, 0, bitset);
}

// A wait that times out at an absolute deadline 40 ms away, on clock: ETIMEDOUT, not before the deadline, and
// not seconds after it.
static int bitset_wait_times_out(long flags, int clock)
{
	static volatile u32 word;
	const struct ts start = now(CLOCK_MONOTONIC);
	const struct ts deadline = later(clock, 40000000L);
	if (futex(&word, FUTEX_WAIT_BITSET | flags, 0, &deadline, MATCH_ANY) != -ETIMEDOUT)
		return 0;
	const long waited = ns_of(now(CLOCK_MONOTONIC)) - ns_of(start);
	return waited >= 30000000L && waited < 5000000000L;
}

static volatile u32 alarm_word;
static volatile int alarms;

static void on_alarm(int signum)
{
	(void)signum;
	alarms++;
	alarm_word = 1;
}

// A wait on alarm_word during which on_alarm, a handler with SA_RESTART, runs
static long wait_with_alarm(long op, const struct ts* timeout)
{
	const struct { void (*handler)(int); u32 flags, pad; u64 restorer, mask; } action = { on_alarm, 0x10000000, 0, 0, 0 };
	const struct { long interval[2], value[2]; } timer = { { 0, 0 }, { 0, 100000 } };
	alarm_word = 0;
	alarms = 0;
	sc(NR_rt_sigaction, 14 /* SIGALRM */, (long)&action, 0, 8, 0, 0);
	sc(NR_setitimer, 0 /* ITIMER_REAL */, (long)&timer, 0, 0, 0, 0);
	const long result = futex(&alarm_word, op | FUTEX_PRIVATE_FLAG, 0, timeout, MATCH_ANY);
	return alarms == 1 ? result : 0;
}

__attribute__((noreturn)) void _start(void)
{
	static volatile u32 word;

	// FUTEX_WAIT_BITSET compares the word first: a changed word gives EAGAIN at once
	word = 1;
	CHECK(1, futex(&word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG, 0, 0, MATCH_ANY) == -EAGAIN);
	CHECK(2, futex(&word, FUTEX_WAIT_BITSET, 0, 0, MATCH_ANY) == -EAGAIN);
	word = 0;

	// an absolute deadline, on either clock, private and shared
	CHECK(3, bitset_wait_times_out(FUTEX_PRIVATE_FLAG, CLOCK_MONOTONIC));
	CHECK(4, bitset_wait_times_out(0, CLOCK_MONOTONIC));
	CHECK(5, bitset_wait_times_out(FUTEX_PRIVATE_FLAG | FUTEX_CLOCK_REALTIME, CLOCK_REALTIME));

	// a deadline that has passed times out at once
	const struct ts past = {0, 1};
	CHECK(6, futex(&word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG, 0, &past, MATCH_ANY) == -ETIMEDOUT);

	// an empty bit set and a malformed timeout are invalid
	CHECK(7, futex(&word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG, 0, 0, 0) == -EINVAL);
	const struct ts bad = {0, 1000000000L};
	CHECK(8, futex(&word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG, 0, &bad, MATCH_ANY) == -EINVAL);

	// wakes: nobody waits, so none are woken; an empty bit set is invalid; only waits take FUTEX_CLOCK_REALTIME
	CHECK(9, futex(&word, FUTEX_WAKE_BITSET | FUTEX_PRIVATE_FLAG, 1, 0, MATCH_ANY) == 0);
	CHECK(10, futex(&word, FUTEX_WAKE_BITSET, 1, 0, 1) == 0);
	CHECK(11, futex(&word, FUTEX_WAKE_BITSET | FUTEX_PRIVATE_FLAG, 1, 0, 0) == -EINVAL);
	CHECK(12, futex(&word, FUTEX_WAKE | FUTEX_PRIVATE_FLAG | FUTEX_CLOCK_REALTIME, 1, 0, 0) == -ENOSYS);
	CHECK(13, futex(&word, FUTEX_WAKE | FUTEX_PRIVATE_FLAG, 1, 0, 0) == 0);

	// FUTEX_WAIT keeps its relative timeout
	const struct ts start = now(CLOCK_MONOTONIC);
	const struct ts relative = {0, 30000000L};
	CHECK(14, futex(&word, FUTEX_WAIT | FUTEX_PRIVATE_FLAG, 0, &relative, 0) == -ETIMEDOUT);
	const long waited = ns_of(now(CLOCK_MONOTONIC)) - ns_of(start);
	CHECK(15, waited >= 20000000L && waited < 5000000000L);

	// A handler ends a wait with a timeout, also with SA_RESTART. Without one the wait starts again, and finds the
	// word changed.
	const struct ts ten_seconds = {10, 0}, deadline = later(CLOCK_MONOTONIC, 0);
	const struct ts far = {deadline.sec + 10, deadline.nsec};
	CHECK(16, wait_with_alarm(FUTEX_WAIT, &ten_seconds) == -EINTR);
	CHECK(17, wait_with_alarm(FUTEX_WAIT_BITSET, &far) == -EINTR);
	CHECK(18, wait_with_alarm(FUTEX_WAIT, 0) == -EAGAIN);

	if (!failed)
		say("PASS\n");
	sc(NR_exit_group, failed, 0, 0, 0, 0, 0);
	__builtin_unreachable();
}
