/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// An i386 program that checks signal delivery as POSIX and the macOS manual pages describe it, for i386 code that
// runs in process: handlers that interrupt i386 code and handlers for signals that arrive while the thread is in a
// call into mldr (a named semaphore's sem_wait, which Darling makes through elf_calls), the alternate signal stack
// (also for a stack overflow), SA_RESTART, SA_RESETHAND, nested handlers and sa_mask, the faults (SIGSEGV, SIGFPE,
// SIGILL), sigsetjmp and siglongjmp, sigsuspend and sigpending, the siginfo of kill() and of a child's exit, the
// floating-point state around handlers, and a timer that keeps interrupting a loop of calls into mldr. With "bench" it
// instead measures what a call into mldr costs (sem_post and sem_trywait on a named semaphore, two calls each).
//
// Build (host clang and ld64, Darling's SDK):
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Wall -O1 -o signals32 i386_signals.c
// Run: darling shell /Volumes/SystemRoot/path/to/signals32 [bench]

#include <errno.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <semaphore.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	fflush(stdout); if (!ok_) failures++; } while (0)

static void set_handler(int sig, void (*fn)(int, siginfo_t*, void*), int flags, const sigset_t* mask)
{
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = fn;
	sa.sa_flags = SA_SIGINFO | flags;
	if (mask)
		sa.sa_mask = *mask;
	else
		sigemptyset(&sa.sa_mask);
	if (sigaction(sig, &sa, NULL) != 0) {
		perror("sigaction");
		exit(2);
	}
}

static void set_default(int sig)
{
	signal(sig, SIG_DFL);
}

static uint64_t now_ns(void)
{
	static mach_timebase_info_data_t tb;
	if (tb.denom == 0)
		mach_timebase_info(&tb);
	return mach_absolute_time() * tb.numer / tb.denom;
}

// x87 and SSE work whose result does not depend on when signals come
static long double x87_work(int n)
{
	long double acc = 1.0L;
	for (int i = 1; i <= n; i++)
		acc = acc * 1.000001L + (long double)i / 3.0L;
	return acc;
}

static double sse_work(int n)
{
	volatile double acc = 0.5;
	for (int i = 1; i <= n; i++)
		acc = acc * 0.999 + (double)i * 0.25;
	return acc;
}

// --- a timer that interrupts i386 code

static volatile int g_alarms;
static volatile int g_handler_fpu_bad;

static void on_alarm(int sig, siginfo_t* info, void* uc)
{
	// a handler starts with a clean x87 stack: eight pushes must not overflow it
	static const long double expect = 0;
	long double r = x87_work(50);
	if (r != x87_work(50) || expect != 0 || info == NULL || info->si_signo != SIGALRM || uc == NULL)
		g_handler_fpu_bad++;
	g_alarms++;
}

static void test_timer_in_guest_code(void)
{
	set_handler(SIGALRM, on_alarm, SA_RESTART, NULL);
	const long double x_ref = x87_work(200000);
	const double s_ref = sse_work(200000);
	struct itimerval it = { { 0, 2000 }, { 0, 2000 } };
	g_alarms = 0;
	setitimer(ITIMER_REAL, &it, NULL);
	int rounds = 0, bad = 0;
	uint64_t start = now_ns();
	while (g_alarms < 30 && now_ns() - start < 10000000000ull) {
		if (x87_work(200000) != x_ref || sse_work(200000) != s_ref)
			bad++;
		rounds++;
	}
	struct itimerval off = { { 0, 0 }, { 0, 0 } };
	setitimer(ITIMER_REAL, &off, NULL);
	CHECK(g_alarms >= 30, "a timer interrupts i386 code: %d handler runs in %d rounds", g_alarms, rounds);
	CHECK(bad == 0 && g_handler_fpu_bad == 0, "the x87 and SSE state survives the handlers (%d bad rounds, %d bad "
		"handler runs)", bad, g_handler_fpu_bad);
	set_default(SIGALRM);
}

