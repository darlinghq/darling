/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Runs the same code in the first run of a program (translations saved to the persistent cache) and in later runs
// (translations loaded from it): a computation spread over many small functions, a forked child doing the same, and a
// function of the program's own __TEXT that the program rewrites at run time, which must run as rewritten whether or
// not the cache has a translation of the original. Prints PASS and exits with status 0 when every result is right.

#include <libkern/OSCacheControl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define STEP(n) \
	__attribute__((noinline)) static uint64_t step##n(uint64_t x) \
	{ \
		return (x & 1) ? x * 3 + n : (x >> 1) ^ (uint64_t)n; \
	}
STEP(0) STEP(1) STEP(2) STEP(3) STEP(4) STEP(5) STEP(6) STEP(7)
STEP(8) STEP(9) STEP(10) STEP(11) STEP(12) STEP(13) STEP(14) STEP(15)
STEP(16) STEP(17) STEP(18) STEP(19) STEP(20) STEP(21) STEP(22) STEP(23)
STEP(24) STEP(25) STEP(26) STEP(27) STEP(28) STEP(29) STEP(30) STEP(31)

static uint64_t (*const steps[32])(uint64_t) = {
	step0, step1, step2, step3, step4, step5, step6, step7,
	step8, step9, step10, step11, step12, step13, step14, step15,
	step16, step17, step18, step19, step20, step21, step22, step23,
	step24, step25, step26, step27, step28, step29, step30, step31,
};

static uint64_t workload(void)
{
	uint64_t x = 12345;
	for (unsigned i = 0; i < 100000; i++)
		x = steps[(x ^ i) & 31](x) & 0xffffffffffffull;
	return x;
}

// The same computation without the functions, for the expected result.
static uint64_t expected_workload(void)
{
	uint64_t x = 12345;
	for (unsigned i = 0; i < 100000; i++) {
		const uint64_t n = (x ^ i) & 31;
		x = ((x & 1) ? x * 3 + n : (x >> 1) ^ n) & 0xffffffffffffull;
	}
	return x;
}

// Alone in a page of __TEXT, so that the rest of the program keeps running while the page is writable.
__attribute__((noinline, section("__TEXT,__rewritten"), aligned(16384))) int rewritten(void)
{
	return 1;
}

// Called through this pointer, so the compiler cannot assume what the function returns.
static int (*volatile call_rewritten)(void) = rewritten;

static int rewrite(void)
{
	// mov w0, #2; ret
	static const uint32_t code[] = {0x52800040, 0xd65f03c0};
	const long page = sysconf(_SC_PAGESIZE);
	void* start = (void*)((uintptr_t)rewritten & ~(uintptr_t)(page - 1));
	if (call_rewritten() != 1)
		return 0;
	if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0)
		return 0;
	memcpy((void*)(uintptr_t)rewritten, code, sizeof(code));
	if (mprotect(start, page, PROT_READ | PROT_EXEC) != 0)
		return 0;
	sys_icache_invalidate((void*)(uintptr_t)rewritten, sizeof(code));
	return call_rewritten();
}

int main(void)
{
	const uint64_t expected = expected_workload();
	int failed = 0;
	const uint64_t result = workload();
	if (result != expected) {
		printf("FAIL: workload %llx, expected %llx\n", (unsigned long long)result, (unsigned long long)expected);
		failed = 1;
	}

	const pid_t child = fork();
	if (child == 0)
		_exit(workload() == expected ? 0 : 1);
	int status = 0;
	if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		printf("FAIL: forked child (status %#x)\n", status);
		failed = 1;
	}

	const int value = rewrite();
	if (value != 2) {
		printf("FAIL: rewritten function returned %d, expected 2\n", value);
		failed = 1;
	}

	if (!failed)
		printf("PASS: workload %llx\n", (unsigned long long)result);
	return failed;
}
