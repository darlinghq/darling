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

// A PowerPC program that runs signal handlers the way Mac OS X on PowerPC does (sigaction(2), sigaltstack(2),
// sigprocmask(2), setitimer(2), pthread_kill(3)): asynchronous signals (kill, raise, timers, a signal sent to another
// thread), the signals that faults of the program raise (SIGSEGV for an access of memory that is not there or does not
// allow it, SIGILL, SIGTRAP for a trap instruction), the siginfo and ucontext a handler gets, the registers that a handler
// changes in its context, the signal masks, the alternate stack and SA_RESTART. Each test is a function; with no argument
// all run, with a name only that one. It prints PASS and exits with 0 when no check failed.
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE
#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define SS(uc) ((uc)->uc_mcontext->__ss)
#define ES(uc) ((uc)->uc_mcontext->__es)

static void on(int sig, void (*handler)(int, siginfo_t*, void*), int flags, sigset_t* mask)
{
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_sigaction = handler;
	act.sa_flags = flags | SA_SIGINFO;
	if (mask != NULL)
		act.sa_mask = *mask;
	else
		sigemptyset(&act.sa_mask);
	if (sigaction(sig, &act, NULL) != 0) {
		failures++;
		printf("FAIL: sigaction(%d) failed: errno %d\n", sig, errno);
	}
}

static void ignore_dfl(int sig)
{
	signal(sig, SIG_DFL);
}

static int blocked(int sig)
{
	sigset_t cur;
	sigprocmask(SIG_BLOCK, NULL, &cur);
	return sigismember(&cur, sig);
}

// ---- raise and kill

static volatile int hits[NSIG];
static volatile int last_signo;

static void count_handler(int sig)
{
	hits[sig]++;
	last_signo = sig;
}

static void test_raise_kill(void)
{
	signal(SIGUSR1, count_handler);
	signal(SIGUSR2, count_handler);
	CHECK(raise(SIGUSR1) == 0, "raise failed");
	// the handler has run when raise returns (single-threaded POSIX rule for a signal the thread sends itself)
	CHECK(hits[SIGUSR1] == 1 && last_signo == SIGUSR1, "raise: handler ran %d times, last signal %d", hits[SIGUSR1], last_signo);
	CHECK(kill(getpid(), SIGUSR2) == 0, "kill failed");
	CHECK(hits[SIGUSR2] == 1 && last_signo == SIGUSR2, "kill: handler ran %d times, last signal %d", hits[SIGUSR2], last_signo);
	raise(SIGUSR1);
	raise(SIGUSR1);
	CHECK(hits[SIGUSR1] == 3, "raise three times: %d", hits[SIGUSR1]);
	// the registers and the stack are what they were
	int a = 1, b = 2, c = 3;
	double d = 1.5;
	raise(SIGUSR1);
	CHECK(a == 1 && b == 2 && c == 3 && d == 1.5, "locals changed");
	ignore_dfl(SIGUSR1);
	ignore_dfl(SIGUSR2);
	// SIG_IGN: no handler, no death
	signal(SIGUSR1, SIG_IGN);
	raise(SIGUSR1);
	CHECK(hits[SIGUSR1] == 4, "ignored signal ran a handler");
	signal(SIGUSR1, SIG_DFL);
}

// ---- siginfo and ucontext

static siginfo_t seen_info;
static int seen_info_valid;
static uintptr_t seen_pc, seen_sp;
static sigset_t seen_mask;
static stack_t seen_stack;
static unsigned int seen_srr1;

static void info_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	seen_info = *info;
	seen_info_valid = info != NULL && uc != NULL;
	seen_pc = SS(uc).__srr0;
	seen_sp = SS(uc).__r1;
	seen_mask = uc->uc_sigmask;
	seen_stack = uc->uc_stack;
	seen_srr1 = SS(uc).__srr1;
	(void) sig;
}

static void test_siginfo(void)
{
	on(SIGUSR1, info_handler, 0, NULL);
	seen_info_valid = 0;
	kill(getpid(), SIGUSR1);
	CHECK(seen_info_valid, "no siginfo or ucontext");
	CHECK(seen_info.si_signo == SIGUSR1, "si_signo %d", seen_info.si_signo);
	CHECK(seen_info.si_pid == getpid(), "si_pid %d, pid %d", seen_info.si_pid, getpid());
	CHECK(seen_info.si_uid == getuid(), "si_uid %u", seen_info.si_uid);
	// the interrupted code: the program counter is in this program's text, the stack pointer on its stack
	int here;
	CHECK(seen_pc != 0 && (seen_pc & 3) == 0, "srr0 0x%lx", (unsigned long) seen_pc);
	CHECK(seen_sp - ((uintptr_t) &here - 0x10000) < 0x20000, "r1 0x%lx, a local at %p",
		(unsigned long) seen_sp, (void*) &here);
	CHECK(sigismember(&seen_mask, SIGUSR1) == 0, "the mask of the context holds the signal, which was not blocked");
	CHECK(blocked(SIGUSR1) == 0, "SIGUSR1 stays blocked after the handler");

	// a signal from sigqueue-like timer: the handler of a timer's signal has no sender
	on(SIGALRM, info_handler, 0, NULL);
	seen_info_valid = 0;
	struct itimerval it = { { 0, 0 }, { 0, 20000 } };
	setitimer(ITIMER_REAL, &it, NULL);
	for (int i = 0; i < 100 && !seen_info_valid; i++)
		usleep(10000);
	CHECK(seen_info_valid && seen_info.si_signo == SIGALRM, "timer signal not delivered with siginfo");
	ignore_dfl(SIGALRM);
	ignore_dfl(SIGUSR1);
}