// --- a signal for a thread that waits in a call into mldr

static sem_t* g_sem;
static volatile pthread_t g_usr1_thread;
static volatile int g_usr1_runs;

static void on_usr1_record(int sig, siginfo_t* info, void* uc)
{
	g_usr1_thread = pthread_self();
	g_usr1_runs++;
}

struct waiter {
	pthread_t self;
	volatile int started;
	int ret, err;
	int handler_seen_at_return;
};

static void* sem_waiter(void* p)
{
	struct waiter* w = p;
	w->self = pthread_self();
	w->started = 1;
	w->ret = sem_wait(g_sem);
	w->err = errno;
	w->handler_seen_at_return = g_usr1_runs;
	return NULL;
}

static void test_signal_in_host_call(void)
{
	sem_unlink("/darling-i386-signals");
	g_sem = sem_open("/darling-i386-signals", O_CREAT | O_EXCL, 0600, 0);
	if (g_sem == SEM_FAILED) {
		CHECK(0, "sem_open: %s", strerror(errno));
		return;
	}
	set_handler(SIGUSR1, on_usr1_record, 0, NULL);
	g_usr1_runs = 0;
	g_usr1_thread = NULL;
	struct waiter w = { 0 };
	pthread_t t;
	pthread_create(&t, NULL, sem_waiter, &w);
	while (!w.started)
		usleep(1000);
	usleep(200000); // in sem_wait by now
	pthread_kill(t, SIGUSR1);
	pthread_join(t, NULL);
	CHECK(g_usr1_runs == 1 && pthread_equal(g_usr1_thread, w.self),
		"a signal for a thread in sem_wait runs its handler on that thread (%d runs)", g_usr1_runs);
	CHECK(w.ret == -1 && w.err == EINTR && w.handler_seen_at_return == 1,
		"sem_wait returns EINTR after the handler ran (ret %d, %s)", w.ret, strerror(w.err));

	// the same, sent to the process while the only thread that does not block it waits there
	// (the waiter starts before this thread blocks the signal: a new thread takes its creator's mask)
	memset(&w, 0, sizeof(w));
	g_usr1_runs = 0;
	pthread_create(&t, NULL, sem_waiter, &w);
	while (!w.started)
		usleep(1000);
	sigset_t block, old;
	sigemptyset(&block);
	sigaddset(&block, SIGUSR1);
	pthread_sigmask(SIG_BLOCK, &block, &old);
	usleep(200000);
	kill(getpid(), SIGUSR1);
	pthread_join(t, NULL);
	CHECK(g_usr1_runs == 1 && pthread_equal(g_usr1_thread, w.self) && w.ret == -1 && w.err == EINTR,
		"a signal for the process goes to the thread in sem_wait that does not block it (%d runs, %s)", g_usr1_runs,
		strerror(w.err));
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	sem_close(g_sem);
	sem_unlink("/darling-i386-signals");
	set_default(SIGUSR1);
}

// --- SA_RESTART for a read in i386 code (a Linux syscall the kernel restarts)

static int g_pipe[2];
static volatile int g_alarm_once;

static void on_alarm_once(int sig, siginfo_t* info, void* uc)
{
	g_alarm_once++;
}

static void* late_writer(void* p)
{
	usleep(400000);
	write(g_pipe[1], "x", 1);
	return NULL;
}

static void test_restart(int restart)
{
	pipe(g_pipe);
	set_handler(SIGALRM, on_alarm_once, restart ? SA_RESTART : 0, NULL);
	g_alarm_once = 0;
	pthread_t t;
	pthread_create(&t, NULL, late_writer, NULL);
	struct itimerval it = { { 0, 0 }, { 0, 100000 } };
	setitimer(ITIMER_REAL, &it, NULL);
	char c = 0;
	ssize_t n = read(g_pipe[0], &c, 1);
	int err = errno;
	pthread_join(t, NULL);
	if (restart)
		CHECK(n == 1 && c == 'x' && g_alarm_once == 1, "with SA_RESTART a read goes on after the handler (%zd)", n);
	else
		CHECK(n == -1 && err == EINTR && g_alarm_once == 1, "without SA_RESTART a read fails with EINTR (%zd, %s)", n,
			strerror(err));
	close(g_pipe[0]);
	close(g_pipe[1]);
	set_default(SIGALRM);
}

