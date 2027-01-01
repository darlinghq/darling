/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Threads that share translated code. Threads come and go while others run; several threads keep calling a function
// that another thread keeps rewriting (MAP_JIT, pthread_jit_write_protect_np, sys_icache_invalidate), while signals
// interrupt them and their handlers call the same function; the process forks while its threads run that code.
// A reader that has seen round n published (acquire, then ISB) must get at least n from the function.
//
// Usage: dynarmic-threads-guest [rounds]. Prints the time per thread created and joined, then PASS; exits with the
// number of the first failed check otherwise.

#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { CHURN_THREADS = 4, READERS = 6, FORKS = 10 };

typedef uint32_t (*function)(void);

static unsigned rounds = 5000;
static uint32_t* code;
static _Atomic uint32_t published;
static _Atomic bool stop;
static _Atomic unsigned long handled;

static void fail(int check, unsigned long detail)
{
	fprintf(stderr, "FAIL %d (%lu)\n", check, detail);
	_exit(check);
}

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static int compare(const void* a, const void* b)
{
	return *(const int*)a - *(const int*)b;
}

// Some library code for each new thread to run.
static void* churn_thread(void* context)
{
	int values[64];
	for (int i = 0; i < 64; ++i)
		values[i] = (int)((uintptr_t)context * 31 + i * 7919) % 1000;
	qsort(values, 64, sizeof(values[0]), compare);
	char text[64];
	snprintf(text, sizeof(text), "%d %d", values[0], values[63]);
	return (void*)(uintptr_t)strlen(text);
}

// movz w0, #value; ret
static void emit(uint32_t value)
{
	pthread_jit_write_protect_np(0);
	code[0] = 0x52800000 | ((value & 0xffff) << 5);
	code[1] = 0xd65f03c0;
	pthread_jit_write_protect_np(1);
	sys_icache_invalidate(code, 8);
}

static uint32_t call_checked(int check)
{
	const uint32_t round = atomic_load_explicit(&published, memory_order_acquire);
	__asm__ volatile("isb" ::: "memory");
	const uint32_t value = ((function)code)();
	if (value < round || value > rounds)
		fail(check, ((unsigned long)value << 32) | round);
	return value;
}

static void on_signal(int signum)
{
	(void)signum;
	call_checked(10);
	atomic_fetch_add(&handled, 1);
}

static void* reader(void* context)
{
	(void)context;
	while (!atomic_load(&stop))
		call_checked(11);
	return NULL;
}

int main(int argc, char** argv)
{
	if (argc > 1)
		rounds = (unsigned)strtoul(argv[1], NULL, 10);
	if (rounds < FORKS || rounds > 0xffff)
		fail(1, rounds);

	const unsigned churn_rounds = 100;
	const double start = now();
	for (unsigned round = 0; round < churn_rounds; ++round) {
		pthread_t threads[CHURN_THREADS];
		for (uintptr_t i = 0; i < CHURN_THREADS; ++i) {
			if (pthread_create(&threads[i], NULL, churn_thread, (void*)i) != 0)
				fail(2, round);
		}
		for (int i = 0; i < CHURN_THREADS; ++i) {
			void* result;
			if (pthread_join(threads[i], &result) != 0 || !result)
				fail(3, round);
		}
	}
	printf("thread create+join: %.2f ms per thread\n",
		(now() - start) * 1000 / (churn_rounds * CHURN_THREADS));
	fflush(stdout);

	code = mmap(NULL, (size_t)getpagesize(), PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT,
		-1, 0);
	if (code == MAP_FAILED)
		fail(4, 0);
	emit(0);
	struct sigaction action = {.sa_handler = on_signal};
	sigemptyset(&action.sa_mask);
	if (sigaction(SIGUSR1, &action, NULL) != 0)
		fail(5, 0);

	pthread_t readers[READERS];
	for (int i = 0; i < READERS; ++i) {
		if (pthread_create(&readers[i], NULL, reader, NULL) != 0)
			fail(6, i);
	}
	unsigned forks = 0;
	for (uint32_t round = 1; round <= rounds; ++round) {
		emit(round);
		atomic_store_explicit(&published, round, memory_order_release);
		if (call_checked(12) != round)
			fail(13, round);
		if (round % 64 == 0)
			pthread_kill(readers[round / 64 % READERS], SIGUSR1);
		if (forks < FORKS && round % (rounds / FORKS) == 0) {
			++forks;
			const pid_t child = fork();
			if (child < 0)
				fail(14, round);
			if (child == 0) {
				// Only this thread exists here; the translated code it inherited must still be right.
				if (call_checked(15) != round)
					_exit(15);
				emit(round + 1);
				if (((function)code)() != round + 1)
					_exit(16);
				pthread_t thread;
				void* result;
				if (pthread_create(&thread, NULL, churn_thread, NULL) != 0 ||
					pthread_join(thread, &result) != 0 || !result)
					_exit(17);
				_exit(0);
			}
			int status;
			if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
				fail(18, WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status));
		}
	}
	atomic_store(&stop, true);
	for (int i = 0; i < READERS; ++i)
		pthread_join(readers[i], NULL);
	if (forks != FORKS || !atomic_load(&handled))
		fail(19, forks);
	printf("signals handled: %lu\n", atomic_load(&handled));
	puts("PASS");
	return 0;
}
