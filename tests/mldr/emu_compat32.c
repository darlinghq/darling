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
// %fs and %gs, the C library's FS base across the switch (with and without FSGSBASE), nested calls, an x87 result,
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
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#include "emu/emu_compat32.h"
#include "emu/emu_dlsym32.h"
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
extern char g32_add[], g32_write[], g32_mmap[], g32_munmap[], g32_tsd_call[], g32_gs_read[], g32_call1[];
extern char g32_call_double[], g32_loop_calls[], g32_fork_exit[], g32_fork_exec[], g32_fork64[];
extern char g32_native_signal[], g32_spin[], g32_alrm_handler[], g32_deferred_signal[], g32_sigmask[];

// What the stubs call: the numbers the test's dispatcher answers.
enum {
	NR_ECHO = 1,    // arg + 1, using the C library's thread-local state on the way
	NR_NEST,        // g32_add(arg, 100) in guest code, from inside this call
	NR_DOUBLE,      // 2.5 in ST(0)
	NR_BLOCK,       // whether the thread block is the thread's own; the counter of calls
	NR_FORK,        // fork() in 64-bit code
	NR_SIGRET,      // the routed sigreturn of the redirected SIGALRM
	NR_RAISE,       // SIGUSR2 to the calling thread, from 64-bit code: whether it is still pending on return
	NR_COUNT
};

static uint8_t* g_stubs;
#define STUB(nr) ((uint32_t)(uintptr_t)(g_stubs + (nr) * EMU_COMPAT32_STUB_SIZE))

static __thread void* t_expected_block;
static int g_block_mismatches;

// The routed sigreturn's frame, built on the guest stack by the 64-bit SIGALRM handler.
struct sigframe32 {
	uint32_t ret;          // the NR_SIGRET stub: g32_alrm_handler returns there
	uint32_t sig;          // g32_alrm_handler(sig, frame)
	uint32_t frame;
	uint32_t seen_sig;     // what the guest handler stores
	uint32_t seen_cs;
	struct emu_compat32_regs saved;
	uint32_t guest_esp;
	uint32_t spin_flag;    // the guest address g32_spin polls
};
static volatile int g_redirected;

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
	case NR_SIGRET: {
		struct sigframe32* f = (struct sigframe32*)(uintptr_t)arg0(st);
		*(volatile uint32_t*)(uintptr_t)f->spin_flag = f->seen_sig;
		g_redirected = (f->seen_sig == SIGALRM && f->seen_cs == 0x23) ? 1 : -1;
		emu_compat32_resume(&f->saved, f->guest_esp);
	}
	case NR_RAISE: {
		syscall(SYS_tgkill, getpid(), (pid_t)syscall(SYS_gettid), SIGUSR2);
		sigset_t pending;
		sigpending(&pending);
		st->eax = sigismember(&pending, SIGUSR2) == 1 ? 1 : 0;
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
	check(*(uint32_t*)(uintptr_t)tsd == magic, "the guest's %fs:0 is the TSD page");
	check(r == (magic + 1) + magic, "a call into 64-bit code with the guest's %fs uses the C library's TLS and gives %fs back");

	errno = EDOM;
	check(errno == EDOM, "the C library's thread-local state works after the guest loaded %fs");

	const uint32_t other = low_page();
	*(uint32_t*)(uintptr_t)other = 0xabcdef;
	static int gs_entry = -1; // in the executable, below 4 GiB, where guest code can reach it
	const uint32_t gs_args[2] = { other, (uint32_t)(uintptr_t)&gs_entry };
	check(call32(g32_gs_read, gs_args, 2) == 0xabcdef, "guest code reads %gs:0 through a descriptor of its own");
	const uint32_t echo[2] = { STUB(NR_ECHO), 7 };
	check(call32(g32_call1, echo, 2) == 8, "the backend's %gs works again after the guest put it back");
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
	snprintf(what, sizeof(what), "%u calls into 64-bit code keep %%fs (%s): %.0f ns per round trip", count, label,
		elapsed(&a, &b) * 1e9 / count);
	check(bad == 0, what);
}

struct thread_arg {
	uint32_t tsd;
	uint32_t result;
	void* block;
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
	return NULL;
}