// --- the alternate signal stack

static char* g_alt;
static size_t g_alt_size;
static volatile int g_on_alt, g_onstack_flag;

static void on_usr2_alt(int sig, siginfo_t* info, void* uc)
{
	char here;
	g_on_alt = &here > g_alt && &here < g_alt + g_alt_size;
	stack_t cur;
	sigaltstack(NULL, &cur);
	g_onstack_flag = (cur.ss_flags & SS_ONSTACK) != 0;
}

static void test_altstack(void)
{
	g_alt_size = 128 * 1024;
	g_alt = malloc(g_alt_size);
	stack_t ss = { .ss_sp = g_alt, .ss_size = g_alt_size, .ss_flags = 0 }, cur;
	CHECK(sigaltstack(&ss, NULL) == 0, "sigaltstack installs a stack");
	set_handler(SIGUSR2, on_usr2_alt, SA_ONSTACK, NULL);
	raise(SIGUSR2);
	CHECK(g_on_alt && g_onstack_flag, "an SA_ONSTACK handler runs on it and sees SS_ONSTACK (%d %d)", g_on_alt,
		g_onstack_flag);
	sigaltstack(NULL, &cur);
	CHECK(cur.ss_sp == g_alt && cur.ss_size == g_alt_size && !(cur.ss_flags & (SS_ONSTACK | SS_DISABLE)),
		"after the handler it is the same and not in use");
	set_handler(SIGUSR2, on_usr2_alt, 0, NULL);
	raise(SIGUSR2);
	CHECK(!g_on_alt, "a handler without SA_ONSTACK runs on the thread's stack");
	ss.ss_flags = SS_DISABLE;
	sigaltstack(&ss, NULL);
	set_default(SIGUSR2);
}

static sigjmp_buf g_overflow_jmp;
static volatile int g_overflow_sig;
static char* g_ovf_alt;

static void on_overflow(int sig, siginfo_t* info, void* uc)
{
	char here;
	if (&here > g_ovf_alt && &here < g_ovf_alt + 128 * 1024)
		g_overflow_sig = sig;
	else
		g_overflow_sig = -sig;
	siglongjmp(g_overflow_jmp, 1);
}

// runs until the stack overflows, on purpose
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winfinite-recursion"
static int recurse(volatile char* p)
{
	volatile char buf[1024];
	buf[0] = p ? p[0] + 1 : 0;
	return recurse(buf) + buf[1];
}
#pragma clang diagnostic pop

static void* overflow_thread(void* p)
{
	g_ovf_alt = malloc(128 * 1024);
	stack_t ss = { .ss_sp = g_ovf_alt, .ss_size = 128 * 1024, .ss_flags = 0 };
	sigaltstack(&ss, NULL);
	if (sigsetjmp(g_overflow_jmp, 1) == 0)
		recurse(NULL);
	return NULL;
}

static void test_overflow(void)
{
	set_handler(SIGSEGV, on_overflow, SA_ONSTACK, NULL);
	set_handler(SIGBUS, on_overflow, SA_ONSTACK, NULL);
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 512 * 1024);
	pthread_t t;
	g_overflow_sig = 0;
	pthread_create(&t, &attr, overflow_thread, NULL);
	pthread_join(t, NULL);
	CHECK(g_overflow_sig == SIGSEGV || g_overflow_sig == SIGBUS,
		"a stack overflow runs the handler on the alternate stack (signal %d)", g_overflow_sig);
	set_default(SIGSEGV);
	set_default(SIGBUS);
}

// --- nested handlers, sa_mask, SA_NODEFER and SA_RESETHAND

static char g_order[32];
static volatile int g_order_len;

