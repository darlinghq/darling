/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Memory-ordering litmus tests for translated ARM64 code, with eight threads.
//
// The ARM architecture forbids the outcomes checked below (store buffering with full barriers or sequentially
// consistent accesses, message passing with release/acquire, release/LDAPR or DMB ST/DMB LD); counters must come
// out exact with LSE atomics, load-exclusive/store-exclusive loops, a test-and-set lock and pthread mutexes. Built
// with -mcpu=apple-m1 the atomics are LSE; built with -mcpu=generic+rcpc they are LDXR/STXR loops (LDAPR is in an
// asm statement, so the target needs RCpc). The store buffering test with plain accesses is allowed to reorder; its
// count shows whether the test can see reordering at all on this host.
//
// Usage: dynarmic-litmus-guest [iterations]. Prints one line per test and exits with 1 if a forbidden outcome or a
// wrong count was seen.

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

enum { THREADS = 8, PAIRS = THREADS / 2 };

static unsigned long iterations = 100000;
static bool failed;

// A barrier for two threads: arrivals only grow, so round n is complete at 2n arrivals.
struct pair_barrier {
	_Atomic unsigned long arrived;
};

static void pair_wait(struct pair_barrier* barrier, unsigned long* round)
{
	const unsigned long target = 2 * ++*round;
	atomic_fetch_add_explicit(&barrier->arrived, 1, memory_order_acq_rel);
	while (atomic_load_explicit(&barrier->arrived, memory_order_acquire) < target)
		;
}

enum sb_kind { SB_PLAIN, SB_DMB, SB_SEQ_CST };

struct sb_pair {
	enum sb_kind kind;
	struct pair_barrier barrier;
	_Atomic int x, y;
	int r[2];
	unsigned long both_zero;
};

struct sb_thread {
	struct sb_pair* pair;
	int side;
};

static void* sb_run(void* context)
{
	struct sb_thread* thread = context;
	struct sb_pair* pair = thread->pair;
	_Atomic int* mine = thread->side ? &pair->y : &pair->x;
	_Atomic int* other = thread->side ? &pair->x : &pair->y;
	unsigned long round = 0;
	for (unsigned long i = 0; i < iterations; ++i) {
		pair_wait(&pair->barrier, &round);
		int seen;
		switch (pair->kind) {
		case SB_PLAIN:
			atomic_store_explicit(mine, 1, memory_order_relaxed);
			seen = atomic_load_explicit(other, memory_order_relaxed);
			break;
		case SB_DMB:
			atomic_store_explicit(mine, 1, memory_order_relaxed);
			__asm__ volatile("dmb ish" ::: "memory");
			seen = atomic_load_explicit(other, memory_order_relaxed);
			break;
		default:
			atomic_store_explicit(mine, 1, memory_order_seq_cst);
			seen = atomic_load_explicit(other, memory_order_seq_cst);
			break;
		}
		pair->r[thread->side] = seen;
		pair_wait(&pair->barrier, &round);
		if (thread->side == 0) {
			if (pair->r[0] == 0 && pair->r[1] == 0)
				++pair->both_zero;
			atomic_store_explicit(&pair->x, 0, memory_order_relaxed);
			atomic_store_explicit(&pair->y, 0, memory_order_relaxed);
		}
		pair_wait(&pair->barrier, &round);
	}
	return NULL;
}

static unsigned long store_buffering(enum sb_kind kind)
{
	struct sb_pair pairs[PAIRS] = {0};
	struct sb_thread threads[THREADS];
	pthread_t ids[THREADS];
	for (int i = 0; i < THREADS; ++i) {
		pairs[i / 2].kind = kind;
		threads[i] = (struct sb_thread){&pairs[i / 2], i % 2};
		pthread_create(&ids[i], NULL, sb_run, &threads[i]);
	}
	unsigned long total = 0;
	for (int i = 0; i < THREADS; ++i)
		pthread_join(ids[i], NULL);
	for (int i = 0; i < PAIRS; ++i)
		total += pairs[i].both_zero;
	return total;
}

enum mp_kind { MP_RELEASE_ACQUIRE, MP_DMB, MP_RCPC };

struct mp_pair {
	enum mp_kind kind;
	_Atomic unsigned long data, flag;
	unsigned long stale;
};

static void* mp_writer(void* context)
{
	struct mp_pair* pair = context;
	for (unsigned long i = 1; i <= iterations; ++i) {
		atomic_store_explicit(&pair->data, i, memory_order_relaxed);
		if (pair->kind == MP_DMB) {
			__asm__ volatile("dmb ishst" ::: "memory");
			atomic_store_explicit(&pair->flag, i, memory_order_relaxed);
		} else {
			atomic_store_explicit(&pair->flag, i, memory_order_release);
		}
	}
	return NULL;
}

