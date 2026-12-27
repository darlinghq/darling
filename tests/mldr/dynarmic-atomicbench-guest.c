/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Scaling of guest exclusive and atomic operations. Each thread updates only its own counter, on its own cache line,
// with an LDXR/STXR loop, with CAS and with LDADD. Hardware runs the threads independently, so the time per operation
// should hardly grow with the thread count; any growth comes from serialization in the CPU backend. Prints the
// nanoseconds per operation for 1, 2, 4 and 8 threads, checks every total, and exits 0 after printing PASS, or with the
// number of the first failed check.

#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

enum { MAX_THREADS = 8, ITERATIONS = 200000 };

struct counter {
	uint64_t exclusive, cas, lse;
	char pad[128 - 3 * sizeof(uint64_t)];
} __attribute__((aligned(128)));

static struct counter counters[MAX_THREADS];
static int ready, start_flag;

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

static void cas_add(uint64_t* p)
{
	uint64_t expected = __atomic_load_n(p, __ATOMIC_RELAXED);
	for (;;) {
		uint64_t old = expected;
		__asm__ volatile("casal %0, %2, [%1]" : "+r"(old) : "r"(p), "r"(expected + 1) : "memory");
		if (old == expected)
			return;
		expected = old;
	}
}

static void lse_add(uint64_t* p)
{
	uint64_t one = 1, old;
	__asm__ volatile("ldadd %1, %0, [%2]" : "=r"(old) : "r"(one), "r"(p) : "memory");
}

static void* run(void* context)
{
	struct counter* c = context;
	__atomic_add_fetch(&ready, 1, __ATOMIC_ACQ_REL);
	while (!__atomic_load_n(&start_flag, __ATOMIC_ACQUIRE))
		sched_yield();
	for (int i = 0; i < ITERATIONS; ++i) {
		exclusive_add(&c->exclusive);
		cas_add(&c->cas);
		lse_add(&c->lse);
	}
	return NULL;
}

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(void)
{
	int check = 0;
	for (int threads = 1; threads <= MAX_THREADS; threads *= 2) {
		pthread_t thread[MAX_THREADS];
		for (int i = 0; i < threads; ++i)
			counters[i] = (struct counter){0};
		++check;
		ready = start_flag = 0;
		for (int i = 0; i < threads; ++i)
			if (pthread_create(&thread[i], NULL, run, &counters[i]) != 0)
				return check;
		while (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) != threads)
			sched_yield();
		const double start = now();
		__atomic_store_n(&start_flag, 1, __ATOMIC_RELEASE);
		for (int i = 0; i < threads; ++i)
			pthread_join(thread[i], NULL);
		const double elapsed = now() - start;
		++check;
		for (int i = 0; i < threads; ++i)
			if (counters[i].exclusive != ITERATIONS || counters[i].cas != ITERATIONS || counters[i].lse != ITERATIONS)
				return check;
		printf("%d threads: %.1f ns per operation per thread\n", threads, elapsed * 1e9 / (3.0 * ITERATIONS));
	}
	puts("PASS");
	return 0;
}