static void on_usr2_mark(int sig, siginfo_t* info, void* uc)
{
	g_order[g_order_len++] = '2';
}

static void on_usr1_nest(int sig, siginfo_t* info, void* uc)
{
	g_order[g_order_len++] = '(';
	raise(SIGUSR2);
	g_order[g_order_len++] = ')';
}

static volatile int g_depth, g_max_depth, g_self_runs;

// raises its own signal until it ran three times
static void on_usr1_self(int sig, siginfo_t* info, void* uc)
{
	g_self_runs++;
	g_depth++;
	if (g_depth > g_max_depth)
		g_max_depth = g_depth;
	if (g_self_runs < 3)
		raise(SIGUSR1);
	g_depth--;
}

static void test_nesting(void)
{
	set_handler(SIGUSR2, on_usr2_mark, 0, NULL);
	set_handler(SIGUSR1, on_usr1_nest, 0, NULL);
	g_order_len = 0;
	raise(SIGUSR1);
	g_order[g_order_len] = 0;
	CHECK(strcmp(g_order, "(2)") == 0, "a signal raised in a handler runs nested in it (%s)", g_order);

	sigset_t m;
	sigemptyset(&m);
	sigaddset(&m, SIGUSR2);
	set_handler(SIGUSR1, on_usr1_nest, 0, &m);
	g_order_len = 0;
	raise(SIGUSR1);
	g_order[g_order_len] = 0;
	CHECK(strcmp(g_order, "()2") == 0, "one in sa_mask waits until the handler returns (%s)", g_order);

	set_handler(SIGUSR1, on_usr1_self, 0, NULL);
	g_depth = g_max_depth = g_self_runs = 0;
	raise(SIGUSR1);
	CHECK(g_max_depth == 1 && g_self_runs == 3, "a handler's own signal waits for it to return (depth %d, %d runs)",
		g_max_depth, g_self_runs);
	set_handler(SIGUSR1, on_usr1_self, SA_NODEFER, NULL);
	g_depth = g_max_depth = g_self_runs = 0;
	raise(SIGUSR1);
	CHECK(g_max_depth == 3, "with SA_NODEFER it nests (depth %d)", g_max_depth);

	set_handler(SIGUSR2, on_usr2_mark, SA_RESETHAND, NULL);
	g_order_len = 0;
	raise(SIGUSR2);
	struct sigaction q;
	sigaction(SIGUSR2, NULL, &q);
	CHECK(g_order_len == 1 && q.sa_handler == SIG_DFL, "SA_RESETHAND resets the action once it ran");
	set_default(SIGUSR1);
	set_default(SIGUSR2);
}

// --- faults

static sigjmp_buf g_fault_jmp;
static volatile int g_fault_sig, g_fault_code;
static void* volatile g_fault_addr;

static void on_fault(int sig, siginfo_t* info, void* uc)
{
	g_fault_sig = sig;
	g_fault_code = info->si_code;
	g_fault_addr = info->si_addr;
	siglongjmp(g_fault_jmp, 1);
}

static volatile int g_zero = 0;

