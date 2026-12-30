/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// i386 code in compatibility mode inside this 64-bit process, through mldr's x86_64 backend (emu/emu_compat32.h),
// without Darling: the guest functions of emu_compat32_guest.S make Linux i386 syscalls with int $0x80 and call back
// into 64-bit code through the backend's stubs. Covers what darlinghq/darling#3047 (section 3.9, stage 0) asks to
// establish on a stock kernel: the far transfers both ways, int $0x80 write/mmap (below 4 GiB), set_thread_area with
// %gs (the guest's, as on macOS) next to the backend's %fs, the C library's FS base across the switch (with and
// without FSGSBASE), nested calls, an x87 result,
// signals (an ia32 handler the kernel delivers, and a 64-bit handler that redirects to a 32-bit one and comes back
// through a routed sigreturn), threads, fork and execve.
//
// Exits 77 (skipped) when the kernel runs no 32-bit syscalls (ia32_emulation=off).

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#include "emu/emu_compat32.h"
#include "emu/emu_compat32_internal.h"
#include "emu/emu_host_call.h"
#include "emu/emu_guest_alloc32.h"

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fflush(stdout);
	if (!ok)
		failures++;
}

#define G32(sym) ((uint32_t)(uintptr_t)&(sym))
extern char g32_add[], g32_write[], g32_mmap[], g32_munmap[], g32_tsd_call[], g32_fs_base[], g32_call1[];
extern char g32_call_double[], g32_loop_calls[], g32_fork_exit[], g32_fork_exec[], g32_fork64[];
extern char g32_native_signal[], g32_spin[], g32_install[], g32_info_handler[], g32_routed_signal[];
extern char g32_deferred_signal[], g32_routed_mask[], g32_sigmask[], g32_escape[];
extern char g32_framed_call[], g32_framed_call_ret[], g32_frame_record[];
extern volatile uint32_t g32_flag;

// What the stubs call: the numbers the test's dispatcher answers.
enum {
	NR_ECHO = 1,    // arg + 1, using the C library's thread-local state on the way
	NR_NEST,        // g32_add(arg, 100) in guest code, from inside this call
	NR_DOUBLE,      // 2.5 in ST(0)
	NR_BLOCK,       // whether the thread block is the thread's own; the counter of calls
	NR_FORK,        // fork() in 64-bit code
	NR_SIGSYS,      // rt_sigaction, rt_sigprocmask or sigaltstack, as libsystem_kernel routes them
	NR_RAISE,       // SIGUSR2 to the calling thread, from 64-bit code: whether it is still pending on return
	NR_ESCAPE,      // calls g32_jump_out in guest code, which never returns here
	NR_DEPTH,       // the callbacks and calls the thread's block records, and whether its host stack is reset
	NR_FRAMES,      // calls g32_frame_record(arg) in guest code, from inside this call
	NR_COUNT
};

static uint8_t* g_stubs;
#define STUB(nr) ((uint32_t)(uintptr_t)(g_stubs + (nr) * EMU_COMPAT32_STUB_SIZE))

static __thread void* t_expected_block;
static int g_block_mismatches;

static uint64_t g_escape_host_rsp;

static uint32_t arg0(const struct emu_i386_state* st)
{
	return *(const uint32_t*)(uintptr_t)(st->esp + 4);
}

