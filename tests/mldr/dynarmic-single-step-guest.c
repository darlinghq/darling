/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Single steps as darlingserver asks mldr for them: a signal handler returns with PSTATE.SS (bit 21) in the saved
// pstate, one instruction runs, and SIGTRAP with TRAP_TRACE follows. (Linux itself lets only a tracer set the bit.)
// A freestanding static program: it uses Linux system calls only (x8 and svc #0) and exits with the number of the
// first failed check, or 0 after printing PASS.

typedef unsigned long u64;
typedef unsigned int u32;

static long sc(long n, long a, long b, long c, long d)
{
	register long x8 __asm__("x8") = n;
	register long x0 __asm__("x0") = a;
	register long x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d;
	__asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3) : "memory");
	return x0;
}

enum { NR_write = 64, NR_exit_group = 94, NR_kill = 129, NR_rt_sigaction = 134, NR_getpid = 172 };
enum { SIGTRAP = 5, SIGUSR1 = 10, SIGSEGV = 11, TRAP_BRKPT = 1, TRAP_TRACE = 2 };
#define SS (1ul << 21)

struct siginfo { int signo, error, code, pad; u64 address; };
struct context {
	u64 before[22]; // uc_flags, uc_link, uc_stack, uc_sigmask with its padding
	u64 fault_address, x[31], sp, pc, pstate;
};

static int failed;
#define CHECK(n, cond) do { if (!failed && !(cond)) failed = (n); } while (0)

// The stepped code. The labels are where the steps have to stop.
extern char code[], after_add[], branch_target[], after_load[], after_svc[], breakpoint[], fault[], after_fault[], end[];
__asm__(".text\n.align 2\n"
	"_code: add x0, x0, #1\n"
	"_after_add: b _branch_target\n"
	"brk #1\n"
	"_branch_target: ldr x1, [x2]\n"
	"_after_load: svc #0\n"
	"_after_svc: nop\n"
	"_breakpoint: brk #0\n"
	"_fault: ldr x3, [x4]\n"
	"_after_fault: nop\n"
	"_end: ret\n");

static volatile u64 stops[32];
static volatile int count, faults, breakpoints;
static u64 data = 7;

static void on_usr1(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum, (void)info;
	uc->pc = (u64)code;
	uc->x[8] = NR_getpid; // the call in the stepped code
	uc->pstate |= SS;
}

static void on_trap(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum;
	if (info->code == TRAP_BRKPT) {
		// the instruction did not complete, so the step is still wanted; it goes on behind the breakpoint
		breakpoints++;
		CHECK(1, uc->pc == (u64)breakpoint && (uc->pstate & SS));
		uc->pc += 4;
		return;
	}
	CHECK(2, info->code == TRAP_TRACE && info->address == uc->pc && !(uc->pstate & SS));
	if (count < 32)
		stops[count] = uc->pc;
	count++;
	if (uc->pc != (u64)end)
		uc->pstate |= SS;
}

static void on_fault(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum, (void)info;
	// the handler itself is not stepped, and the load is made again
	faults++;
	CHECK(3, uc->pc == (u64)fault && (uc->pstate & SS));
	uc->x[4] = (u64)&data;
}

static void handle(int signum, void* handler)
{
	const struct { void* handler; u32 flags, pad; u64 restorer, mask; } action = { handler, 4 /* SA_SIGINFO */, 0, 0, 0 };
	sc(NR_rt_sigaction, signum, (long)&action, 0, 8);
}

// Raises SIGUSR1, whose handler leads into the code; it returns here.
__attribute__((noinline)) static void run(u64* loaded, u64* faulted)
{
	const long self = sc(NR_getpid, 0, 0, 0, 0);
	register u64 x0 __asm__("x0") = (u64)self;
	register u64 x1 __asm__("x1") = SIGUSR1;
	register u64 x2 __asm__("x2") = (u64)&data;
	register u64 x3 __asm__("x3") = 0;
	register u64 x4 __asm__("x4") = 0;
	register u64 x8 __asm__("x8") = NR_kill;
	__asm__ volatile("adr x30, 1f\nsvc #0\n1:" : "+r"(x0), "+r"(x1), "+r"(x3), "+r"(x4) , "+r"(x8) : "r"(x2) : "x30", "memory", "cc");
	*loaded = x1;
	*faulted = x3;
}

__attribute__((noreturn)) void _start(void)
{
	handle(SIGUSR1, on_usr1);
	handle(SIGTRAP, on_trap);
	handle(SIGSEGV, on_fault);
	u64 loaded = 0, faulted = 0;
	run(&loaded, &faulted);

	const u64 want[] = { (u64)after_add, (u64)branch_target, (u64)after_load, (u64)after_svc, (u64)breakpoint, (u64)after_fault,
		(u64)end };
	CHECK(4, count == sizeof(want) / sizeof(want[0]));
	for (unsigned i = 0; i < sizeof(want) / sizeof(want[0]); i++)
		CHECK(10 + (int)i, stops[i] == want[i]);
	CHECK(5, breakpoints == 1 && faults == 1);
	CHECK(6, loaded == 7 && faulted == 7);

	if (!failed)
		sc(NR_write, 1, (long)"PASS\n", 5, 0);
	sc(NR_exit_group, failed, 0, 0, 0);
	__builtin_unreachable();
}