// ---- masks

static int in_handler_blocked_usr1, in_handler_blocked_usr2, in_handler_blocked_alrm;
static volatile int depth, max_depth;

static void mask_handler(int sig)
{
	in_handler_blocked_usr1 = blocked(SIGUSR1);
	in_handler_blocked_usr2 = blocked(SIGUSR2);
	in_handler_blocked_alrm = blocked(SIGALRM);
	hits[sig]++;
	// the signal is blocked while its handler runs: a signal it raises waits for the handler to return
	if (sig == SIGUSR1 && hits[SIGUSR1] == 1) {
		raise(SIGUSR1);
		CHECK(hits[SIGUSR1] == 1, "a blocked signal ran its handler inside itself");
	}
}

static void nested_handler(int sig)
{
	depth++;
	if (depth > max_depth)
		max_depth = depth;
	hits[sig]++;
	if (hits[sig] == 1)
		raise(sig);
	depth--;
}

static int reset_runs;

static void reset_handler(int sig)
{
	reset_runs++;
	(void) sig;
}

static void test_masks(void)
{
	memset((void*) hits, 0, sizeof(hits));
	sigset_t extra;
	sigemptyset(&extra);
	sigaddset(&extra, SIGUSR2);
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = mask_handler;
	act.sa_mask = extra;
	sigaction(SIGUSR1, &act, NULL);
	signal(SIGUSR2, mask_handler);
	raise(SIGUSR1);
	CHECK(in_handler_blocked_usr1 == 1, "the signal is not blocked in its handler");
	CHECK(in_handler_blocked_usr2 == 1, "sa_mask is not blocked in the handler");
	CHECK(in_handler_blocked_alrm == 0, "another signal is blocked in the handler");
	// the raise inside the handler ran when the handler returned
	CHECK(hits[SIGUSR1] == 2, "the signal raised in its handler did not run after it: %d", hits[SIGUSR1]);
	CHECK(blocked(SIGUSR1) == 0 && blocked(SIGUSR2) == 0, "the mask is not back");

	// a blocked signal waits, is pending, and runs when it is unblocked, before sigprocmask returns
	hits[SIGUSR2] = 0;
	sigset_t set, old, pending;
	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	sigprocmask(SIG_BLOCK, &set, &old);
	raise(SIGUSR2);
	CHECK(hits[SIGUSR2] == 0, "a blocked signal ran");
	sigpending(&pending);
	CHECK(sigismember(&pending, SIGUSR2) == 1, "the blocked signal is not pending");
	sigprocmask(SIG_SETMASK, &old, NULL);
	CHECK(hits[SIGUSR2] == 1, "the unblocked signal did not run before sigprocmask returned");
	sigpending(&pending);
	CHECK(sigismember(&pending, SIGUSR2) == 0, "the signal is still pending");

	// SA_NODEFER: the signal is not blocked in its own handler, so it nests
	memset((void*) hits, 0, sizeof(hits));
	memset(&act, 0, sizeof(act));
	act.sa_handler = nested_handler;
	act.sa_flags = SA_NODEFER;
	sigemptyset(&act.sa_mask);
	sigaction(SIGUSR1, &act, NULL);
	depth = max_depth = 0;
	raise(SIGUSR1);
	CHECK(max_depth == 2, "SA_NODEFER: the handler nested %d deep", max_depth);

	// SA_RESETHAND: the action is the default after the first signal
	memset(&act, 0, sizeof(act));
	act.sa_handler = reset_handler;
	act.sa_flags = SA_RESETHAND;
	sigemptyset(&act.sa_mask);
	sigaction(SIGUSR1, &act, NULL);
	raise(SIGUSR1);
	CHECK(reset_runs == 1, "SA_RESETHAND: the handler ran %d times", reset_runs);
	struct sigaction after;
	sigaction(SIGUSR1, NULL, &after);
	CHECK(after.sa_handler == SIG_DFL, "SA_RESETHAND: the action is %p after the signal", (void*) after.sa_handler);

	// several pending signals run in turn when unblocked
	memset((void*) hits, 0, sizeof(hits));
	signal(SIGUSR1, count_handler);
	signal(SIGUSR2, count_handler);
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	sigaddset(&set, SIGUSR2);
	sigprocmask(SIG_BLOCK, &set, &old);
	raise(SIGUSR1);
	raise(SIGUSR2);
	sigprocmask(SIG_SETMASK, &old, NULL);
	CHECK(hits[SIGUSR1] == 1 && hits[SIGUSR2] == 1, "two pending signals: %d, %d", hits[SIGUSR1], hits[SIGUSR2]);
	ignore_dfl(SIGUSR1);
	ignore_dfl(SIGUSR2);
}