static long dispatch(struct emu_i386_state* st)
{
	switch (st->eax) {
	case NR_ECHO: {
		// stack protector, errno, stdio and a thread-local: all need the C library's FS base
		char buf[32];
		errno = 0;
		snprintf(buf, sizeof(buf), "%u", arg0(st));
		st->eax = (uint32_t)strtoul(buf, NULL, 10) + 1 + (errno != 0 ? 1000 : 0);
		break;
	}
	case NR_NEST: {
		const uint32_t args[2] = { arg0(st), 100 };
		st->eax = emu_compat32_call(G32(g32_add), args, 2, dispatch) + 1;
		break;
	}
	case NR_DOUBLE: {
		const double d = 2.5;
		memcpy(&st->fpu_ret_bits, &d, sizeof(d));
		st->ret_flags = EMU_I386_RET_X87_F64;
		st->eax = 0;
		break;
	}
	case NR_BLOCK:
		if (emu_compat32_current_block() != t_expected_block)
			__atomic_fetch_add(&g_block_mismatches, 1, __ATOMIC_RELAXED);
		st->eax = arg0(st);
		break;
	case NR_FORK:
		st->eax = (uint32_t)fork();
		break;
	case NR_SIGSYS: {
		const uint32_t* a = (const uint32_t*)(uintptr_t)(st->esp + 4);
		st->eax = (uint32_t)emu_compat32_signal_syscall(a[0], a[1], a[2], a[3], a[4]);
		break;
	}
	case NR_RAISE: {
		syscall(SYS_tgkill, getpid(), (pid_t)syscall(SYS_gettid), SIGUSR2);
		sigset_t pending;
		sigpending(&pending);
		st->eax = sigismember(&pending, SIGUSR2) == 1 ? 1 : 0;
		break;
	}
	case NR_ESCAPE: {
		g_escape_host_rsp = ((struct emu_compat32_thread*)emu_compat32_current_block())->host_rsp;
		extern char g32_jump_out[];
		emu_compat32_call(G32(g32_jump_out), NULL, 0, dispatch);
		st->eax = 0xdead;
		break;
	}
	case NR_DEPTH: {
		const struct emu_compat32_thread* t = emu_compat32_current_block();
		uint32_t callbacks = 0, calls = 0;
		for (const struct emu_compat32_callback* c = t->callbacks; c; c = (const struct emu_compat32_callback*)c->frame.outer)
			callbacks++;
		for (const struct emu_compat32_call* c = t->calls; c; c = c->outer)
			calls++;
		st->eax = callbacks * 16 + calls + (t->host_rsp != g_escape_host_rsp ? 0x100 : 0);
		break;
	}
	case NR_FRAMES: {
		const uint32_t args[1] = { arg0(st) };
		emu_compat32_call(G32(g32_frame_record), args, 1, dispatch);
		st->eax = 0;
		break;
	}
	default:
		st->eax = (uint32_t)-ENOSYS;
		break;
	}
	return (int32_t)st->eax;
}

static uint32_t call32(char* fn, const uint32_t* args, size_t n)
{
	return emu_compat32_call(G32(*fn), args, n, dispatch);
}

static uint32_t low_page(void)
{
	void* p = emu_guest32_host_mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (p == MAP_FAILED) {
		perror("low page");
		exit(1);
	}
	return (uint32_t)(uintptr_t)p;
}

static int g_tsd_entry = -1; // what Darling's i386 sys_thread_set_tsd_base keeps in a static

static void test_basic(void)
{
	const uint32_t add[2] = { 40, 2 };
	check(call32(g32_add, add, 2) == 42, "a guest function called in compatibility mode returns its result");

	int fds[2];
	if (pipe(fds) != 0) {
		perror("pipe");
		exit(1);
	}
	const char msg[] = "hello from i386\n";
	uint32_t buf = low_page();
	memcpy((void*)(uintptr_t)buf, msg, sizeof(msg) - 1);
	const uint32_t wr[3] = { (uint32_t)fds[1], buf, sizeof(msg) - 1 };
	check(call32(g32_write, wr, 3) == sizeof(msg) - 1, "int $0x80 write returns the byte count");
	char got[64] = "";
	ssize_t n = read(fds[0], got, sizeof(got));
	check(n == (ssize_t)sizeof(msg) - 1 && memcmp(got, msg, sizeof(msg) - 1) == 0, "the bytes arrive in the pipe");
	close(fds[0]);
	close(fds[1]);

	const uint32_t len = 256u << 20;
	const uint32_t m = call32(g32_mmap, &len, 1);
	check(m < 0xfffff000u && (uint64_t)m + len <= 0x100000000ull, "int $0x80 mmap2 of 256 MiB maps below 4 GiB");
	if (m < 0xfffff000u) {
		volatile uint8_t* p = (volatile uint8_t*)(uintptr_t)m;
		p[0] = 1;
		p[len - 1] = 2;
		check(p[0] == 1 && p[len - 1] == 2, "the mapping is usable from 64-bit code at the same address");
		const uint32_t um[2] = { m, len };
		check(call32(g32_munmap, um, 2) == 0, "int $0x80 munmap removes it");
	}
}

