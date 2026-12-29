/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Breakpoint and watchpoint registers as darlingserver arms them in mldr: a signal handler returns with bit 27 in the
// saved pstate and the registers in a record of Darling's own behind the FPSIMD record. SIGTRAP with TRAP_HWBKPT comes
// before the instruction runs. The handler then does what a debugger does: it disarms, steps over the instruction, and
// arms again. A freestanding static program: it uses Linux system calls only (x8 and svc #0) and exits with the number
// of the first failed check, or 0 after printing PASS.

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
enum { SIGTRAP = 5, SIGUSR1 = 10, SIGUSR2 = 12, TRAP_TRACE = 2, TRAP_HWBKPT = 4 };
#define SS (1ul << 21)
#define ARMED (1ul << 27)

struct siginfo { int signo, error, code, pad; u64 address; };
struct debug_record { u32 type, size; u64 bvr[16], bcr[16], wvr[16], wcr[16]; };
struct context {
	u64 before[22]; // uc_flags, uc_link, uc_stack, uc_sigmask with its padding
	u64 fault_address, x[31], sp, pc, pstate;
	__attribute__((aligned(16))) struct { u32 type, size, fpsr, fpcr; u64 v[32][2]; } fpsimd;
	struct debug_record debug;
	u64 end;
};

// the compiler calls it to copy a structure
void* memcpy(void* to, const void* from, u64 size)
{
	for (u64 i = 0; i < size; i++)
		((volatile char*)to)[i] = ((const char*)from)[i];
	return to;
}

static int failed;
#define CHECK(n, cond) do { if (!failed && !(cond)) failed = (n); } while (0)

static __attribute__((aligned(64))) volatile u64 area[16], other[8];
#define watched (&area[8]) // with writable memory below
static struct { u64 address, pc, value; } hits[32];
static volatile int count, usr2, leave_after;
static struct debug_record wanted;

static void on_usr1(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum, (void)info;
	CHECK(1, uc->fpsimd.type == 0x46508001 && uc->fpsimd.size == sizeof(uc->fpsimd) && uc->debug.type == 0);
	// not armed in the handler
	watched[0]++;
	watched[0]--;
	uc->debug = wanted;
	uc->debug.type = 0x44425201;
	uc->debug.size = sizeof(uc->debug);
	uc->end = 0;
	uc->pstate |= ARMED;
}

static void on_usr2(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum, (void)info;
	// an ordinary handler, whose return leaves the registers armed
	CHECK(2, uc->pstate & ARMED);
	usr2++;
}

static void on_trap(int signum, struct siginfo* info, struct context* uc)
{
	(void)signum;
	if (info->code == TRAP_TRACE) {
		CHECK(3, !(uc->pstate & (SS | ARMED)));
		uc->pstate |= ARMED; // with the registers it had
		return;
	}
	CHECK(4, info->code == TRAP_HWBKPT && (uc->pstate & ARMED));
	if (count < 32) {
		hits[count].address = info->address;
		hits[count].pc = uc->pc;
		hits[count].value = watched[0];
	}
	count++;
	uc->pstate &= ~ARMED;
	if (count != leave_after) // then the debugger gives up
		uc->pstate |= SS;
}

static void handle(int signum, void* handler)
{
	const struct { void* handler; u32 flags, pad; u64 restorer, mask; } action = { handler, 4 /* SA_SIGINFO */, 0, 0, 0 };
	sc(NR_rt_sigaction, signum, (long)&action, 0, 8);
}

__attribute__((noinline)) static u64 function(u64 x)
{
	__asm__ volatile("" : "+r"(x));
	return x + 1;
}