// ---- the context a handler changes

static unsigned int result_reg;
static volatile unsigned int resume_stage;

static void segv_fix_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	void* addr = info->si_addr;
	resume_stage = 1;
	// as Mac OS X reports them, an access that the memory does not allow is a SIGBUS
	CHECK(sig == SIGSEGV || sig == SIGBUS, "signal %d", sig);
	CHECK(info->si_signo == SIGSEGV || info->si_signo == SIGBUS, "si_signo %d", info->si_signo);
	CHECK(ES(uc).__dar == (unsigned int) (uintptr_t) addr, "dar 0x%x, si_addr %p", ES(uc).__dar, addr);
	// let the access go through: the page becomes accessible
	void* page = (void*) ((uintptr_t) addr & ~(uintptr_t) 4095);
	CHECK(mprotect(page, 4096, PROT_READ | PROT_WRITE) == 0, "mprotect in the handler failed: errno %d", errno);
}

static void skip_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	resume_stage++;
	// the faulting instruction is a lwz into r10 in the test: r10 gets a value and the program goes on after it
	SS(uc).__r10 = 0x12345678;
	SS(uc).__srr0 += 4;
	(void) sig;
	(void) info;
}

static sigjmp_buf jump;
static int jumps;

static void jump_handler(int sig, siginfo_t* info, void* context)
{
	jumps++;
	(void) sig;
	(void) info;
	(void) context;
	siglongjmp(jump, jumps);
}

static void test_segv(void)
{
	// an access of a page that does not allow it, which the handler opens up: the instruction runs again
	uint8_t* page = mmap(NULL, 4096, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
	CHECK(page != MAP_FAILED, "mmap failed");
	on(SIGSEGV, segv_fix_handler, 0, NULL);
	on(SIGBUS, segv_fix_handler, 0, NULL);
	resume_stage = 0;
	*(volatile uint32_t*) (page + 8) = 0xcafe;
	CHECK(resume_stage == 1, "the SIGSEGV handler ran %u times", resume_stage);
	CHECK(*(volatile uint32_t*) (page + 8) == 0xcafe, "the store did not happen after the handler");
	// and the handler stays installed, with the signal unblocked again
	CHECK(blocked(SIGSEGV) == 0 && blocked(SIGBUS) == 0, "the signal stays blocked after the handler");
	mprotect(page, 4096, PROT_NONE);
	resume_stage = 0;
	*(volatile uint32_t*) (page + 16) = 7;
	CHECK(resume_stage == 1, "the second fault did not run the handler");
	munmap(page, 4096);

	// an access of memory that is not mapped: SEGV_MAPERR; the handler skips the load and sets its result register
	on(SIGSEGV, skip_handler, 0, NULL);
	resume_stage = 0;
	register unsigned int value __asm__("r10") = 0;
	void* hole = (void*) 0x10;
	__asm__ volatile("lwz r10, 0(%1)" : "=&r"(value) : "b"(hole) : "memory");
	CHECK(resume_stage == 1, "skip: the handler ran %u times", resume_stage);
	CHECK(value == 0x12345678, "the register the handler set reads 0x%x", value);

	// siglongjmp out of the handler, twice: the mask comes back with the jump and the handler stays installed
	on(SIGSEGV, jump_handler, 0, NULL);
	for (int i = 1; i <= 2; i++) {
		int r = sigsetjmp(jump, 1);
		if (r == 0)
			*(volatile uint32_t*) hole = 1;
		CHECK(r == i, "the jump %d returned %d", i, r);
		CHECK(blocked(SIGSEGV) == 0, "SIGSEGV is blocked after the jump");
	}
	CHECK(jumps == 2, "jumps %d", jumps);
	ignore_dfl(SIGSEGV);
	ignore_dfl(SIGBUS);
}

static int fault_code, fault_signo;
static void* fault_addr;
static unsigned int fault_dar;

static void code_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	fault_signo = sig;
	fault_code = info->si_code;
	fault_addr = info->si_addr;
	fault_dar = ES(uc).__dar;
	resume_stage++;
	SS(uc).__srr0 += 4; // the faulting instruction, or the trap instruction, is skipped
}