static void test_tsd_and_fs(void)
{
	const uint32_t tsd = low_page();
	const uint32_t magic = 0x1234;
	const uint32_t args[4] = { tsd, (uint32_t)(uintptr_t)&g_tsd_entry, STUB(NR_ECHO), magic };
	const uint32_t r = call32(g32_tsd_call, args, 4);
	check(g_tsd_entry >= 12 && g_tsd_entry <= 14, "set_thread_area through int $0x80 gives a GDT TLS entry");
	check(*(uint32_t*)(uintptr_t)tsd == magic, "the guest's %gs:0 is the TSD page");
	check(r == (magic + 1) + magic, "a call into 64-bit code with the guest's %gs uses the C library's TLS and keeps %gs");

	errno = EDOM;
	check(errno == EDOM, "the C library's thread-local state works after the guest loaded %gs");

	check(call32(g32_fs_base, NULL, 0) == (uint32_t)(uintptr_t)emu_compat32_current_block(),
		"guest code runs with the backend's %fs, whose base is the thread block");
	const uint32_t echo[2] = { STUB(NR_ECHO), 7 };
	check(call32(g32_call1, echo, 2) == 8, "the backend still enters 64-bit code after the guest loaded %gs");
	check(*(uint32_t*)(uintptr_t)tsd == magic, "the TSD is untouched");
}

static void test_nested_and_x87(void)
{
	const uint32_t nest[2] = { STUB(NR_NEST), 5 };
	check(call32(g32_call1, nest, 2) == 106, "guest -> 64-bit -> guest -> back: the nested call returns");

	double* out = (double*)(uintptr_t)low_page();
	*out = 0;
	const uint32_t dbl[2] = { STUB(NR_DOUBLE), (uint32_t)(uintptr_t)out };
	call32(g32_call_double, dbl, 2);
	check(*out == 2.5, "a double result arrives in ST(0)");
}

// A callback's frame pointer leads on to the guest code that made the call into mldr it runs in: a debugger or
// backtrace() walks from the callback to its guest caller. One with no guest caller starts a new chain.
static void test_callback_frames(void)
{
	uint32_t* out = (uint32_t*)(uintptr_t)low_page();
	memset(out, 0xee, 16);
	const uint32_t args[3] = { STUB(NR_FRAMES), (uint32_t)(uintptr_t)out, (uint32_t)(uintptr_t)&out[3] };
	call32(g32_framed_call, args, 3);
	check(out[0] != 0 && out[1] == out[3] && out[2] == G32(g32_framed_call_ret),
		"a callback's frame record holds the ebp and return address of the guest's call into mldr");

	memset(out, 0xee, 16);
	const uint32_t direct[1] = { (uint32_t)(uintptr_t)out };
	call32(g32_frame_record, direct, 1);
	check(out[0] == 0, "a callback with no guest caller starts with ebp 0");
}

static double elapsed(const struct timespec* a, const struct timespec* b)
{
	return (double)(b->tv_sec - a->tv_sec) + (double)(b->tv_nsec - a->tv_nsec) / 1e9;
}

static void test_loop(const char* label)
{
	const uint32_t count = 200000;
	const uint32_t args[3] = { STUB(NR_BLOCK), count, 0x1234 };
	t_expected_block = emu_compat32_current_block();
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	const uint32_t bad = call32(g32_loop_calls, args, 3);
	clock_gettime(CLOCK_MONOTONIC, &b);
	char what[160];
	snprintf(what, sizeof(what), "%u calls into 64-bit code keep %%gs (%s): %.0f ns per round trip", count, label,
		elapsed(&a, &b) * 1e9 / count);
	check(bad == 0, what);
}

