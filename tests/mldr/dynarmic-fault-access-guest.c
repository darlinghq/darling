/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Loads and stores of every size to a page that is not accessible. The signal handler makes it accessible and returns,
// and the instruction is made again. Each one has to fault once, give the right value, and leave the other registers
// and the flags alone. First without other signals, then with a timer that interrupts all the time.

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>

#define IN_MEMORY 0x8877665544332211ULL
#define WRITTEN 0x1122334455667788ULL
#define OFFSET 64

struct result {
	uint64_t value; // x1 after the instruction
	uint64_t sum;   // of the other registers and the flags
};

struct test {
	const char* name;
	struct result (*run)(void* address);
	size_t size;
	uint64_t loaded; // 0: a store
};

static char* page;
static size_t page_size;
static char* volatile accessed;
static volatile int faults, wrong_addresses, ticks;
static int failures;

static void on_fault(int signum, siginfo_t* info, void* context)
{
	char* address = info->si_addr;

	(void)signum;
	(void)context;
	faults++;
	// any byte of the access: a pair may report its second half
	if (address < accessed || address >= accessed + 16)
		wrong_addresses++;
	if (mprotect(page, page_size, PROT_READ | PROT_WRITE) != 0)
		_exit(2);
}

static void on_tick(int signum)
{
	(void)signum;
	ticks++;
}

// The instruction has the address in x0 and the value to store in x1 and both halves of v1. It leaves what it loaded
// in x1, and may use x16 and v0.
#define ACCESS(function, instruction) \
	static __attribute__((noinline)) struct result function(void* address) \
	{ \
		struct result r; \
		__asm__ volatile( \
			"mov x0, %[address]\n" \
			"mov x1, %[written]\n" \
			"dup v1.2d, x1\n" \
			"mov x2, #0x1002\n mov x3, #0x1003\n mov x4, #0x1004\n mov x5, #0x1005\n" \
			"mov x6, #0x1006\n mov x7, #0x1007\n mov x8, #0x1008\n mov x9, #0x1009\n" \
			"mov x10, #0x1010\n mov x11, #0x1011\n mov x12, #0x1012\n mov x13, #0x1013\n" \
			"mov x14, #0x1014\n mov x15, #0x1015\n mov x20, #0x1020\n mov x21, #0x1021\n" \
			"mov x22, #0x1022\n mov x23, #0x1023\n mov x24, #0x1024\n" \
			"dup v2.2d, x2\n dup v3.2d, x3\n dup v4.2d, x4\n dup v5.2d, x5\n dup v16.2d, x6\n dup v31.2d, x7\n" \
			"cmp x2, x2\n" \
			instruction "\n" \
			"cset x19, eq\n" \
			"add x19, x19, x2\n add x19, x19, x3\n add x19, x19, x4\n add x19, x19, x5\n" \
			"add x19, x19, x6\n add x19, x19, x7\n add x19, x19, x8\n add x19, x19, x9\n" \
			"add x19, x19, x10\n add x19, x19, x11\n add x19, x19, x12\n add x19, x19, x13\n" \
			"add x19, x19, x14\n add x19, x19, x15\n add x19, x19, x20\n add x19, x19, x21\n" \
			"add x19, x19, x22\n add x19, x19, x23\n add x19, x19, x24\n" \
			"add v2.2d, v2.2d, v3.2d\n add v2.2d, v2.2d, v4.2d\n add v2.2d, v2.2d, v5.2d\n" \
			"add v2.2d, v2.2d, v16.2d\n add v2.2d, v2.2d, v31.2d\n addp d2, v2.2d\n fmov x2, d2\n" \
			"add %[sum], x19, x2\n" \
			"mov %[value], x1\n" \
			: [value] "=&r"(r.value), [sum] "=&r"(r.sum) \
			: [address] "r"(address), [written] "r"(WRITTEN) \
			: "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", \
			"x16", "x19", "x20", "x21", "x22", "x23", "x24", "v0", "v1", "v2", "v3", "v4", "v5", "v16", "v31", "cc", \
			"memory"); \
		return r; \
	}