static void test_fault_codes(void)
{
	// a load of memory that is not mapped
	on(SIGSEGV, code_handler, 0, NULL);
	on(SIGBUS, code_handler, 0, NULL);
	resume_stage = 0;
	unsigned int v;
	void* hole = (void*) 0x20;
	__asm__ volatile("lwz %0, 0(%1)" : "=b"(v) : "b"(hole) : "memory");
	CHECK(resume_stage == 1 && fault_signo == SIGSEGV, "unmapped: signal %d, %u runs", fault_signo, resume_stage);
	CHECK(fault_code == SEGV_MAPERR, "unmapped: si_code %d, not SEGV_MAPERR", fault_code);
	CHECK(fault_addr == hole && fault_dar == 0x20, "unmapped: si_addr %p, dar 0x%x", fault_addr, fault_dar);

	// a store to a page that is mapped but does not allow it
	uint8_t* page = mmap(NULL, 4096, PROT_READ, MAP_ANON | MAP_PRIVATE, -1, 0);
	resume_stage = 0;
	__asm__ volatile("stw %0, 4(%1)" : : "b"(1), "b"(page) : "memory");
	CHECK(resume_stage == 1, "protected: %u runs", resume_stage);
	CHECK(fault_signo == SIGBUS || fault_signo == SIGSEGV, "protected: signal %d", fault_signo);
	CHECK(fault_code != SEGV_MAPERR, "protected: si_code %d", fault_code);
	CHECK(fault_addr == page + 4, "protected: si_addr %p, page %p", fault_addr, (void*) page);
	munmap(page, 4096);
	ignore_dfl(SIGSEGV);
	ignore_dfl(SIGBUS);

	// an illegal instruction
	on(SIGILL, code_handler, 0, NULL);
	resume_stage = 0;
	__asm__ volatile(".long 0");
	CHECK(resume_stage == 1 && fault_signo == SIGILL, "illegal: signal %d, %u runs", fault_signo, resume_stage);
	CHECK(fault_code == ILL_ILLOPC, "illegal: si_code %d", fault_code);
	ignore_dfl(SIGILL);

	// a privileged instruction (mfmsr)
	on(SIGILL, code_handler, 0, NULL);
	resume_stage = 0;
	unsigned int msr;
	__asm__ volatile("mfmsr %0" : "=r"(msr));
	CHECK(resume_stage == 1 && fault_signo == SIGILL, "privileged: signal %d, %u runs", fault_signo, resume_stage);
	CHECK(fault_code == ILL_PRVOPC, "privileged: si_code %d", fault_code);
	ignore_dfl(SIGILL);

	// a trap: the handler goes on after the trap instruction
	on(SIGTRAP, code_handler, 0, NULL);
	resume_stage = 0;
	__asm__ volatile("trap");
	CHECK(resume_stage == 1 && fault_signo == SIGTRAP, "trap: signal %d, %u runs", fault_signo, resume_stage);
	// a conditional trap that does not trap
	resume_stage = 0;
	__asm__ volatile("twi 4, %0, 1" : : "r"(2));
	CHECK(resume_stage == 0, "a trap that is not taken ran the handler");
	// a conditional trap that does
	__asm__ volatile("twi 4, %0, 1" : : "r"(1));
	CHECK(resume_stage == 1, "twi equal did not trap");
	ignore_dfl(SIGTRAP);
}

// A signal that a process sends is not a fault, whatever its number
static void test_sent_fault_signals(void)
{
	static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP };
	for (unsigned i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) {
		memset((void*) hits, 0, sizeof(hits));
		signal(sigs[i], count_handler);
		raise(sigs[i]);
		CHECK(hits[sigs[i]] == 1, "raise(%d) ran the handler %d times", sigs[i], hits[sigs[i]]);
		kill(getpid(), sigs[i]);
		CHECK(hits[sigs[i]] == 2, "kill(%d) ran the handler %d times", sigs[i], hits[sigs[i]]);
		signal(sigs[i], SIG_DFL);
	}
}

// ---- the alternate stack

static uint8_t altstack[65536];
static uintptr_t alt_local;
static int alt_flags_in_handler = -1;

static void alt_handler(int sig)
{
	int local;
	alt_local = (uintptr_t) &local;
	stack_t cur;
	sigaltstack(NULL, &cur);
	alt_flags_in_handler = cur.ss_flags;
	hits[sig]++;
}