struct thread_arg {
	uint32_t tsd;
	uint32_t result;
	void* block;
	pthread_barrier_t* alive;
};

static void* thread_main(void* p)
{
	struct thread_arg* a = p;
	// each thread sets its own TSD (as libsystem_kernel does in a new thread) and then loops through the stubs
	const uint32_t tsd_args[4] = { a->tsd, (uint32_t)(uintptr_t)&g_tsd_entry, STUB(NR_ECHO), 0x1234 };
	uint32_t r = call32(g32_tsd_call, tsd_args, 4);
	t_expected_block = emu_compat32_current_block();
	a->block = t_expected_block;
	const uint32_t loop[3] = { STUB(NR_BLOCK), 50000, 0x1234 };
	a->result = (r == 0x1235 + 0x1234) ? call32(g32_loop_calls, loop, 3) : 0xffffffffu;
	// a thread's block is unmapped when it exits, and a later thread could map its own at the same address
	pthread_barrier_wait(a->alive);
	return NULL;
}

static void test_threads(void)
{
	enum { N = 4 };
	pthread_t th[N];
	struct thread_arg args[N];
	pthread_barrier_t alive;
	pthread_barrier_init(&alive, NULL, N);
	for (int i = 0; i < N; i++) {
		args[i] = (struct thread_arg){ .tsd = low_page(), .alive = &alive };
		pthread_create(&th[i], NULL, thread_main, &args[i]);
	}
	int ok = 1, distinct = 1;
	for (int i = 0; i < N; i++) {
		pthread_join(th[i], NULL);
		ok &= args[i].result == 0;
		for (int j = 0; j < i; j++)
			distinct &= args[i].block != args[j].block;
	}
	pthread_barrier_destroy(&alive);
	check(ok, "4 threads in guest code at once each keep their own %gs");
	check(distinct, "each of the 4 threads has its own block");
	check(g_block_mismatches == 0, "each thread finds its own block through %fs");
}

static void test_fork_exec(void)
{
	const uint32_t code = 42;
	uint32_t st = call32(g32_fork_exit, &code, 1);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 42, "int $0x80 fork: the child exits with int $0x80 exit, the parent waits");

	const uint32_t fork64[2] = { STUB(NR_FORK), 33 };
	st = call32(g32_fork64, fork64, 2);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 33, "fork() in 64-bit code: the child goes back into guest code");

	char* strs = (char*)(uintptr_t)low_page();
	strcpy(strs, "/bin/sh");
	strcpy(strs + 16, "sh");
	strcpy(strs + 32, "-c");
	strcpy(strs + 48, "exit 7");
	uint32_t* argv = (uint32_t*)(strs + 128);
	argv[0] = (uint32_t)(uintptr_t)(strs + 16);
	argv[1] = (uint32_t)(uintptr_t)(strs + 32);
	argv[2] = (uint32_t)(uintptr_t)(strs + 48);
	argv[3] = 0;
	const uint32_t ex[2] = { (uint32_t)(uintptr_t)strs, (uint32_t)(uintptr_t)argv };
	st = call32(g32_fork_exec, ex, 2);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 7, "int $0x80 execve of a 64-bit program from a forked i386 child");
}

struct kick { pid_t tid; volatile uint32_t* flag; };

static void* kicker(void* p)
{
	struct kick* k = p;
	for (int i = 0; i < 200 && *k->flag == 0; i++) {
		struct timespec ts = { 0, 10 * 1000 * 1000 };
		nanosleep(&ts, NULL);
		if (i % 10 == 0)
			syscall(SYS_tgkill, getpid(), k->tid, SIGALRM);
	}
	return NULL;
}