static void test_faults(void)
{
	set_handler(SIGSEGV, on_fault, 0, NULL);
	set_handler(SIGBUS, on_fault, 0, NULL);
	set_handler(SIGFPE, on_fault, 0, NULL);
	set_handler(SIGILL, on_fault, 0, NULL);

	g_fault_sig = 0;
	if (sigsetjmp(g_fault_jmp, 1) == 0)
		*(volatile int*)0x40 = 1;
	CHECK((g_fault_sig == SIGSEGV || g_fault_sig == SIGBUS) && g_fault_addr == (void*)0x40,
		"a write to an unmapped address raises SIGSEGV at that address (%d, %p)", g_fault_sig, g_fault_addr);

	void* ro = mmap(NULL, 4096, PROT_READ, MAP_ANON | MAP_PRIVATE, -1, 0);
	g_fault_sig = 0;
	if (sigsetjmp(g_fault_jmp, 1) == 0)
		*(volatile int*)ro = 1;
	CHECK((g_fault_sig == SIGSEGV || g_fault_sig == SIGBUS) && g_fault_addr == ro,
		"a write to a read-only page raises SIGSEGV or SIGBUS at that address (%d, code %d)", g_fault_sig,
		g_fault_code);
	munmap(ro, 4096);

	g_fault_sig = 0;
	if (sigsetjmp(g_fault_jmp, 1) == 0) {
		volatile int r = 7 / g_zero;
		(void)r;
	}
	CHECK(g_fault_sig == SIGFPE && g_fault_code == FPE_INTDIV, "an integer division by zero raises SIGFPE with "
		"FPE_INTDIV (%d, code %d)", g_fault_sig, g_fault_code);

	g_fault_sig = 0;
	if (sigsetjmp(g_fault_jmp, 1) == 0)
		__asm__ volatile("ud2");
	CHECK(g_fault_sig == SIGILL, "ud2 raises SIGILL (%d, code %d)", g_fault_sig, g_fault_code);

	// a second time through the same handler: the first left it by siglongjmp
	g_fault_sig = 0;
	if (sigsetjmp(g_fault_jmp, 1) == 0)
		*(volatile int*)0x40 = 1;
	CHECK(g_fault_sig == SIGSEGV || g_fault_sig == SIGBUS, "the handler runs again after siglongjmp left it");

	set_default(SIGSEGV);
	set_default(SIGBUS);
	set_default(SIGFPE);
	set_default(SIGILL);
}

// --- sigsetjmp and siglongjmp, sigsuspend, sigpending

static sigjmp_buf g_jmp;

static void on_usr1_jump(int sig, siginfo_t* info, void* uc)
{
	siglongjmp(g_jmp, 1);
}

static int blocked(int sig)
{
	sigset_t cur;
	sigprocmask(SIG_BLOCK, NULL, &cur);
	return sigismember(&cur, sig);
}

static volatile int g_usr1_count;

static void on_usr1_count(int sig, siginfo_t* info, void* uc)
{
	g_usr1_count++;
}

static void test_jumps_and_waits(void)
{
	set_handler(SIGUSR1, on_usr1_jump, 0, NULL);
	int jumped = 0;
	if (sigsetjmp(g_jmp, 1) == 0)
		raise(SIGUSR1);
	else
		jumped = 1;
	CHECK(jumped && !blocked(SIGUSR1), "siglongjmp out of a handler restores the mask sigsetjmp saved");

	if (sigsetjmp(g_jmp, 0) == 0)
		raise(SIGUSR1);
	CHECK(blocked(SIGUSR1), "with savemask 0 the handler's mask stays");
	sigset_t m;
	sigemptyset(&m);
	sigaddset(&m, SIGUSR1);
	sigprocmask(SIG_UNBLOCK, &m, NULL);

	set_handler(SIGUSR1, on_usr1_count, 0, NULL);
	g_usr1_count = 0;
	sigprocmask(SIG_BLOCK, &m, NULL);
	kill(getpid(), SIGUSR1);
	sigset_t pend;
	sigpending(&pend);
	CHECK(sigismember(&pend, SIGUSR1) && g_usr1_count == 0, "a blocked signal is pending");
	sigset_t empty;
	sigemptyset(&empty);
	int r = sigsuspend(&empty);
	CHECK(r == -1 && errno == EINTR && g_usr1_count == 1 && blocked(SIGUSR1),
		"sigsuspend runs the handler, fails with EINTR and puts the mask back");
	sigprocmask(SIG_UNBLOCK, &m, NULL);
	CHECK(g_usr1_count == 1, "the signal ran once");
	set_default(SIGUSR1);
}

// --- siginfo

static volatile pid_t g_si_pid;
static volatile int g_si_code, g_si_status;

static void on_info(int sig, siginfo_t* info, void* uc)
{
	g_si_pid = info->si_pid;
	g_si_code = info->si_code;
	g_si_status = info->si_status;
}