static void test_altstack(void)
{
	stack_t ss = { .ss_sp = altstack, .ss_size = sizeof(altstack), .ss_flags = 0 };
	CHECK(sigaltstack(&ss, NULL) == 0, "sigaltstack failed: errno %d", errno);
	stack_t cur;
	sigaltstack(NULL, &cur);
	CHECK(cur.ss_sp == altstack && cur.ss_size == sizeof(altstack) && !(cur.ss_flags & SS_DISABLE), "the stack reads back as %p, %lu, %d",
		cur.ss_sp, (unsigned long) cur.ss_size, cur.ss_flags);

	memset((void*) hits, 0, sizeof(hits));
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = alt_handler;
	act.sa_flags = SA_ONSTACK;
	sigemptyset(&act.sa_mask);
	sigaction(SIGUSR1, &act, NULL);
	raise(SIGUSR1);
	CHECK(hits[SIGUSR1] == 1, "the handler did not run");
	CHECK(alt_local >= (uintptr_t) altstack && alt_local < (uintptr_t) altstack + sizeof(altstack), "the handler ran at %p, not on the alternate stack %p",
		(void*) alt_local, (void*) altstack);
	CHECK(alt_flags_in_handler == SS_ONSTACK, "sigaltstack in the handler reports flags %d", alt_flags_in_handler);
	sigaltstack(NULL, &cur);
	CHECK(cur.ss_flags == 0, "after the handler the flags are %d", cur.ss_flags);

	// without SA_ONSTACK the handler runs on the stack of the program
	act.sa_flags = 0;
	sigaction(SIGUSR1, &act, NULL);
	alt_local = 0;
	raise(SIGUSR1);
	CHECK(alt_local != 0 && (alt_local < (uintptr_t) altstack || alt_local >= (uintptr_t) altstack + sizeof(altstack)), "the handler without SA_ONSTACK ran on the alternate stack");

	// a stack too small, and the same one disabled
	stack_t small = { .ss_sp = altstack, .ss_size = 64, .ss_flags = 0 };
	CHECK(sigaltstack(&small, NULL) == -1 && errno == ENOMEM, "a stack of 64 bytes: errno %d", errno);
	// (the C library refuses a size below MINSIGSTKSZ, whatever the flags)
	stack_t off = { .ss_sp = altstack, .ss_size = sizeof(altstack), .ss_flags = SS_DISABLE };
	CHECK(sigaltstack(&off, NULL) == 0, "disable failed");
	sigaltstack(NULL, &cur);
	CHECK(cur.ss_flags & SS_DISABLE, "not disabled");
	// SA_ONSTACK with no stack runs on the stack of the program
	act.sa_flags = SA_ONSTACK;
	sigaction(SIGUSR1, &act, NULL);
	alt_local = 0;
	raise(SIGUSR1);
	CHECK(alt_local != 0 && (alt_local < (uintptr_t) altstack || alt_local >= (uintptr_t) altstack + sizeof(altstack)), "no alternate stack, but the handler ran on it");
	ignore_dfl(SIGUSR1);
}

// ---- timers, interrupted system calls and SA_RESTART

static volatile int alarm_runs;

static void alarm_handler(int sig)
{
	alarm_runs++;
	(void) sig;
}

static void start_timer(int usec)
{
	struct itimerval it = { { 0, 0 }, { 0, usec } };
	setitimer(ITIMER_REAL, &it, NULL);
}

static int pipe_fds[2];

static void* delayed_writer(void* arg)
{
	usleep((useconds_t) (uintptr_t) arg);
	char c = 'x';
	write(pipe_fds[1], &c, 1);
	return NULL;
}

static void test_timers_and_restart(void)
{
	// SIGALRM interrupts pause(), which returns -1 with EINTR after the handler ran
	alarm_runs = 0;
	signal(SIGALRM, alarm_handler);
	struct timeval t0, t1;
	gettimeofday(&t0, NULL);
	alarm(1);
	int r = pause();
	gettimeofday(&t1, NULL);
	long ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000;
	CHECK(r == -1 && errno == EINTR, "pause returned %d, errno %d", r, errno);
	CHECK(alarm_runs == 1, "the alarm handler ran %d times", alarm_runs);
	CHECK(ms >= 900 && ms < 3000, "alarm(1) took %ld ms", ms);
	CHECK(alarm(0) == 0, "an alarm is still set");

	// a signal during a busy loop that never makes a system call
	alarm_runs = 0;
	start_timer(50000);
	unsigned long spin = 0;
	while (!alarm_runs && spin < 4000000000UL)
		spin++;
	CHECK(alarm_runs == 1, "a signal did not end a loop that makes no system call");

	// read on a pipe, interrupted by a signal; no SA_RESTART: read fails with EINTR
	CHECK(pipe(pipe_fds) == 0, "pipe failed");
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = alarm_handler;
	sigemptyset(&act.sa_mask);
	sigaction(SIGALRM, &act, NULL);
	alarm_runs = 0;
	start_timer(50000);
	char c;
	ssize_t n = read(pipe_fds[0], &c, 1);
	CHECK(n == -1 && errno == EINTR, "read without SA_RESTART returned %ld, errno %d", (long) n, errno);
	CHECK(alarm_runs == 1, "the handler ran %d times", alarm_runs);

	// with SA_RESTART the read goes on after the handler and returns the byte that comes later
	act.sa_flags = SA_RESTART;
	sigaction(SIGALRM, &act, NULL);
	alarm_runs = 0;
	pthread_t writer;
	pthread_create(&writer, NULL, delayed_writer, (void*) 300000);
	start_timer(50000);
	n = read(pipe_fds[0], &c, 1);
	CHECK(n == 1 && c == 'x', "read with SA_RESTART returned %ld (errno %d)", (long) n, errno);
	CHECK(alarm_runs == 1, "SA_RESTART: the handler ran %d times", alarm_runs);
	pthread_join(writer, NULL);

	close(pipe_fds[0]);
	close(pipe_fds[1]);
	ignore_dfl(SIGALRM);
}