static void test_signals(void)
{
	check(call32(g32_native_signal, NULL, 0) == 1,
		"an ia32 handler installed with the kernel's own int $0x80 rt_sigaction runs in compatibility mode and returns");
	signal(SIGUSR1, SIG_DFL);

	const uint32_t sigsys = STUB(NR_SIGSYS);
	check(call32(g32_routed_signal, &sigsys, 1) == SIGUSR1,
		"a routed handler runs in guest code with its siginfo, and returns through the sigreturn gate");

	// a timer-like signal from another thread, while the thread spins in guest code
	g32_flag = 0;
	const uint32_t inst[3] = { sigsys, SIGALRM, G32(g32_info_handler) };
	check(call32(g32_install, inst, 3) == 0, "routed rt_sigaction installs a SIGALRM handler");
	struct kick k = { (pid_t)syscall(SYS_gettid), &g32_flag };
	pthread_t th;
	pthread_create(&th, NULL, kicker, &k);
	const uint32_t arg = G32(g32_flag);
	call32(g32_spin, &arg, 1);
	pthread_join(th, NULL);
	check(g32_flag == SIGALRM, "a signal from another thread interrupts spinning guest code and runs its handler there");
	// ignoring it drops one the kicker sent late, which would wait for guest code
	signal(SIGALRM, SIG_IGN);
	signal(SIGALRM, SIG_DFL);

	const uint32_t deferred[2] = { sigsys, STUB(NR_RAISE) };
	check(call32(g32_deferred_signal, deferred, 2) == 100 + SIGUSR2,
		"a signal sent while the thread runs 64-bit code waits, blocked, and is handled when guest code resumes");
	signal(SIGUSR2, SIG_DFL);

	check(call32(g32_routed_mask, &sigsys, 1) == 7,
		"routed rt_sigprocmask blocks a signal, reports the old mask, and unblocking it runs the handler in guest code");
	signal(SIGUSR1, SIG_DFL);

	const uint32_t echo_stub = STUB(NR_ECHO);
	const uint32_t mask = call32(g32_sigmask, &echo_stub, 1);
	check((mask & ((1u << (SIGUSR2 - 1)) | (1u << (SIGTERM - 1)) | (1u << (SIGALRM - 1)))) == 0,
		"guest code keeps its own signal mask across a call into 64-bit code");
}

enum host_fault { HOST_UNMAPPED, HOST_NONCANONICAL, HOST_BREAKPOINT };

static void* spin_in_guest(void* p)
{
	(void)p;
	const uint32_t arg = G32(g32_flag);
	call32(g32_spin, &arg, 1); // ends when the guest's handler ran
	_exit(50);
}

// How a child ends that handles the signal in guest code, has another thread there, and faults in 64-bit code. The test
// traces the child and sees which threads the signal reaches: *others is whether one did not fault.
static int host_fault_status(enum host_fault fault, int sig, int* others)
{
	fflush(stdout);
	const pid_t child = fork();
	if (child == 0) {
		setrlimit(RLIMIT_CORE, &(struct rlimit){ 0, 0 });
		const uint32_t inst[3] = { STUB(NR_SIGSYS), (uint32_t)sig, G32(g32_info_handler) };
		g32_flag = 0;
		if (call32(g32_install, inst, 3) != 0 || ptrace(PTRACE_TRACEME, 0, NULL, NULL) != 0)
			_exit(51);
		raise(SIGSTOP); // the tracer sets its options
		pthread_t th;
		pthread_create(&th, NULL, spin_in_guest, NULL);
		nanosleep(&(struct timespec){ 0, 20 * 1000 * 1000 }, NULL);
		if (fault == HOST_BREAKPOINT)
			__asm__ volatile("int3");
		else
			__asm__ volatile("movb (%0), %%al" : : "r"(fault == HOST_UNMAPPED ? 8ul : 1ul << 62) : "al", "memory");
		_exit(52);
	}
	*others = 0;
	int status;
	pid_t tid;
	while ((tid = waitpid(-1, &status, __WALL)) > 0) {
		if (WIFSTOPPED(status)) {
			int pass = WSTOPSIG(status);
			if (pass == SIGSTOP) {
				// the child's own at first, then the new thread's
				if (tid == child)
					ptrace(PTRACE_SETOPTIONS, child, NULL, (void*)(PTRACE_O_TRACECLONE | PTRACE_O_EXITKILL));
				pass = 0;
			} else if (status >> 16 != 0) {
				pass = 0; // the event of the clone
			} else if (pass == sig && tid != child) {
				*others = 1;
			}
			ptrace(PTRACE_CONT, tid, NULL, (void*)(uintptr_t)pass);
		} else if (tid == child) {
			return status;
		}
	}
	return -1;
}

