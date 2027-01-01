/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// The signal for an access to an address where nothing is mapped is SIGSEGV; for one that the protection of the
// mapping forbids it is SIGBUS. The values are from macOS 26.7.3 on x86_64 and
// macOS 27.3 on arm64 (black-box observation).

#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static sigjmp_buf back;
static void* volatile reported;
static int failures;

static void on_signal(int signum, siginfo_t* info, void* context)
{
	(void)context;
	reported = info->si_addr;
	siglongjmp(back, signum);
}

static void check(const char* what, volatile char* address, int write, int expected)
{
	const int signum = sigsetjmp(back, 1);
	if (signum == 0) {
		if (write)
			*address = 1;
		else
			(void)*address;
	}
	if (signum != expected || (signum && reported != (void*)address)) {
		printf("FAIL: %s: signal %d for address %p instead of %d for %p\n", what, signum, reported, expected, (void*)address);
		failures++;
	}
}

int main(void)
{
	const size_t page = (size_t)getpagesize();
	struct sigaction action;

	memset(&action, 0, sizeof(action));
	action.sa_sigaction = on_signal;
	action.sa_flags = SA_SIGINFO;
	sigaction(SIGSEGV, &action, NULL);
	sigaction(SIGBUS, &action, NULL);

	char* memory = mmap(NULL, 8 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (memory == MAP_FAILED || munmap(memory + page, page) != 0 || mprotect(memory + 3 * page, page, PROT_NONE) != 0 ||
		mprotect(memory + 5 * page, page, PROT_READ) != 0) {
		perror("FAIL: mmap");
		return 1;
	}
	for (int write = 0; write < 2; write++) {
		check(write ? "write to NULL" : "read from NULL", NULL, write, SIGSEGV);
		check(write ? "write to a low address" : "read from a low address", (char*)0x5000, write, SIGSEGV);
		check(write ? "write to an unmapped page" : "read from an unmapped page", memory + page + 8, write, SIGSEGV);
		check(write ? "write without access" : "read without access", memory + 3 * page + 8, write, SIGBUS);
	}
	check("write to a read-only page", memory + 5 * page, 1, SIGBUS);
	check("read from a read-only page", memory + 5 * page, 0, 0);
	check("write to the page after it", memory + 6 * page, 1, 0);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