static void test_siginfo(void)
{
	set_handler(SIGUSR2, on_info, 0, NULL);
	g_si_pid = 0;
	kill(getpid(), SIGUSR2);
	// macOS reports si_code 0 here, not SI_USER, and the signal's number in si_status
	CHECK(g_si_pid == getpid() && g_si_code == 0 && g_si_status == SIGUSR2,
		"kill() gives the sender's pid, si_code 0 and the signal in si_status (%d, %d, %d)", (int)g_si_pid, g_si_code,
		g_si_status);
	set_default(SIGUSR2);

	set_handler(SIGCHLD, on_info, 0, NULL);
	g_si_pid = 0;
	pid_t child = fork();
	if (child == 0)
		_exit(3);
	int st;
	for (int i = 0; i < 200 && g_si_pid == 0; i++)
		usleep(10000);
	waitpid(child, &st, 0);
	CHECK(g_si_pid == child && g_si_code == CLD_EXITED && g_si_status == 3,
		"a child's exit gives SIGCHLD with its pid, CLD_EXITED and the status (%d/%d, %d, %d)", (int)g_si_pid,
		(int)child, g_si_code, g_si_status);
	set_default(SIGCHLD);
}

// --- a timer against calls into mldr

static void test_timer_against_calls(void)
{
	sem_unlink("/darling-i386-signals-2");
	sem_t* s = sem_open("/darling-i386-signals-2", O_CREAT | O_EXCL, 0600, 0);
	if (s == SEM_FAILED) {
		CHECK(0, "sem_open: %s", strerror(errno));
		return;
	}
	set_handler(SIGALRM, on_alarm, SA_RESTART, NULL);
	g_alarms = 0;
	g_handler_fpu_bad = 0;
	struct itimerval it = { { 0, 300 }, { 0, 300 } };
	setitimer(ITIMER_REAL, &it, NULL);
	const long double x_ref = x87_work(100);
	int bad = 0, lost = 0;
	for (int i = 0; i < 200000; i++) {
		long double before = x87_work(100);
		sem_post(s);
		if (sem_trywait(s) != 0)
			lost++;
		if (before != x_ref || x87_work(100) != x_ref)
			bad++;
	}
	struct itimerval off = { { 0, 0 }, { 0, 0 } };
	setitimer(ITIMER_REAL, &off, NULL);
	CHECK(g_alarms > 10 && bad == 0 && lost == 0 && g_handler_fpu_bad == 0,
		"a 300 us timer against 400000 calls into mldr: %d handler runs, %d bad, %d lost", g_alarms, bad, lost);
	sem_close(s);
	sem_unlink("/darling-i386-signals-2");
	set_default(SIGALRM);
}

static void bench(void)
{
	sem_unlink("/darling-i386-bench");
	sem_t* s = sem_open("/darling-i386-bench", O_CREAT | O_EXCL, 0600, 0);
	if (s == SEM_FAILED) {
		printf("sem_open: %s\n", strerror(errno));
		exit(1);
	}
	const int n = 500000;
	for (int round = 0; round < 3; round++) {
		uint64_t t0 = now_ns();
		for (int i = 0; i < n; i++) {
			sem_post(s);
			sem_trywait(s);
		}
		uint64_t t1 = now_ns();
		printf("bench: %d sem_post+sem_trywait pairs: %.1f ns per call into mldr\n", n,
			(double)(t1 - t0) / (2.0 * n));
	}
	sem_close(s);
	sem_unlink("/darling-i386-bench");
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc > 1 && strcmp(argv[1], "bench") == 0) {
		bench();
		return 0;
	}
	test_timer_in_guest_code();
	test_signal_in_host_call();
	test_restart(1);
	test_restart(0);
	test_altstack();
	test_overflow();
	test_nesting();
	test_faults();
	test_jumps_and_waits();
	test_siginfo();
	test_timer_against_calls();
	printf("%s: %d failure(s)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