static void test_host_faults(void)
{
	static const struct { enum host_fault fault; int sig; const char* what; } cases[] = {
		{ HOST_UNMAPPED, SIGSEGV, "an access to unmapped memory" },
		{ HOST_NONCANONICAL, SIGSEGV, "an access the CPU refuses without an address (SI_KERNEL)" },
		{ HOST_BREAKPOINT, SIGTRAP, "a breakpoint instruction" },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		int ok = 1, status = 0, others = 0;
		for (int n = 0; ok && n < 5; n++) {
			status = host_fault_status(cases[i].fault, cases[i].sig, &others);
			ok = WIFSIGNALED(status) && WTERMSIG(status) == cases[i].sig && !others;
		}
		char what[200];
		snprintf(what, sizeof(what), "%s in 64-bit code ends the program there (status %#x%s)", cases[i].what, status,
			others ? ", the signal reached a thread that did not fault" : "");
		check(ok, what);
	}
}

static void test_escape(void)
{
	const uint32_t args[2] = { STUB(NR_ESCAPE), STUB(NR_DEPTH) };
	int ok = 1;
	for (int i = 0; i < 3; i++)
		ok &= call32(g32_escape, args, 2) == 16 + 1;
	check(ok, "a guest callback left by a jump out of it is dropped at the next call into mldr, with its host stack");
}

static uint64_t sum_args(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f,
	uint64_t g, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8,
	double x9, uint64_t h)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h +
		(uint64_t)(100 * (x1 + 2 * x2 + 3 * x3 + 4 * x4 + 5 * x5 + 6 * x6 + 7 * x7 + 8 * x8 + 9 * x9));
}

static void test_sysv64_invoke(void)
{
	struct emu_host_call call = {0};
	for (uint64_t i = 1; i <= 7; ++i)
		emu_host_call_add(&call, false, i);
	for (int i = 1; i <= 9; ++i) {
		const double value = i / 4.0;
		uint64_t bits;
		memcpy(&bits, &value, sizeof(bits));
		emu_host_call_add(&call, true, bits);
	}
	emu_host_call_add(&call, false, 8);

	const struct emu_aapcs64_ret result = emu_host_call_run(&call, sum_args);
	check(result.x0 == 204 + 25 * 285,
		"the SysV host call preserves argument order when both register classes spill to the stack");
}

int main(int argc, char** argv)
{
	char why[160] = "";
	if (!emu_compat32_supported(why, sizeof(why))) {
		printf("SKIP: %s\n", why);
		return 77;
	}
	const int fsgsbase = argc > 1 && strcmp(argv[1], "--no-fsgsbase") == 0 ? 0 : 1;
	emu_compat32_set_use_fsgsbase(fsgsbase);
	printf("restoring the C library's FS base with %s\n", fsgsbase ? "wrfsbase (if the CPU has FSGSBASE)" : "arch_prctl");

	g_stubs = (uint8_t*)(uintptr_t)low_page();
	for (uint32_t i = 0; i < NR_COUNT; i++)
		emu_compat32_write_stub(g_stubs + i * EMU_COMPAT32_STUB_SIZE, i);
	mprotect(g_stubs, 4096, PROT_READ | PROT_EXEC);

	test_basic();
	test_tsd_and_fs();
	test_nested_and_x87();
	test_callback_frames();
	test_loop(fsgsbase ? "fsgsbase" : "arch_prctl");
	test_threads();
	test_fork_exec();
	test_signals();
	test_host_faults();
	test_escape();
	test_sysv64_invoke();

	printf("%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