ACCESS(ldrb, "ldrb w1, [x0]")
ACCESS(ldrsb, "ldrsb x1, [x0]")
ACCESS(ldrh, "ldrh w1, [x0]")
ACCESS(ldrw, "ldr w1, [x0]")
ACCESS(ldrx, "ldr x1, [x0]")
ACCESS(ldrq, "ldr q0, [x0]\n mov x1, v0.d[1]")
ACCESS(ldp, "ldp x1, x16, [x0]\n eor x16, x16, x1\n add x1, x1, x16")
ACCESS(ldarb, "ldarb w1, [x0]")
ACCESS(ldar, "ldar x1, [x0]")
ACCESS(ldaxr, "ldaxr x1, [x0]\n clrex")
ACCESS(ldaxp, "ldaxp x1, x16, [x0]\n clrex")
ACCESS(strb, "strb w1, [x0]")
ACCESS(strh, "strh w1, [x0]")
ACCESS(strw, "str w1, [x0]")
ACCESS(strx, "str x1, [x0]")
ACCESS(strq, "str q1, [x0]")
ACCESS(stp, "stp x1, x1, [x0]")
ACCESS(stlrh, "stlrh w1, [x0]")
ACCESS(stlr, "stlr x1, [x0]")
ACCESS(swpb, ".arch_extension lse\n swpb w1, w16, [x0]")
ACCESS(swpal, ".arch_extension lse\n swpal x1, x16, [x0]")

static const struct test tests[] = {
	{"ldrb", ldrb, 1, 0x11},
	{"ldrsb", ldrsb, 1, 0x11},
	{"ldrh", ldrh, 2, 0x2211},
	{"ldr w", ldrw, 4, 0x44332211},
	{"ldr x", ldrx, 8, IN_MEMORY},
	{"ldr q", ldrq, 16, IN_MEMORY},
	{"ldp", ldp, 16, IN_MEMORY},
	{"ldarb", ldarb, 1, 0x11},
	{"ldar", ldar, 8, IN_MEMORY},
	{"ldaxr", ldaxr, 8, IN_MEMORY},
	{"ldaxp", ldaxp, 16, IN_MEMORY},
	{"strb", strb, 1, 0},
	{"strh", strh, 2, 0},
	{"str w", strw, 4, 0},
	{"str x", strx, 8, 0},
	{"str q", strq, 16, 0},
	{"stp", stp, 16, 0},
	{"stlrh", stlrh, 2, 0},
	{"stlr", stlr, 8, 0},
	{"swpb", swpb, 1, 0},
	{"swpal", swpal, 8, 0},
};

static void check(const struct test* test, int protection)
{
	const uint64_t initial[2] = {IN_MEMORY, IN_MEMORY};
	uint64_t memory[2], expected[2] = {IN_MEMORY, IN_MEMORY};
	const uint64_t written[2] = {WRITTEN, WRITTEN};
	const int before = faults;
	struct result plain, faulted;

	memcpy(page + OFFSET, initial, sizeof(initial));
	plain = test->run(page + OFFSET);
	memcpy(page + OFFSET, initial, sizeof(initial));
	accessed = page + OFFSET;
	mprotect(page, page_size, protection);
	faulted = test->run(page + OFFSET);

	if (!test->loaded)
		memcpy(expected, written, test->size);
	memcpy(memory, page + OFFSET, sizeof(memory));
	if (faults != before + 1 || faulted.sum != plain.sum || faulted.value != (test->loaded ? test->loaded : WRITTEN) ||
		memcmp(memory, expected, sizeof(memory)) != 0) {
		if (failures++ < 20)
			printf("FAIL %s: %d faults, registers %llx, not %llx, value %llx, memory %llx %llx\n", test->name,
				faults - before, (unsigned long long)faulted.sum, (unsigned long long)plain.sum,
				(unsigned long long)faulted.value, (unsigned long long)memory[0], (unsigned long long)memory[1]);
	}
}

static void check_all(int rounds)
{
	while (rounds-- > 0) {
		for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
			check(&tests[i], PROT_NONE);
			if (!tests[i].loaded)
				check(&tests[i], PROT_READ);
		}
	}
}

int main(void)
{
	struct sigaction fault = {.sa_sigaction = on_fault, .sa_flags = SA_SIGINFO};
	struct sigaction tick = {.sa_handler = on_tick, .sa_flags = SA_RESTART};
	const struct itimerval often = {{0, 200}, {0, 200}}, never = {{0, 0}, {0, 0}};

	page_size = getpagesize();
	page = mmap(NULL, page_size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (page == MAP_FAILED)
		return 2;
	sigaction(SIGSEGV, &fault, NULL);
	sigaction(SIGBUS, &fault, NULL);
	sigaction(SIGALRM, &tick, NULL);

	check_all(20);
	setitimer(ITIMER_REAL, &often, NULL);
	check_all(400);
	setitimer(ITIMER_REAL, &never, NULL);

	printf("%d faults, %d failures, %d wrong addresses; the timer %s\n", faults, failures, wrong_addresses,
		ticks ? "fired" : "never fired");
	if (failures || wrong_addresses || !ticks)
		return 1;
	printf("PASS\n");
	return 0;
}