static void test_threads(void)
{
	enum { N = 4 };
	pthread_t th[N];
	struct thread_arg args[N];
	for (int i = 0; i < N; i++) {
		args[i] = (struct thread_arg){ .tsd = low_page() };
		pthread_create(&th[i], NULL, thread_main, &args[i]);
	}
	int ok = 1, distinct = 1;
	for (int i = 0; i < N; i++) {
		pthread_join(th[i], NULL);
		ok &= args[i].result == 0;
		for (int j = 0; j < i; j++)
			distinct &= args[i].block != args[j].block;
	}
	check(ok, "4 threads in guest code at once each keep their own %fs");
	check(distinct && g_block_mismatches == 0, "each thread finds its own block through %gs");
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

// The 64-bit SIGALRM handler. It is entered with whatever %fs the interrupted code had, so its first instructions
// (alrm_tramp) give the C library its FS base back when that code was the guest's, and the guest's selector is
// reloaded on the way out. A redirect sends the thread to g32_alrm_handler on a frame built below the guest's esp.
void alrm_handler(int sig, siginfo_t* info, void* ucp)
{
	(void)info;
	ucontext_t* uc = ucp;
	greg_t* g = uc->uc_mcontext.gregs;
	if ((g[REG_CSGSFS] & 0xffff) != 0x23)
		return;

	struct sigframe32* f = (struct sigframe32*)(uintptr_t)((((uint32_t)g[REG_RSP]) - 256 - sizeof(*f)) & ~15u);
	memset(f, 0, sizeof(*f));
	f->ret = STUB(NR_SIGRET);
	f->sig = (uint32_t)sig;
	f->frame = (uint32_t)(uintptr_t)f;
	f->saved = (struct emu_compat32_regs){
		.eax = (uint32_t)g[REG_RAX], .ebx = (uint32_t)g[REG_RBX], .ecx = (uint32_t)g[REG_RCX],
		.edx = (uint32_t)g[REG_RDX], .esi = (uint32_t)g[REG_RSI], .edi = (uint32_t)g[REG_RDI],
		.ebp = (uint32_t)g[REG_RBP], .esp = (uint32_t)g[REG_RSP], .eip = (uint32_t)g[REG_RIP],
		.eflags = (uint32_t)g[REG_EFL],
	};
	f->guest_esp = emu_compat32_guest_esp();
	// g32_spin polls the word its argument points to: 4(%esp) at the interrupted instruction
	f->spin_flag = *(uint32_t*)(uintptr_t)((uint32_t)g[REG_RSP] + 4);
	g[REG_RIP] = (greg_t)(uintptr_t)g32_alrm_handler;
	g[REG_RSP] = (greg_t)(uintptr_t)f;
}

extern void alrm_tramp(int, siginfo_t*, void*);
extern uint8_t emu_compat32_have_fsgsbase;
__asm__(
	".text\n"
	".globl alrm_tramp\n"
	"alrm_tramp:\n"
	"	pushq %rbx\n"
	"	pushq %r12\n"
	"	pushq %r13\n"
	"	pushq %r14\n"
	"	subq $8, %rsp\n"
	"	movw %fs, %bx\n"                    // the interrupted code's selector, given back at the end
	"	movq %rdi, %r12\n"
	"	movq %rsi, %r13\n"
	"	movq %rdx, %r14\n"
	"	movzwl 184(%rdx), %eax\n"           // uc_mcontext.gregs[REG_CSGSFS]: cs
	"	cmpl $0x23, %eax\n"
	"	jne 2f\n"
	"	movq %gs:0, %rcx\n"                 // the thread block
	"	movq 8(%rcx), %rsi\n"               // its C library FS base
	"	cmpb $0, emu_compat32_have_fsgsbase(%rip)\n"
	"	je 1f\n"
	"	wrfsbase %rsi\n"
	"	jmp 2f\n"
	"1:	movl $0x1002, %edi\n"
	"	movl $158, %eax\n"
	"	syscall\n"
	"2:	movq %r12, %rdi\n"
	"	movq %r13, %rsi\n"
	"	movq %r14, %rdx\n"
	"	call alrm_handler\n"
	"	movzwl 184(%r14), %eax\n"
	"	cmpl $0x23, %eax\n"
	"	jne 3f\n"
	"	movw %bx, %fs\n"
	"3:	addq $8, %rsp\n"
	"	popq %r14\n"
	"	popq %r13\n"
	"	popq %r12\n"
	"	popq %rbx\n"
	"	ret\n");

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
		"an ia32 handler installed through int $0x80 rt_sigaction runs in compatibility mode and returns");

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = alrm_tramp;
	sa.sa_flags = SA_SIGINFO;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGALRM, &sa, NULL);

	volatile uint32_t* flag = (volatile uint32_t*)(uintptr_t)low_page();
	*flag = 0;
	g_redirected = 0;
	struct kick k = { (pid_t)syscall(SYS_gettid), flag };
	pthread_t th;
	pthread_create(&th, NULL, kicker, &k);
	const uint32_t arg = (uint32_t)(uintptr_t)flag;
	call32(g32_spin, &arg, 1);
	pthread_join(th, NULL);
	check(*flag == SIGALRM && g_redirected == 1,
		"a 64-bit handler redirects interrupted guest code to a 32-bit handler, which returns through a routed sigreturn");
	signal(SIGALRM, SIG_DFL);

	const uint32_t raise_stub = STUB(NR_RAISE);
	check(call32(g32_deferred_signal, &raise_stub, 1) == 100 + SIGUSR2,
		"a signal with an ia32 handler, sent while the thread runs 64-bit code, waits for guest code and is handled there");
	signal(SIGUSR2, SIG_DFL);

	const uint32_t echo_stub = STUB(NR_ECHO);
	const uint32_t mask = call32(g32_sigmask, &echo_stub, 1);
	check((mask & ((1u << (SIGUSR2 - 1)) | (1u << (SIGTERM - 1)) | (1u << (SIGALRM - 1)))) == 0,
		"guest code gets its own signal mask back after a call into 64-bit code");
}

static void test_sysv64_invoke(void)
{
	// eight integer arguments (two on the stack) and two doubles, through the dlsym marshaller's invoker
	uint64_t gp[8] = { 1, 2, 3, 4, 5, 6, 0, 0 };
	uint64_t fp[8] = { 0 };
	const double x = 1.5, y = 0.25;
	memcpy(&fp[0], &x, 8);
	memcpy(&fp[1], &y, 8);
	const uint64_t stack[2] = { 7, 8 };
	extern uint64_t sum_args(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, uint64_t, uint64_t);
	const struct emu_aapcs64_ret r = emu_sysv64_invoke((const void*)sum_args, gp, fp, stack, 2);
	check(r.x0 == 1 + 2 * 2 + 3 * 3 + 4 * 4 + 5 * 5 + 6 * 6 + 7 * 7 + 8 * 8 + 175,
		"the SysV invoker passes six register, two stack and two floating-point arguments");
}

uint64_t sum_args(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, double x, double y,
	uint64_t g, uint64_t h)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + (uint64_t)(x * 100 + y * 100);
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
	test_loop(fsgsbase ? "fsgsbase" : "arch_prctl");
	test_threads();
	test_fork_exec();
	test_signals();
	test_sysv64_invoke();

	printf("%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