static void writing_handler(int sig)
{
	char c = 'h';
	write(pipe_fds[1], &c, 1);
	hits[sig]++;
}

static void test_restart_unblocked_by_handler(void)
{
	pipe(pipe_fds);
	memset((void*) hits, 0, sizeof(hits));
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = writing_handler;
	act.sa_flags = SA_RESTART;
	sigemptyset(&act.sa_mask);
	sigaction(SIGALRM, &act, NULL);
	start_timer(100000);
	char c = 0;
	ssize_t n = read(pipe_fds[0], &c, 1);
	CHECK(n == 1 && c == 'h', "the read that the handler's write ends returned %ld, '%c'", (long) n, c);
	CHECK(hits[SIGALRM] == 1, "the handler ran %d times", hits[SIGALRM]);
	close(pipe_fds[0]);
	close(pipe_fds[1]);
	ignore_dfl(SIGALRM);
}

// ---- sigsuspend and a signal for another thread

static pthread_t handler_thread;
static volatile int handler_thread_valid;

static void who_handler(int sig)
{
	handler_thread = pthread_self();
	handler_thread_valid = 1;
	hits[sig]++;
}

static volatile int thread_ready, thread_stop;
static pthread_t spinner;

static void* spin_thread(void* arg)
{
	(void) arg;
	thread_ready = 1;
	// guest code that makes no system call, which a signal for the thread has to interrupt
	volatile unsigned long x = 0;
	while (!thread_stop)
		x++;
	return (void*) (uintptr_t) x;
}

static void test_threads(void)
{
	memset((void*) hits, 0, sizeof(hits));
	signal(SIGUSR1, who_handler);
	thread_ready = thread_stop = 0;
	handler_thread_valid = 0;
	pthread_create(&spinner, NULL, spin_thread, NULL);
	while (!thread_ready)
		usleep(1000);
	CHECK(pthread_kill(spinner, SIGUSR1) == 0, "pthread_kill failed");
	for (int i = 0; i < 500 && !handler_thread_valid; i++)
		usleep(2000);
	CHECK(handler_thread_valid && pthread_equal(handler_thread, spinner), "the handler did not run on the thread the signal was sent to");
	CHECK(!pthread_equal(handler_thread, pthread_self()), "the handler ran on the main thread");
	CHECK(hits[SIGUSR1] == 1, "the handler ran %d times", hits[SIGUSR1]);

	// a signal sent to the process goes to a thread that does not block it
	sigset_t set, old;
	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	signal(SIGUSR2, who_handler);
	pthread_sigmask(SIG_BLOCK, &set, &old);
	handler_thread_valid = 0;
	// the thread was made before the mask, so it has the signal unblocked
	kill(getpid(), SIGUSR2);
	for (int i = 0; i < 500 && !handler_thread_valid; i++)
		usleep(2000);
	CHECK(handler_thread_valid && pthread_equal(handler_thread, spinner), "the signal for the process did not go to the thread that takes it");
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	thread_stop = 1;
	pthread_join(spinner, NULL);
	ignore_dfl(SIGUSR1);
	ignore_dfl(SIGUSR2);
}

// A signal that becomes deliverable as another handler returns (its mask unblocks it) runs on top of the context the
// returning handler interrupted: that context comes back with all its registers, r3 among them.
static volatile int chained_done;

static void chain_first(int sig)
{
	(void) sig;
	// SIGUSR2 is in this handler's mask: it stays pending until the handler returns
	pthread_kill(pthread_self(), SIGUSR2);
}

static void chain_second(int sig)
{
	(void) sig;
	chained_done = 1;
}

static void* chain_thread(void* arg)
{
	(void) arg;
	unsigned int r3;
	thread_ready = 1;
	// spins with a value in r3, without a system call, until the second handler has run
	__asm__ volatile(
		"lis r3,0x1234\n\t"
		"ori r3,r3,0x5678\n"
		"1:\tlwz r4,0(%1)\n\t"
		"cmpwi r4,0\n\t"
		"beq 1b\n\t"
		"mr %0,r3"
		: "=r" (r3) : "b" (&chained_done) : "r3", "r4", "cr0", "memory");
	return (void*) (uintptr_t) r3;
}