__attribute__((noreturn)) void _start(void)
{
	const long self = sc(NR_getpid, 0, 0, 0, 0);
	handle(SIGUSR1, on_usr1);
	handle(SIGUSR2, on_usr2);
	handle(SIGTRAP, on_trap);

	// stores to the first word, any access to the byte at 21, and a function
	wanted.wvr[0] = (u64)&watched[0];
	wanted.wcr[0] = 1 | 2 << 1 | 2 << 3 | 0xff << 5;
	wanted.wvr[15] = (u64)&watched[2];
	wanted.wcr[15] = 1 | 2 << 1 | 3 << 3 | 0x20 << 5;
	wanted.bvr[5] = (u64)function;
	wanted.bcr[5] = 1 | 2 << 1 | 0xf << 5;
	sc(NR_kill, self, SIGUSR1, 0, 0);
	CHECK(5, count == 0);

	// 0: a store, reported before it is made
	watched[0] = 7;
	CHECK(10, count == 1 && hits[0].address == (u64)&watched[0] && hits[0].value == 0 && watched[0] == 7);
	// a load and a neighbour are not watched
	CHECK(11, watched[0] == 7 && (watched[1] = 1) == 1 && count == 1);
	// a system call and another signal in between
	sc(NR_kill, self, SIGUSR2, 0, 0);
	CHECK(12, usr2 == 1 && count == 1);
	// 1: a pair that starts below
	__asm__ volatile("stp xzr, xzr, [%0, #-8]" : : "r"(&watched[0]) : "memory");
	CHECK(13, count == 2 && hits[1].address == (u64)&watched[0] && hits[1].value == 7 && watched[0] == 0);
	// 2: a vector store over the byte
	__asm__ volatile("str q0, [%0]" : : "r"(&watched[2]) : "memory");
	CHECK(14, count == 3 && hits[2].address == (u64)&watched[2] + 5);
	// 3: a cleared block
	__asm__ volatile("dc zva, %0" : : "r"(&watched[3]) : "memory");
	CHECK(15, count == 4 && hits[3].address == (u64)&watched[0]);
	// 4: an atomic operation
	__asm__ volatile(".arch_extension lse\nldadd %1, x9, [%0]" : : "r"(&watched[0]), "r"(3l) : "x9", "memory");
	CHECK(16, count == 5 && watched[0] == 3);
	// exclusive accesses elsewhere work while the registers are armed
	u64 value;
	u32 status;
	__asm__ volatile("1: ldaxr %0, [%2]\nadd %0, %0, #5\nstlxr %w1, %0, [%2]\ncbnz %w1, 1b"
		: "=&r"(value), "=&r"(status) : "r"(&other[0]) : "memory");
	CHECK(17, count == 5 && other[0] == 5);
	// 5: a function; its breakpoint comes before its first instruction
	CHECK(18, function(1) == 2 && count == 6 && hits[5].address == (u64)function && hits[5].pc == (u64)function);
	CHECK(19, function(2) == 3 && count == 7);

	// a loop of exclusive accesses to memory that isn't watched comes to its end
	for (int i = 0; i < 1000; ++i)
		__asm__ volatile("1: ldaxr %0, [%2]\nadd %0, %0, #1\nstlxr %w1, %0, [%2]\ncbnz %w1, 1b"
			: "=&r"(value), "=&r"(status) : "r"(&other[0]) : "memory");
	CHECK(20, count == 7 && other[0] == 1005);
	// compare and swap of the watched word: one hit, then the step does it
	u64 seen = 3;
	__asm__ volatile(".arch_extension lse\ncasal %0, %1, [%2]" : "+r"(seen) : "r"(9l), "r"(&watched[0]) : "memory");
	CHECK(21, count == 8 && seen == 3 && watched[0] == 9);
	// A loop of exclusive accesses to the watched word: the return from the exception loses the exclusive state, as on
	// a processor (ERET clears the local monitor). The store that is stepped over then fails and the loop starts again,
	// until the register is disarmed.
	leave_after = count + 5;
	__asm__ volatile("1: ldaxr %0, [%2]\nadd %0, %0, #1\nstlxr %w1, %0, [%2]\ncbnz %w1, 1b"
		: "=&r"(value), "=&r"(status) : "r"(&watched[0]) : "memory");
	CHECK(22, count == 13 && hits[12].value == 9 && watched[0] == 10);

	if (!failed)
		sc(NR_write, 1, (long)"PASS\n", 5, 0);
	sc(NR_exit_group, failed, 0, 0, 0);
	__builtin_unreachable();
}
