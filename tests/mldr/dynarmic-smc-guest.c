/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Self-modifying code. The program rewrites a function in place and calls it after each change, made visible with
// sys_icache_invalidate: in the same thread, after an mprotect from writable to executable, and in another thread
// that rewrites the code, invalidates it and hands over (the caller then executes ISB). The rewritten code is in a MAP_JIT mapping, written between pthread_jit_write_protect_np
// calls. Exits 0 after printing PASS, or the number of the first failed check.

#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { ROUNDS = 20000 };

typedef uint32_t (*function)(void);

static uint32_t* code;
static int handoff;    // round the writer is asked for
static int written;    // round the writer has finished

static void fail(int check, unsigned round)
{
	fprintf(stderr, "FAIL %d round %u\n", check, round);
	_exit(check);
}

// movz w0, #value; ret
static void emit(uint32_t* where, uint32_t value)
{
	where[0] = 0x52800000 | ((value & 0xffff) << 5);
	where[1] = 0xd65f03c0;
}

static void* writer(void* context)
{
	(void)context;
	for (int round = 1; round <= ROUNDS; ++round) {
		while (__atomic_load_n(&handoff, __ATOMIC_ACQUIRE) != round)
			;
		pthread_jit_write_protect_np(0);
		emit(code + 16, round);
		pthread_jit_write_protect_np(1);
		sys_icache_invalidate(code + 16, 8);
		__atomic_store_n(&written, round, __ATOMIC_RELEASE);
	}
	return NULL;
}

int main(void)
{
	const size_t page = (size_t)getpagesize();
	code = mmap(NULL, page, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
	uint32_t* toggled = mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (code == MAP_FAILED || toggled == MAP_FAILED)
		fail(1, 0);

	// Same thread, explicit invalidation; also changes in a loop that keeps the function hot.
	for (unsigned round = 0; round < ROUNDS; ++round) {
		pthread_jit_write_protect_np(0);
		emit(code, round);
		pthread_jit_write_protect_np(1);
		sys_icache_invalidate(code, 8);
		if (((function)code)() != (round & 0xffff))
			fail(2, round);
	}

	// Written while writable, executed after mprotect to read and execute.
	for (unsigned round = 0; round < 2000; ++round) {
		if (mprotect(toggled, page, PROT_READ | PROT_WRITE) != 0)
			fail(3, round);
		emit(toggled, round);
		if (mprotect(toggled, page, PROT_READ | PROT_EXEC) != 0)
			fail(4, round);
		sys_icache_invalidate(toggled, 8);
		if (((function)toggled)() != round)
			fail(5, round);
	}

	// Rewritten by another thread.
	pthread_jit_write_protect_np(0);
	emit(code + 16, 0);
	pthread_jit_write_protect_np(1);
	sys_icache_invalidate(code + 16, 8);
	if (((function)(code + 16))() != 0)
		fail(6, 0);
	pthread_t thread;
	if (pthread_create(&thread, NULL, writer, NULL) != 0)
		fail(7, 0);
	for (int round = 1; round <= ROUNDS; ++round) {
		__atomic_store_n(&handoff, round, __ATOMIC_RELEASE);
		while (__atomic_load_n(&written, __ATOMIC_ACQUIRE) != round)
			;
		__asm__ volatile("isb" ::: "memory");
		if (((function)(code + 16))() != (uint32_t)(round & 0xffff))
			fail(8, round);
	}
	pthread_join(thread, NULL);
	puts("PASS");
	return 0;
}