static void test_signal_after_sigreturn(void)
{
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_handler = chain_first;
	sigemptyset(&act.sa_mask);
	sigaddset(&act.sa_mask, SIGUSR2);
	sigaction(SIGUSR1, &act, NULL);
	signal(SIGUSR2, chain_second);
	thread_ready = 0;
	chained_done = 0;
	pthread_t thread;
	pthread_create(&thread, NULL, chain_thread, NULL);
	while (!thread_ready)
		usleep(1000);
	usleep(10000);
	CHECK(pthread_kill(thread, SIGUSR1) == 0, "pthread_kill failed");
	void* r3 = NULL;
	pthread_join(thread, &r3);
	CHECK((uintptr_t) r3 == 0x12345678u, "r3 of the interrupted code is 0x%lx after the handlers, not 0x12345678",
		(unsigned long) (uintptr_t) r3);
	ignore_dfl(SIGUSR1);
	ignore_dfl(SIGUSR2);
}

static void* suspender_signaller(void* arg)
{
	usleep(100000);
	pthread_kill((pthread_t) arg, SIGUSR1);
	return NULL;
}

static void test_sigsuspend(void)
{
	memset((void*) hits, 0, sizeof(hits));
	signal(SIGUSR1, count_handler);
	sigset_t block, old, wait;
	sigemptyset(&block);
	sigaddset(&block, SIGUSR1);
	sigprocmask(SIG_BLOCK, &block, &old);
	pthread_t t;
	pthread_create(&t, NULL, suspender_signaller, (void*) pthread_self());
	sigemptyset(&wait);
	int r = sigsuspend(&wait);
	CHECK(r == -1 && errno == EINTR, "sigsuspend returned %d, errno %d", r, errno);
	CHECK(hits[SIGUSR1] == 1, "the handler ran %d times", hits[SIGUSR1]);
	// the mask of sigsuspend is gone, the caller's is back
	CHECK(blocked(SIGUSR1) == 1, "the mask after sigsuspend does not hold SIGUSR1");
	pthread_join(t, NULL);
	sigprocmask(SIG_SETMASK, &old, NULL);
	ignore_dfl(SIGUSR1);
}

// ---- default actions

static void test_default_action(void)
{
	pid_t pid = fork();
	if (pid == 0) {
		signal(SIGUSR1, SIG_DFL);
		raise(SIGUSR1);
		_exit(0);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGUSR1, "the child with the default action: status 0x%x", status);

	// a fault without a handler ends the program with the signal
	pid = fork();
	if (pid == 0) {
		signal(SIGSEGV, SIG_DFL);
		*(volatile int*) 8 = 1;
		_exit(0);
	}
	waitpid(pid, &status, 0);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV, "the child with an unhandled fault: status 0x%x", status);

	// a fault with its signal blocked ends the program too
	pid = fork();
	if (pid == 0) {
		signal(SIGSEGV, count_handler);
		sigset_t set;
		sigemptyset(&set);
		sigaddset(&set, SIGSEGV);
		sigprocmask(SIG_BLOCK, &set, NULL);
		*(volatile int*) 8 = 1;
		_exit(0);
	}
	waitpid(pid, &status, 0);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV, "the child with the fault blocked: status 0x%x", status);

	// the handler of the parent is the child's
	signal(SIGUSR1, count_handler);
	memset((void*) hits, 0, sizeof(hits));
	pid = fork();
	if (pid == 0) {
		raise(SIGUSR1);
		_exit(hits[SIGUSR1] == 1 ? 0 : 1);
	}
	waitpid(pid, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the child did not run the inherited handler: status 0x%x", status);
	ignore_dfl(SIGUSR1);
}

static void test_child_signal(void)
{
	// SIGCHLD runs its handler when a child ends
	memset((void*) hits, 0, sizeof(hits));
	signal(SIGCHLD, count_handler);
	pid_t pid = fork();
	if (pid == 0)
		_exit(3);
	for (int i = 0; i < 500 && !hits[SIGCHLD]; i++)
		usleep(2000);
	CHECK(hits[SIGCHLD] >= 1, "SIGCHLD did not run its handler");
	int status = 0;
	waitpid(pid, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 3, "the child's status 0x%x", status);
	signal(SIGCHLD, SIG_DFL);
}