static void* mp_reader(void* context)
{
	struct mp_pair* pair = context;
	unsigned long flag = 0;
	while (flag < iterations) {
		unsigned long data;
		if (pair->kind == MP_DMB) {
			flag = atomic_load_explicit(&pair->flag, memory_order_relaxed);
			__asm__ volatile("dmb ishld" ::: "memory");
			data = atomic_load_explicit(&pair->data, memory_order_relaxed);
		} else if (pair->kind == MP_RCPC) {
			// LDAPR (RCpc acquire), which compilers emit for acquire loads only with some targets and options
			__asm__ volatile("ldapr %0, [%1]" : "=r"(flag) : "r"(&pair->flag) : "memory");
			data = atomic_load_explicit(&pair->data, memory_order_relaxed);
		} else {
			flag = atomic_load_explicit(&pair->flag, memory_order_acquire);
			data = atomic_load_explicit(&pair->data, memory_order_relaxed);
		}
		// data is written before flag, and both only grow
		if (data < flag)
			++pair->stale;
	}
	return NULL;
}

static unsigned long message_passing(enum mp_kind kind)
{
	struct mp_pair pairs[PAIRS] = {0};
	pthread_t ids[THREADS];
	for (int i = 0; i < PAIRS; ++i) {
		pairs[i].kind = kind;
		pthread_create(&ids[2 * i], NULL, mp_writer, &pairs[i]);
		pthread_create(&ids[2 * i + 1], NULL, mp_reader, &pairs[i]);
	}
	unsigned long total = 0;
	for (int i = 0; i < THREADS; ++i)
		pthread_join(ids[i], NULL);
	for (int i = 0; i < PAIRS; ++i)
		total += pairs[i].stale;
	return total;
}

enum count_kind { COUNT_FETCH_ADD, COUNT_CAS_LOOP, COUNT_SPINLOCK, COUNT_MUTEX };

static struct {
	enum count_kind kind;
	_Atomic unsigned long atomic;
	unsigned long plain;
	atomic_flag spin;
	pthread_mutex_t mutex;
} counter = {.spin = ATOMIC_FLAG_INIT, .mutex = PTHREAD_MUTEX_INITIALIZER};

static void* count_run(void* context)
{
	(void)context;
	for (unsigned long i = 0; i < iterations; ++i) {
		switch (counter.kind) {
		case COUNT_FETCH_ADD:
			atomic_fetch_add_explicit(&counter.atomic, 1, memory_order_relaxed);
			break;
		case COUNT_CAS_LOOP: {
			unsigned long old = atomic_load_explicit(&counter.atomic, memory_order_relaxed);
			while (!atomic_compare_exchange_weak_explicit(&counter.atomic, &old, old + 1,
				memory_order_acq_rel, memory_order_relaxed))
				;
			break;
		}
		case COUNT_SPINLOCK:
			while (atomic_flag_test_and_set_explicit(&counter.spin, memory_order_acquire))
				;
			++counter.plain;
			atomic_flag_clear_explicit(&counter.spin, memory_order_release);
			break;
		case COUNT_MUTEX:
			pthread_mutex_lock(&counter.mutex);
			++counter.plain;
			pthread_mutex_unlock(&counter.mutex);
			break;
		}
	}
	return NULL;
}

static unsigned long count(enum count_kind kind)
{
	counter.kind = kind;
	atomic_store(&counter.atomic, 0);
	counter.plain = 0;
	pthread_t ids[THREADS];
	for (int i = 0; i < THREADS; ++i)
		pthread_create(&ids[i], NULL, count_run, NULL);
	for (int i = 0; i < THREADS; ++i)
		pthread_join(ids[i], NULL);
	return kind == COUNT_FETCH_ADD || kind == COUNT_CAS_LOOP ? atomic_load(&counter.atomic) : counter.plain;
}

static void expect_zero(const char* name, unsigned long seen)
{
	printf("%-28s %lu forbidden\n", name, seen);
	if (seen)
		failed = true;
}

static void expect_count(const char* name, unsigned long seen)
{
	const unsigned long want = THREADS * iterations;
	printf("%-28s %lu of %lu\n", name, seen, want);
	if (seen != want)
		failed = true;
}

int main(int argc, char** argv)
{
	if (argc > 1)
		iterations = strtoul(argv[1], NULL, 10);
	printf("%-28s %lu allowed\n", "sb plain (may reorder)", store_buffering(SB_PLAIN));
	expect_zero("sb dmb ish", store_buffering(SB_DMB));
	expect_zero("sb seq_cst", store_buffering(SB_SEQ_CST));
	expect_zero("mp release/acquire", message_passing(MP_RELEASE_ACQUIRE));
	expect_zero("mp dmb ishst/ishld", message_passing(MP_DMB));
	expect_zero("mp release/ldapr", message_passing(MP_RCPC));
	expect_count("count fetch_add", count(COUNT_FETCH_ADD));
	expect_count("count cas loop", count(COUNT_CAS_LOOP));
	expect_count("count test-and-set lock", count(COUNT_SPINLOCK));
	expect_count("count pthread mutex", count(COUNT_MUTEX));
	puts(failed ? "FAIL" : "PASS");
	return failed;
}
