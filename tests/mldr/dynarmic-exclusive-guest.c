/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Exclusive and atomic memory operations across threads, mixed with plain loads and stores. Each thread adds to a
// shared counter with an LDXR/STXR loop and with LDADD, and takes a spinlock (LDAXR/STXR acquire, STLR release)
// around plain increments of two other counters. All totals must be exact. Exits 0 after printing PASS, or the
// number of the first failed check.

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

enum { THREADS = 6, ITERATIONS = 100000 };

static uint64_t exclusive_counter, lse_counter;
static uint32_t lock;
static uint64_t guarded[2];
static int start;

static void exclusive_add(uint64_t* p)
{
	uint64_t value;
	uint32_t status;
	__asm__ volatile(
		"1: ldxr %0, [%2]\n"
		"   add %0, %0, #1\n"
		"   stxr %w1, %0, [%2]\n"
		"   cbnz %w1, 1b\n"
		: "=&r"(value), "=&r"(status) : "r"(p) : "memory");
}

static void lse_add(uint64_t* p)
{
	uint64_t one = 1, old;
	__asm__ volatile("ldadd %1, %0, [%2]" : "=r"(old) : "r"(one), "r"(p) : "memory");
}

static void spin_lock(uint32_t* p)
{
	uint32_t value, status;
	__asm__ volatile(
		"   sevl\n"
		"1: wfe\n"
		"2: ldaxr %w0, [%2]\n"
		"   cbnz %w0, 1b\n"
		"   stxr %w1, %w3, [%2]\n"
		"   cbnz %w1, 2b\n"
		: "=&r"(value), "=&r"(status) : "r"(p), "r"(1) : "memory");
}

static void spin_unlock(uint32_t* p)
{
	__asm__ volatile("stlr wzr, [%0]" :: "r"(p) : "memory");
}

static void* run(void* context)
{
	(void)context;
	while (!__atomic_load_n(&start, __ATOMIC_ACQUIRE))
		;
	for (int i = 0; i < ITERATIONS; ++i) {
		exclusive_add(&exclusive_counter);
		lse_add(&lse_counter);
		spin_lock(&lock);
		guarded[0] += 1;
		guarded[1] += guarded[0] & 1;
		spin_unlock(&lock);
	}
	return NULL;
}

int main(void)
{
	pthread_t threads[THREADS];
	for (int i = 0; i < THREADS; ++i) {
		if (pthread_create(&threads[i], NULL, run, NULL) != 0)
			return 1;
	}
	__atomic_store_n(&start, 1, __ATOMIC_RELEASE);
	for (int i = 0; i < THREADS; ++i)
		pthread_join(threads[i], NULL);
	const uint64_t total = (uint64_t)THREADS * ITERATIONS;
	printf("exclusive %llu lse %llu guarded %llu %llu\n", (unsigned long long)exclusive_counter,
		(unsigned long long)lse_counter, (unsigned long long)guarded[0], (unsigned long long)guarded[1]);
	if (exclusive_counter != total)
		return 2;
	if (lse_counter != total)
		return 3;
	if (guarded[0] != total || guarded[1] != total / 2)
		return 4;
	puts("PASS");
	return 0;
}