static void test_siginfo_chld_fields(void)
{
	// the handler of SIGCHLD gets the child's pid and status
	on(SIGCHLD, info_handler, 0, NULL);
	seen_info_valid = 0;
	pid_t pid = fork();
	if (pid == 0)
		_exit(5);
	for (int i = 0; i < 500 && !seen_info_valid; i++)
		usleep(2000);
	CHECK(seen_info_valid && seen_info.si_signo == SIGCHLD, "no SIGCHLD siginfo");
	CHECK(seen_info.si_pid == pid, "si_pid %d, child %d", seen_info.si_pid, pid);
	waitpid(pid, NULL, 0);
	signal(SIGCHLD, SIG_DFL);
}

// The low-memory window of a classic process (a Linux system call of the emulation layer, sc with the level 1, number in
// r0, backing store in r3 and its size in r4; r3 is 0 afterwards): an access below the first page goes to the window,
// and never to a SIGSEGV handler of the program; an access outside the window still raises the signal
#define LOWMEM_SYSCALL 0x44430000u
#define LOWMEM_WINDOW 0x800u // inside the first page, which no host maps

static int lowmem_register(void* backing, uint32_t length)
{
	register uint32_t r0 __asm__("r0") = LOWMEM_SYSCALL;
	register uint32_t r3 __asm__("r3") = (uint32_t) (uintptr_t) backing;
	register uint32_t r4 __asm__("r4") = length;
	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4)
		: "memory", "cr0", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "ctr", "lr");
	return r3 == 0;
}

static uint32_t load_r10(uintptr_t address)
{
	register unsigned int value __asm__("r10") = 0;
	__asm__ volatile("lwz r10, 0(%1)" : "=&r"(value) : "b"(address) : "memory");
	return value;
}

static void test_lowmem_beside_handler(void)
{
	uint8_t* backing = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	CHECK(backing != MAP_FAILED, "mmap failed");
	memcpy(backing + 0x130, "\x00\xa0\x00\x00", 4); // big-endian 0x00a00000
	on(SIGSEGV, code_handler, 0, NULL);
	on(SIGBUS, code_handler, 0, NULL);
	resume_stage = 0;
	if (!lowmem_register(backing, LOWMEM_WINDOW)) {
		CHECK(0, "the low-memory window was not registered");
		return;
	}
	// loads and stores in the window are carried out, and the handler does not run
	CHECK(load_r10(0x130) == 0x00a00000u, "a load in the window reads the backing store");
	__asm__ volatile("stw %0, 0(%1)" : : "r"(0xcafe0001u), "b"(0x2a8) : "memory");
	CHECK(memcmp(backing + 0x2a8, "\xca\xfe\x00\x01", 4) == 0, "a store in the window reaches the backing store");
	CHECK(resume_stage == 0, "the SIGSEGV handler ran %u times for accesses of the window", resume_stage);
	// the first address after the window is an invalid access: the handler gets it (and skips the load)
	fault_signo = 0;
	fault_addr = NULL;
	load_r10(LOWMEM_WINDOW);
	CHECK(resume_stage == 1, "the handler ran %u times for an access past the window", resume_stage);
	CHECK(fault_signo == SIGSEGV && fault_addr == (void*) LOWMEM_WINDOW && fault_code == SEGV_MAPERR,
		"signal %d, si_addr %p, si_code %d", fault_signo, fault_addr, fault_code);
	// and the window still works after the handler ran
	CHECK(load_r10(0x130) == 0x00a00000u && resume_stage == 1, "the window works after a handled fault");
	// without the window the same access raises the signal
	lowmem_register(NULL, 0);
	load_r10(0x130);
	CHECK(resume_stage == 2, "without a window the access of 0x130 ran the handler %u times", resume_stage - 1);
	ignore_dfl(SIGSEGV);
	ignore_dfl(SIGBUS);
	munmap(backing, 4096);
}

static const struct {
	const char* name;
	void (*fn)(void);
} tests[] = {
	{ "raise_kill", test_raise_kill },
	{ "siginfo", test_siginfo },
	{ "masks", test_masks },
	{ "segv", test_segv },
	{ "fault_codes", test_fault_codes },
	{ "lowmem_beside_handler", test_lowmem_beside_handler },
	{ "sent_fault_signals", test_sent_fault_signals },
	{ "altstack", test_altstack },
	{ "timers_and_restart", test_timers_and_restart },
	{ "restart_unblocked_by_handler", test_restart_unblocked_by_handler },
	{ "threads", test_threads },
	{ "signal_after_sigreturn", test_signal_after_sigreturn },
	{ "sigsuspend", test_sigsuspend },
	{ "default_action", test_default_action },
	{ "child_signal", test_child_signal },
	{ "siginfo_chld_fields", test_siginfo_chld_fields },
};

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
		if (argc > 1 && strcmp(argv[1], tests[i].name) != 0)
			continue;
		int before = failures;
		printf("%s\n", tests[i].name);
		tests[i].fn();
		if (failures != before)
			printf("%s: FAILED\n", tests[i].name);
	}
	if (failures) {
		printf("FAIL, %d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
