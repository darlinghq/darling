// Copyright (C) 2026 Lubos Dolezel
//
// The condition flags of a program and the signals that interrupt it. A handler that returns, also one that writes the
// flags it found in the context back, leaves the program with the flags that its last compare gave. A handler that changes
// the flags in the context changes them for the program.
// The program reads the flags itself (mrs nzcv, pushf), right after the compare, after a load that faults and after a
// breakpoint. Timer signals arrive all the time.
// Builds for arm64 and x86_64 and runs on macOS.
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/ucontext.h>
#include <unistd.h>

#ifdef __arm64__
#define PC(uc) ((uc)->uc_mcontext->__ss.__pc)
#define FLAGS(uc) ((uc)->uc_mcontext->__ss.__cpsr)
#define READ_FLAGS "mrs %[flags], nzcv\n"
#define N (1u << 31)
#define Z (1u << 30)
#define C (1u << 29)
#define V (1u << 28)
#define ALL (N | Z | C | V)
#else
#define PC(uc) ((uc)->uc_mcontext->__ss.__rip)
#define FLAGS(uc) ((uc)->uc_mcontext->__ss.__rflags)
#define READ_FLAGS "pushfq\npopq %[flags]\n"
#define N (1u << 7)
#define Z (1u << 6)
#define C (1u << 0)
#define V (1u << 11)
#define ALL (N | Z | C | V)
#endif

static char* page;
static volatile unsigned alarms, faults, traps;
static volatile uint32_t new_flags;

static void on_alarm(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	volatile uint32_t flags = (uint32_t)FLAGS(uc);

	alarms += sig == SIGALRM;
	FLAGS(uc) = flags;
}

static void on_fault(int sig, siginfo_t* info, void* context)
{
	faults++;
	mprotect(page, (size_t)getpagesize(), PROT_READ | PROT_WRITE);
}

static void on_trap(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;

	traps++;
#ifdef __arm64__
	PC(uc) += 4;
#endif
	FLAGS(uc) = (FLAGS(uc) & ~(uint64_t)ALL) | new_flags;
}

static uint32_t expected(uint64_t a, uint64_t b)
{
	uint64_t d = a - b;
	uint32_t flags = 0;

	if (d >> 63)
		flags |= N;
	if (d == 0)
		flags |= Z;
#ifdef __arm64__
	if (a >= b)
#else
	if (a < b)
#endif
		flags |= C;
	if (((a ^ b) & (a ^ d)) >> 63)
		flags |= V;
	return flags;
}

// The compare, a branch either way to another compare or none, and the flags in a function that is called.
__attribute__((noinline)) static uint32_t plain(uint64_t a, uint64_t b)
{
	uint64_t flags;

#ifdef __arm64__
	asm volatile("cmp %[b], %[a]\nb.eq 1f\nb 2f\n1: cmp %[a], %[b]\nb 3f\n2: cmp %[a], %[b]\nb.hi 3f\nnop\n3:\n" READ_FLAGS
				 : [flags] "=r"(flags) : [a] "r"(a), [b] "r"(b) : "cc");
#else
	asm volatile("cmpq %[a], %[b]\nje 1f\njmp 2f\n1: cmpq %[b], %[a]\njmp 3f\n2: cmpq %[b], %[a]\nja 3f\nnop\n3:\n" READ_FLAGS
				 : [flags] "=r"(flags) : [a] "r"(a), [b] "r"(b) : "cc");
#endif
	return (uint32_t)flags & ALL;
}

__attribute__((noinline)) static uint32_t with_fault(uint64_t a, uint64_t b)
{
	uint64_t flags, value;

#ifdef __arm64__
	asm volatile("cmp %[a], %[b]\nb 1f\n1: ldr %[value], [%[page]]\nb 2f\n2:\n" READ_FLAGS
				 : [flags] "=r"(flags), [value] "=&r"(value) : [a] "r"(a), [b] "r"(b), [page] "r"(page) : "cc", "memory");
#else
	asm volatile("cmpq %[b], %[a]\njmp 1f\n1: movq (%[page]), %[value]\njmp 2f\n2:\n" READ_FLAGS
				 : [flags] "=r"(flags), [value] "=&r"(value) : [a] "r"(a), [b] "r"(b), [page] "r"(page) : "cc", "memory");
#endif
	return (uint32_t)flags & ALL;
}

__attribute__((noinline)) static uint32_t with_trap(uint64_t a, uint64_t b)
{
	uint64_t flags;

#ifdef __arm64__
	asm volatile("cmp %[a], %[b]\nbrk #1\n" READ_FLAGS : [flags] "=r"(flags) : [a] "r"(a), [b] "r"(b) : "cc", "memory");
#else
	asm volatile("cmpq %[b], %[a]\nint3\n" READ_FLAGS : [flags] "=r"(flags) : [a] "r"(a), [b] "r"(b) : "cc", "memory");
#endif
	return (uint32_t)flags & ALL;
}

static int check(const char* what, uint64_t a, uint64_t b, uint32_t flags, uint32_t want)
{
	if (flags == want)
		return 0;
	printf("%s: flags %x, not %x, of %llx and %llx\n", what, flags, want, (unsigned long long)a, (unsigned long long)b);
	return 1;
}

static void handle(int sig, void (*handler)(int, siginfo_t*, void*))
{
	struct sigaction action = {0};

	action.sa_sigaction = handler;
	action.sa_flags = SA_SIGINFO | SA_RESTART;
	sigaction(sig, &action, NULL);
}

int main(void)
{
	static const uint64_t values[] = {0, 1, 2, INT64_MAX, (uint64_t)INT64_MIN, UINT64_MAX, 0x1234567812345678};
	const unsigned count = sizeof(values) / sizeof(values[0]);
	const struct itimerval every = {{0, 500}, {0, 500}}, never = {{0, 0}, {0, 0}};
	unsigned slow = 0;
	int failed = 0;

	page = mmap(NULL, (size_t)getpagesize(), PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (page == MAP_FAILED)
		return 1;
	handle(SIGALRM, on_alarm);
	handle(SIGSEGV, on_fault);
	handle(SIGBUS, on_fault);
	handle(SIGTRAP, on_trap);
	setitimer(ITIMER_REAL, &every, NULL);

	for (unsigned i = 0; i < 3000000 && failed < 10; i++) {
		const uint64_t a = values[i % count], b = values[i / count % count];

		failed += check("plain", a, b, plain(a, b), expected(a, b));
		if (i % 1000 == 0) {
			mprotect(page, (size_t)getpagesize(), PROT_NONE);
			failed += check("after a fault", a, b, with_fault(a, b), expected(a, b));
			new_flags = expected(b, a) ^ (slow % 2 ? Z : N | C);
			failed += check("changed by a handler", a, b, with_trap(a, b), new_flags);
			slow++;
		}
	}
	setitimer(ITIMER_REAL, &never, NULL);
	if (faults != slow || traps != slow || alarms == 0) {
		printf("%u faults and %u traps, not %u; %u alarms\n", faults, traps, slow, alarms);
		failed++;
	}
	printf("%s\n", failed ? "FAILED" : "ok");
	return failed != 0;
}
